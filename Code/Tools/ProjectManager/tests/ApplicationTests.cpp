/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Debug/TraceMessageBus.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/std/smart_ptr/make_shared.h>
#include <Application.h>
#include <ProjectManager_Test_Traits_Platform.h>
#include "MockPythonBindings.h"

#include <QFile>

namespace O3DE::ProjectManager
{
    // Counts the errors and asserts reported while it exists (this executable's test environment installs no trace hook, so
    // the trace suppression macros would not see them); it lets them be handled as usual.
    struct ErrorAndAssertCounter : public AZ::Debug::TraceMessageBus::Handler
    {
        ErrorAndAssertCounter()
        {
            BusConnect();
        }
        ~ErrorAndAssertCounter() override
        {
            BusDisconnect();
        }
        bool OnPreAssert(const char*, int, const char*, const char*) override
        {
            ++m_count;
            return false;
        }
        bool OnPreError(const char*, const char*, int, const char*, const char*) override
        {
            ++m_count;
            return false;
        }
        int m_count = 0;
    };

    class ProjectManagerApplicationTests 
        : public ::UnitTest::LeakDetectionFixture
    {
    public:
        void SetUp() override
        {
            m_application = AZStd::make_unique<ProjectManager::Application>();
        }

        void TearDown() override
        {
            m_application.reset();
        }

        AZStd::unique_ptr<ProjectManager::Application> m_application;
    };

#if AZ_TRAIT_DISABLE_FAILED_PROJECT_MANAGER_TESTS
    TEST_F(ProjectManagerApplicationTests, DISABLED_Application_Init_Succeeds)
#else
    TEST_F(ProjectManagerApplicationTests, Application_Init_Succeeds)
#endif // !AZ_TRAIT_DISABLE_FAILED_PROJECT_MANAGER_TESTS
    {
        using ::testing::NiceMock;
        using ::testing::Return;

        // mock python bindings because those have separate tests and we want
        // to avoid modifying the manifest that other tests may be trying to read
        auto pythonBindings = AZStd::make_unique<NiceMock<MockPythonBindings>>();

        EngineInfo engineInfo;
        engineInfo.m_registered = true;
        ON_CALL(*pythonBindings, GetEngineInfo()).WillByDefault(Return(AZ::Success(AZStd::move(engineInfo))));
        ON_CALL(*pythonBindings, PythonStarted()).WillByDefault(Return(true));
        ON_CALL(*pythonBindings, StopPython()).WillByDefault(Return(true));

        // gem repos currently pop up a messagebox if no gem repos are found
        // so we must return an empty list
        ON_CALL(*pythonBindings, GetAllGemRepoInfos()).WillByDefault(Return(AZ::Success(QVector<GemRepoInfo>())));

        // the application's Qt resources (style sheets, completion tags, icons) are built into this executable as into the
        // application, so Init builds every screen from them
        EXPECT_TRUE(QFile::exists(":/ProjectManager/text/ProjectManagerCompletionTags.txt"));

        // we don't want to interact with actual GUI or display it
        ErrorAndAssertCounter errorAndAssertCounter;
        EXPECT_TRUE(m_application->Init(/*interactive=*/false, AZStd::move(pythonBindings)));
        EXPECT_EQ(0, errorAndAssertCounter.m_count);
    }
}
