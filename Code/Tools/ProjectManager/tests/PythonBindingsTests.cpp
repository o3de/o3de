/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/UnitTest/TestTypes.h>
#include <AzTest/Utils.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/std/parallel/thread.h>
#include <AzCore/std/smart_ptr/make_shared.h>
#include <PythonBindings.h>
#include <ProjectManager_Test_Traits_Platform.h>

#include <QDir>

namespace O3DE::ProjectManager
{
    class TestablePythonBindings
        : public PythonBindings
    {
    public:
        TestablePythonBindings(const AZ::IO::PathView& enginePath)
            : PythonBindings(enginePath)
        {
        }

        void TestOnStdOut(const char* msg)
        {
            PythonBindings::OnStdOut(msg);
        }

        void TestOnStdError(const char* msg)
        {
            PythonBindings::OnStdError(msg);
        }

        //! override with an implementation that won't do anything
        //! so we avoid modifying the manifest 
        bool RemoveInvalidProjects() override
        {
            constexpr bool removalResult = true;
            return removalResult;
        }
    };

    class PythonBindingsTests 
        : public ::UnitTest::LeakDetectionFixture
        , public AZ::Debug::TraceMessageBus::Handler
    {
    public:

        void SetUp() override
        {
            const AZStd::string engineRootPath{ AZ::Test::GetEngineRootPath() };
            m_pythonBindings = AZStd::make_unique<TestablePythonBindings>(AZ::IO::PathView(engineRootPath));
        }

        void TearDown() override
        {
            m_pythonBindings.reset();
        }

        //! AZ::Debug::TraceMessageBus
        bool OnOutput(const char*, const char* message) override
        {
            m_gatheredMessages.emplace_back(message);
            return true;
        }

        AZStd::unique_ptr<ProjectManager::TestablePythonBindings> m_pythonBindings;
        AZStd::vector<AZStd::string> m_gatheredMessages;
    };

    TEST_F(PythonBindingsTests, PythonBindings_Start_Python_Succeeds)
    {
        EXPECT_TRUE(m_pythonBindings->PythonStarted());
    }

    TEST_F(PythonBindingsTests, PythonBindings_GetEngineInfo_FromNativeThread_Succeeds)
    {
        ASSERT_TRUE(m_pythonBindings->PythonStarted());
        EXPECT_FALSE(PyGILState_Check());
        AZStd::thread worker([this]
        {
            EXPECT_FALSE(PyGILState_Check());
            EXPECT_TRUE(m_pythonBindings->GetEngineInfo().IsSuccess());
            EXPECT_FALSE(PyGILState_Check());
        });
        worker.join();
        EXPECT_TRUE(m_pythonBindings->GetEngineInfo().IsSuccess());
        EXPECT_FALSE(PyGILState_Check());
    }

    TEST_F(PythonBindingsTests, PythonBindings_RedirectedStreams_AfterInterpreterRestart)
    {
        for (int restart = 0; restart < 3; ++restart)
        {
            m_pythonBindings.reset();
            const AZStd::string engineRootPath{ AZ::Test::GetEngineRootPath() };
            m_pythonBindings = AZStd::make_unique<TestablePythonBindings>(AZ::IO::PathView(engineRootPath));
            ASSERT_TRUE(m_pythonBindings->PythonStarted());

            pybind11::gil_scoped_acquire acquire;
            EXPECT_EQ(
                PyRun_SimpleString(
                    "\nimport io\n"
                    "import os\n"
                    "import sys\n"
                    "for _ in range(100):\n"
                    "    sys.stdout.flush()\n"
                    "    sys.stderr.flush()\n"
                    "    with io.FileIO(os.devnull, 'w') as stream:\n"
                    "        stream.flush()\n"),
                0);
        }
    }

    TEST_F(PythonBindingsTests, PythonBindings_BytecodeCache_ChecksumValidatedOutsideTheEngine)
    {
        // A start and stop compiles the imported modules into the bytecode cache (checked-hash .pyc, validated against the
        // source at every import); the next start must find them there, outside the engine tree.
        const AZStd::string engineRootPath{ AZ::Test::GetEngineRootPath() };
        {
            ASSERT_TRUE(m_pythonBindings->PythonStarted());
            pybind11::gil_scoped_acquire acquire;
            // remove the two modules' cached copies and reload them, so that they are compiled from source now and this
            // stop writes their cache files afresh (whatever an earlier run left in the cache)
            ASSERT_EQ(PyRun_SimpleString(
                "import importlib, importlib.util, json, os\n"
                "import o3de.manifest\n"
                "for module in (o3de.manifest, json):\n"
                "    cache = importlib.util.cache_from_source(module.__file__)\n"
                "    if os.path.exists(cache):\n"
                "        os.remove(cache)\n"
                "    importlib.reload(module)\n"
                "    assert not os.path.exists(cache), 'the cache file must only be written when the interpreter stops'\n"), 0);
        }
        m_pythonBindings.reset();
        m_pythonBindings = AZStd::make_unique<TestablePythonBindings>(AZ::IO::PathView(engineRootPath));
        ASSERT_TRUE(m_pythonBindings->PythonStarted());

        pybind11::gil_scoped_acquire acquire;
        const AZStd::string check = AZStd::string::format(
            "import importlib.util, os, sys\n"
            "prefix = sys.pycache_prefix\n"
            "assert prefix, 'no bytecode cache folder (pycache_prefix) is set'\n"
            "assert not os.path.normcase(os.path.abspath(prefix)).startswith(os.path.normcase(os.path.abspath(r'%s'))), 'the cache is inside the engine'\n"
            "import o3de.manifest as module\n"
            "cache = importlib.util.cache_from_source(module.__file__)\n"
            "with open(cache, 'rb') as f: header = f.read(16)\n"
            "with open(module.__file__, 'rb') as f: source = f.read()\n"
            "assert header[:4] == importlib.util.MAGIC_NUMBER, 'wrong magic'\n"
            "assert int.from_bytes(header[4:8], 'little') == 3, 'not a checked-hash .pyc'\n"
            "assert header[8:16] == importlib.util.source_hash(source), 'the cached hash does not match the source'\n"
            "import json as stdlib_module\n"
            "with open(importlib.util.cache_from_source(stdlib_module.__file__), 'rb') as f: stdlib_header = f.read(16)\n"
            "assert int.from_bytes(stdlib_header[4:8], 'little') == 0, 'the standard library keeps time-stamp validation'\n",
            engineRootPath.c_str());
        EXPECT_EQ(PyRun_SimpleString(check.c_str()), 0);
    }

    TEST_F(PythonBindingsTests, PythonBindings_Create_Project_Succeeds)
    {
        ASSERT_TRUE(m_pythonBindings->PythonStarted());

        auto templateResults = m_pythonBindings->GetProjectTemplates();
        ASSERT_TRUE(templateResults.IsSuccess());

        QVector<ProjectTemplateInfo> templates = templateResults.GetValue();
        ASSERT_FALSE(templates.isEmpty());

        // use the first registered template
        QString templatePath = templates.at(0).m_path;

        AZ::Test::ScopedAutoTempDirectory tempDir;

        ProjectInfo projectInfo;
        projectInfo.m_path = QDir::toNativeSeparators(QString(tempDir.GetDirectory()) + "/" + "TestProject");
        projectInfo.m_projectName = "TestProjectName";

        constexpr bool registerProject = false;
        auto result = m_pythonBindings->CreateProject(templatePath, projectInfo, registerProject);
        EXPECT_TRUE(result.IsSuccess());

        ProjectInfo resultProjectInfo = result.GetValue();
        EXPECT_EQ(projectInfo.m_path, resultProjectInfo.m_path);
        EXPECT_EQ(projectInfo.m_projectName, resultProjectInfo.m_projectName);
    }

    TEST_F(PythonBindingsTests, PythonBindings_Print_Percent_Does_Not_Crash)
    {
        bool testMessageFound = false;
        bool testErrorFound = false;
        const char* testMessage = "PythonTestMessage%";
        const char* testError = "ERROR:root:PythonTestError%";

        AZ::Debug::TraceMessageBus::Handler::BusConnect();

        m_pythonBindings->TestOnStdOut(testMessage);
        m_pythonBindings->TestOnStdError(testError);

        AZ::Debug::TraceMessageBus::Handler::BusDisconnect();

        for (const auto& message : m_gatheredMessages)
        {
            if (message.contains(testMessage))
            {
                testMessageFound = true;
            }
            else if (message.contains(testError))
            {
                testErrorFound = true;
            }
        }

        EXPECT_TRUE(testMessageFound);
        EXPECT_TRUE(testErrorFound);
    }
} // namespace O3DE::ProjectManager
