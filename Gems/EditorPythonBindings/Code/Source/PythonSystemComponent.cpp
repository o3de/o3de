/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <PythonSystemComponent.h>
#include <EditorPythonBindings/EditorPythonBindingsBus.h>

#include <EditorPythonBindings/PythonCommon.h>
#include <Source/PythonSymbolsBus.h>
#include <pybind11/embed.h>
#include <pybind11/eval.h>
#include <pybind11/pybind11.h>


#include <AzCore/Component/EntityId.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/Module/DynamicModuleHandle.h>
#include <AzCore/Module/Module.h>
#include <AzCore/Module/ModuleManagerBus.h>
#include <AzCore/PlatformDef.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>
#include <AzCore/std/string/conversions.h>
#include <AzCore/std/smart_ptr/make_shared.h>
#include <AzCore/StringFunc/StringFunc.h>
#include <AzCore/Utils/Utils.h>

#include <AzFramework/API/ApplicationAPI.h>
#include <AzFramework/Asset/AssetSystemComponent.h>
#include <AzFramework/IO/LocalFileIO.h>
#include <AzFramework/CommandLine/CommandRegistrationBus.h>
#include <AzFramework/StringFunc/StringFunc.h>

#include <AzToolsFramework/API/EditorPythonConsoleBus.h>
#include <AzToolsFramework/API/EditorPythonScriptNotificationsBus.h>
#include <AzToolsFramework/API/PythonLoader.h>
#include <AzFramework/Translation/TranslationDef.h>

// this is called the first time a Python script contains "import azlmbr"
PYBIND11_MODULE(azlmbr, m)
{
    EditorPythonBindings::EditorPythonBindingsNotificationBus::Broadcast(&EditorPythonBindings::EditorPythonBindingsNotificationBus::Events::OnImportModule, m.ptr());
}

namespace RedirectOutput
{
    using RedirectOutputFunc = void (*)(const char*);

    struct RedirectOutput
    {
        PyObject_HEAD
        RedirectOutputFunc write;
    };

    PyObject* RedirectWrite(PyObject* self, PyObject* args)
    {
        std::size_t written(0);
        RedirectOutput* selfimpl = reinterpret_cast<RedirectOutput*>(self);
        if (selfimpl->write)
        {
            char* data;
            if (!PyArg_ParseTuple(args, "s", &data))
            {
                return PyLong_FromSize_t(0);
            }
            selfimpl->write(data);
            written = strlen(data);
        }
        return PyLong_FromSize_t(written);
    }

    PyObject* RedirectFlush([[maybe_unused]] PyObject* self, [[maybe_unused]] PyObject* args)
    {
        // no-op
        return Py_BuildValue("");
    }

    PyMethodDef RedirectMethods[] =
    {
        {"write", RedirectWrite, METH_VARARGS, "sys.stdout.write"},
        {"flush", RedirectFlush, METH_VARARGS, "sys.stdout.flush"},
        {"write", RedirectWrite, METH_VARARGS, "sys.stderr.write"},
        {"flush", RedirectFlush, METH_VARARGS, "sys.stderr.flush"},
        {nullptr, nullptr, 0, nullptr} // sentinel
    };

    PyType_Slot RedirectOutputSlots[] = {
        {Py_tp_new, reinterpret_cast<void*>(PyType_GenericNew)},
        {Py_tp_methods, RedirectMethods},
        {Py_tp_doc, const_cast<char*>("azlmbr_redirect objects")},
        {0, nullptr},
    };

    PyType_Spec RedirectOutputSpec = {
        "azlmbr_redirect.RedirectOutputType",
        sizeof(RedirectOutput),
        0,
        Py_TPFLAGS_DEFAULT,
        RedirectOutputSlots,
    };

    PyModuleDef RedirectOutputModule = {
        PyModuleDef_HEAD_INIT,
        "azlmbr_redirect",
        nullptr,
        -1,
        nullptr,
    };

    // Internal state
    PyObject* g_redirect_stdout = nullptr;
    PyObject* g_redirect_stdout_saved = nullptr;
    PyObject* g_redirect_stderr = nullptr;
    PyObject* g_redirect_stderr_saved = nullptr;

    PyMODINIT_FUNC PyInit_RedirectOutput(void)
    {
        g_redirect_stdout = nullptr;
        g_redirect_stdout_saved = nullptr;
        g_redirect_stderr = nullptr;
        g_redirect_stderr_saved = nullptr;

        PyObject* redirectModule = PyModule_Create(&RedirectOutputModule);
        if (!redirectModule)
        {
            return nullptr;
        }

        // A fresh type avoids retaining Python's method-cache state across interpreter restarts.
        PyObject* redirectType = PyType_FromSpec(&RedirectOutputSpec);
        if (!redirectType || PyModule_AddObject(redirectModule, "Redirect", redirectType) < 0)
        {
            Py_XDECREF(redirectType);
            Py_DECREF(redirectModule);
            return nullptr;
        }
        return redirectModule;
    }

    void SetRedirection(PyObject* module, const char* funcname, PyObject*& saved, PyObject*& current, RedirectOutputFunc func)
    {
        if (!current)
        {
            PyObject* redirectType = PyObject_GetAttrString(module, "Redirect");
            if (!redirectType)
            {
                throw pybind11::error_already_set();
            }
            current = PyObject_CallNoArgs(redirectType);
            Py_DECREF(redirectType);
            if (!current)
            {
                throw pybind11::error_already_set();
            }
            saved = PySys_GetObject(funcname); // borrowed
        }

        RedirectOutput* redirectOutput = reinterpret_cast<RedirectOutput*>(current);
        redirectOutput->write = func;
        PySys_SetObject(funcname, current);
    }

    void ResetRedirection(const char* funcname, PyObject*& saved, PyObject*& current)
    {
        if (current)
        {
            PySys_SetObject(funcname, saved);
        }
        Py_XDECREF(current);
        current = nullptr;
    }

    PyObject* s_RedirectModule = nullptr;

    void Intialize(PyObject* module)
    {
        using namespace AzToolsFramework;

        if (!module)
        {
            throw pybind11::error_already_set();
        }
        s_RedirectModule = module;

        SetRedirection(module, "stdout", g_redirect_stdout_saved, g_redirect_stdout, [](const char* msg)
        {
            EditorPythonConsoleNotificationBus::Broadcast(&EditorPythonConsoleNotificationBus::Events::OnTraceMessage, msg);
        });

        SetRedirection(module, "stderr", g_redirect_stderr_saved, g_redirect_stderr, [](const char* msg)
        {
            EditorPythonConsoleNotificationBus::Broadcast(&EditorPythonConsoleNotificationBus::Events::OnErrorMessage, msg);
        });

        PySys_WriteStdout("RedirectOutput installed");
    }

    void Shutdown()
    {
        ResetRedirection("stdout", g_redirect_stdout_saved, g_redirect_stdout);
        ResetRedirection("stderr", g_redirect_stderr_saved, g_redirect_stderr);
        Py_XDECREF(s_RedirectModule);
        s_RedirectModule = nullptr;
    }
} // namespace RedirectOutput

namespace EditorPythonBindings
{
    // A stand in bus to capture the log symbol queue events
    // so that when/if the PythonLogSymbolsComponent becomes
    // active it can write out the python symbols to disk
    class PythonSystemComponent::SymbolLogHelper final
        : public PythonSymbolEventBus::Handler
    {
    public:
        SymbolLogHelper()
        {
            PythonSymbolEventBus::Handler::BusConnect();
        }

        ~SymbolLogHelper()
        {
            PythonSymbolEventBus::ExecuteQueuedEvents();
            PythonSymbolEventBus::Handler::BusDisconnect();
        }

        void LogClass(const AZStd::string, const AZ::BehaviorClass*) override {}
        void LogClassWithName(const AZStd::string, const AZ::BehaviorClass*, const AZStd::string) override {}
        void LogClassMethod(
            const AZStd::string,
            const AZStd::string,
            const AZ::BehaviorClass*,
            const AZ::BehaviorMethod*) override {}
        void LogBus(const AZStd::string, const AZStd::string, const AZ::BehaviorEBus*) override {}
        void LogGlobalMethod(const AZStd::string, const AZStd::string, const AZ::BehaviorMethod*) override {}
        void LogGlobalProperty(const AZStd::string, const AZStd::string, const AZ::BehaviorProperty*) override {}
        void Finalize() override {}
    };

    // Manages the acquisition and release of the Python GIL (Global Interpreter Lock).
    // Used by PythonSystemComponent to lock the GIL when executing python.
    class PythonSystemComponent::PythonGILScopedLock final
    {
    public:
        PythonGILScopedLock(AZStd::recursive_mutex& lock, int& lockRecursiveCounter, bool tryLock = false);
        ~PythonGILScopedLock();

        bool IsLocked() const;

    protected:
        void Lock(bool tryLock);
        void Unlock();

        AZStd::recursive_mutex& m_lock;
        int& m_lockRecursiveCounter;
        bool m_locked = false;
        PyGILState_STATE m_gilState = PyGILState_UNLOCKED;
    };

    PythonSystemComponent::PythonGILScopedLock::PythonGILScopedLock(AZStd::recursive_mutex& lock, int& lockRecursiveCounter, bool tryLock)
        : m_lock(lock)
        , m_lockRecursiveCounter(lockRecursiveCounter)
    {
        Lock(tryLock);
    }

    PythonSystemComponent::PythonGILScopedLock::~PythonGILScopedLock()
    {
        Unlock();
    }

    bool PythonSystemComponent::PythonGILScopedLock::IsLocked() const
    {
        return m_locked;
    }

    void PythonSystemComponent::PythonGILScopedLock::Lock(bool tryLock)
    {
        if (tryLock)
        {
            if (!m_lock.try_lock())
            {
                return;
            }
        }
        else
        {
            m_lock.lock();
        }

        m_locked = true;
        m_lockRecursiveCounter++;

        // Only Acquire the GIL when there is no recursion. If there is
        // recursion that means it's the same thread (because the mutex was able
        // to be locked) and therefore it's already got the GIL acquired.
        if (m_lockRecursiveCounter == 1)
        {
            m_gilState = PyGILState_Ensure();
        }
    }

    void PythonSystemComponent::PythonGILScopedLock::Unlock()
    {
        if (!m_locked)
        {
            return;
        }

        if (m_lockRecursiveCounter == 1)
        {
            PyGILState_Release(m_gilState);
        }
        m_lockRecursiveCounter--;
        m_locked = false;
        m_lock.unlock();
    }

    void PythonSystemComponent::Reflect(AZ::ReflectContext* context)
    {
        if (auto serialize = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serialize->Class<PythonSystemComponent, AZ::Component>()
                ->Version(1)
                ->Attribute(AZ::Edit::Attributes::SystemComponentTags, AZStd::vector<AZ::Crc32>{AZ_CRC_CE("AssetBuilder")})
                ;

            if (AZ::EditContext* ec = serialize->GetEditContext())
            {
                ec->Class<PythonSystemComponent>(
                    QT_TRANSLATE_NOOP("EditorPythonBindings", "PythonSystemComponent"),
                    QT_TRANSLATE_NOOP("EditorPythonBindings", "The Python interpreter"))
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ;
            }
        }

        PythonActionManagerHandler::Reflect(context);
    }

    void PythonSystemComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided)
    {
        provided.push_back(PythonEmbeddedService);
    }

    void PythonSystemComponent::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& incompatible)
    {
        incompatible.push_back(PythonEmbeddedService);
    }

    void PythonSystemComponent::Activate()
    {
        AZ::Interface<AzToolsFramework::EditorPythonEventsInterface>::Register(this);
        AzToolsFramework::EditorPythonRunnerRequestBus::Handler::BusConnect();
    }

    void PythonSystemComponent::Deactivate()
    {
        StopPython(true);
        AzToolsFramework::EditorPythonRunnerRequestBus::Handler::BusDisconnect();
        AZ::Interface<AzToolsFramework::EditorPythonEventsInterface>::Unregister(this);
    }

    bool PythonSystemComponent::StartPython([[maybe_unused]] bool silenceWarnings)
    {
        struct ReleaseInitalizeWaiterScope final
        {
            using ReleaseFunction = AZStd::function<void(void)>;

            ReleaseInitalizeWaiterScope(ReleaseFunction releaseFunction)
            {
                m_releaseFunction = AZStd::move(releaseFunction);
            }
            ~ReleaseInitalizeWaiterScope()
            {
                m_releaseFunction();
            }
            ReleaseFunction m_releaseFunction;
        };
        ReleaseInitalizeWaiterScope scope([this]()
            {
                m_initalizeWaiter.release(m_initalizeWaiterCount);
                m_initalizeWaiterCount = 0;
            });

        if (Py_IsInitialized())
        {
            AZ_Warning("python", silenceWarnings, "Python is already active!");
            return false;
        }

        PythonPathStack pythonPathStack;
        DiscoverPythonPaths(pythonPathStack);

        EditorPythonBindingsNotificationBus::Broadcast(&EditorPythonBindingsNotificationBus::Events::OnPreInitialize);
        if (StartPythonInterpreter(pythonPathStack))
        {
            // initialize internal base module and bootstrap scripts
            ExecuteByString("import azlmbr", false);
            ExecuteBootstrapScripts(pythonPathStack);
            EditorPythonBindingsNotificationBus::Broadcast(&EditorPythonBindingsNotificationBus::Events::OnPostInitialize);
            m_initialThreadState = PyEval_SaveThread();
            return true;
        }
        return false;
    }

    bool PythonSystemComponent::StopPython([[maybe_unused]] bool silenceWarnings)
    {
        if (!Py_IsInitialized())
        {
            AZ_Warning("python", silenceWarnings, "Python is not active!");
            return false;
        }

        AZStd::lock_guard<AZStd::recursive_mutex> lock(m_lock);
        if (m_initialThreadState)
        {
            if (!PyGILState_Check())
            {
                PyEval_RestoreThread(m_initialThreadState);
            }
            m_initialThreadState = nullptr;
        }

        bool result = false;
        EditorPythonBindingsNotificationBus::Broadcast(&EditorPythonBindingsNotificationBus::Events::OnPreFinalize);

        result = StopPythonInterpreter();
        EditorPythonBindingsNotificationBus::Broadcast(&EditorPythonBindingsNotificationBus::Events::OnPostFinalize);
        return result;
    }

    bool PythonSystemComponent::IsPythonActive()
    {
        return Py_IsInitialized() != 0;
    }

    void PythonSystemComponent::WaitForInitialization()
    {
        m_initalizeWaiterCount++;
        m_initalizeWaiter.acquire();
    }

    void PythonSystemComponent::ExecuteWithLock(AZStd::function<void()> executionCallback)
    {
        PythonGILScopedLock lock(m_lock, m_lockRecursiveCounter);
        executionCallback();
    }

    bool PythonSystemComponent::TryExecuteWithLock(AZStd::function<void()> executionCallback)
    {
        PythonGILScopedLock lock(m_lock, m_lockRecursiveCounter, true /*tryLock*/);
        if (lock.IsLocked())
        {
            executionCallback();
            return true;
        }
        return false;
    }

    void PythonSystemComponent::DiscoverPythonPaths(PythonPathStack& pythonPathStack)
    {
        // the order of the Python paths is the order the Python bootstrap scripts will execute

        auto settingsRegistry = AZ::SettingsRegistry::Get();
        if (!settingsRegistry)
        {
            return;
        }

        AZ::IO::FixedMaxPathString projectPath = AZ::Utils::GetProjectPath();
        if (projectPath.empty())
        {
            return;
        }

        auto resolveScriptPath = [&pythonPathStack](AZStd::string_view path)
        {
            auto editorScriptsPath = AZ::IO::Path(path) / "Editor" / "Scripts";
            if (AZ::IO::SystemFile::Exists(editorScriptsPath.c_str()))
            {
                pythonPathStack.emplace_back(AZStd::move(editorScriptsPath.LexicallyNormal().Native()));
            }
        };

        // The discovery order will be:
        //   1 - The python venv site-packages
        //   2 - engine-root/EngineAsets
        //   3 - gems
        //   4 - project
        //   5 - user(dev)

        // 1 - The python venv site-packages
        AzToolsFramework::EmbeddedPython::PythonLoader::ReadPythonEggLinkPaths(
            AZ::Utils::GetEnginePath().c_str(),
            [&pythonPathStack](AZ::IO::PathView path)
            {
                pythonPathStack.emplace_back(path.Native());
            });

        // 2 - engine
        AZ::IO::FixedMaxPath engineRoot;
        if (settingsRegistry->Get(engineRoot.Native(), AZ::SettingsRegistryMergeUtils::FilePathKey_EngineRootFolder); !engineRoot.empty())
        {
            resolveScriptPath((engineRoot / "Assets").Native());
        }

        // 3 - gems
        AZStd::vector<AZ::IO::Path> gemSourcePaths;
        auto AppendGemPaths = [&gemSourcePaths](AZStd::string_view, AZStd::string_view gemPath)
        {
            gemSourcePaths.emplace_back(gemPath);
        };
        AZ::SettingsRegistryMergeUtils::VisitActiveGems(*settingsRegistry, AppendGemPaths);

        for (const AZ::IO::Path& gemSourcePath : gemSourcePaths)
        {
            resolveScriptPath(gemSourcePath.Native());
        }

        // 4 - project
        resolveScriptPath(AZStd::string_view{ projectPath });

        // 5 - user
        AZStd::string assetsType;
        AZ::SettingsRegistryMergeUtils::PlatformGet(*settingsRegistry, assetsType,
            AZ::SettingsRegistryMergeUtils::BootstrapSettingsRootKey, AzFramework::AssetSystem::Assets);
        if (!assetsType.empty())
        {
            AZ::IO::FixedMaxPath userCachePath;
            if (settingsRegistry->Get(userCachePath.Native(), AZ::SettingsRegistryMergeUtils::FilePathKey_CacheRootFolder);
                !userCachePath.empty())
            {
                userCachePath /= "user";
                resolveScriptPath(userCachePath.Native());
            }
        }
    }

    void PythonSystemComponent::ExecuteBootstrapScripts(const PythonPathStack& pythonPathStack)
    {
        for(const auto& path : pythonPathStack)
        {
            AZStd::string bootstrapPath;
            AzFramework::StringFunc::Path::Join(path.c_str(), "bootstrap.py", bootstrapPath);
            if (AZ::IO::SystemFile::Exists(bootstrapPath.c_str()))
            {
                [[maybe_unused]] bool success = ExecuteByFilename(bootstrapPath);
                AZ_Assert(success, "Error while executing bootstrap script: %s", bootstrapPath.c_str());
            }
        }
    }

    bool PythonSystemComponent::StartPythonInterpreter(const PythonPathStack& pythonPathStack)
    {
        AZStd::unordered_set<AZStd::string> pyPackageSites(pythonPathStack.begin(), pythonPathStack.end());

        AZ::IO::FixedMaxPath engineRoot = AZ::Utils::GetEnginePath();

        // set PYTHON_HOME
        AZStd::string pyBasePath = AzToolsFramework::EmbeddedPython::PythonLoader::GetPythonHomePath(engineRoot.c_str()).StringAsPosix();
        if (!AZ::IO::SystemFile::Exists(pyBasePath.c_str()))
        {
            AZ_Warning("python", false, "Python home path must exist! path:%s", pyBasePath.c_str());
            return false;
        }
        AZStd::wstring pyHomePath;
        AZStd::to_wstring(pyHomePath, pyBasePath);

        if (PyImport_AppendInittab("azlmbr", PyInit_azlmbr) == -1
            || PyImport_AppendInittab("azlmbr_redirect", RedirectOutput::PyInit_RedirectOutput) == -1)
        {
            AZ_Error("python", false, "Could not register the embedded Python modules.");
            return false;
        }
        try
        {
            // Configure and start the interpreter through the PyConfig API
            // (Py_SetPythonHome and the pre-init configuration globals are
            // deprecated). The isolated configuration ignores the environment
            // and the user site directory, matching the intent of the previous
            // Py_IsolatedFlag / Py_IgnoreEnvironmentFlag setup.
            PyConfig config;
            PyConfig_InitIsolatedConfig(&config);
            config.install_signal_handlers = 1;
            config.inspect = 1; // unhandled SystemExit will terminate the process unless inspect is set
            config.write_bytecode = 0; // Python writes no bytecode itself; see GetBytecodeCacheUpdateScript
            PyStatus pyStatus = PyConfig_SetString(&config, &config.home, pyHomePath.c_str());
            if (!PyStatus_Exception(pyStatus))
            {
                // compiled bytecode is looked up in (and written to) a cache folder outside the source trees
                AZStd::wstring pycachePrefix;
                AZStd::to_wstring(pycachePrefix,
                    AzToolsFramework::EmbeddedPython::PythonLoader::GetPythonBytecodeCachePath(engineRoot.c_str()).Native());
                pyStatus = PyConfig_SetString(&config, &config.pycache_prefix, pycachePrefix.c_str());
            }
            if (!PyStatus_Exception(pyStatus))
            {
                pyStatus = Py_InitializeFromConfig(&config);
            }
            PyConfig_Clear(&config);
            if (PyStatus_Exception(pyStatus))
            {
                AZ_Warning("python", false, "Python initialization failed with %s!", pyStatus.err_msg ? pyStatus.err_msg : "an unknown error");
                return false;
            }

            // record the modules compiled from source, so that the bytecode cache can be filled when the interpreter stops
            PyRun_SimpleString(AzToolsFramework::EmbeddedPython::PythonLoader::GetBytecodeCacheRecordScript());

            // display basic Python information
            AZ_Trace("python", "Py_GetVersion=%s \n", Py_GetVersion());
            AZ_Trace("python", "sys.executable=%s \n", pybind11::module_::import("sys").attr("executable").cast<std::string>().c_str());
            AZ_Trace("python", "sys.exec_prefix=%s \n", pybind11::module_::import("sys").attr("exec_prefix").cast<std::string>().c_str());
            AZ_Trace("python", "sys.path=%s \n", pybind11::str(pybind11::module_::import("sys").attr("path")).cast<std::string>().c_str());

            // Add custom site packages after initializing the interpreter above.  Calling Py_SetPath before initialization
            // alters the behavior of the initializer to not compute default search paths. See https://docs.python.org/3/c-api/init.html#c.Py_SetPath
            if (pyPackageSites.size())
            {
                ExtendSysPath(pyPackageSites);
            }
            RedirectOutput::Intialize(PyImport_ImportModule("azlmbr_redirect"));

            // Acquire GIL before calling Python code
            PythonGILScopedLock lock(m_lock, m_lockRecursiveCounter);

            if (EditorPythonBindings::PythonSymbolEventBus::GetTotalNumOfEventHandlers() == 0)
            {
                m_symbolLogHelper = AZStd::make_shared<PythonSystemComponent::SymbolLogHelper>();
            }

            // print Python version using AZ logging
            const int verRet = PyRun_SimpleStringFlags("import sys \nprint (sys.version) \n", nullptr);
            AZ_Error("python", verRet == 0, "Error trying to fetch the version number in Python!");
            return verRet == 0 && !PyErr_Occurred();
        }
        catch ([[maybe_unused]] const std::exception& e)
        {
            AZ_Warning("python", false, "Py_Initialize() failed with %s!", e.what());
            return false;
        }
    }

    bool PythonSystemComponent::ExtendSysPath(const AZStd::unordered_set<AZStd::string>& extendPaths)
    {
        // Collect the interpreter's current sys.path entries (Py_GetPath is deprecated)
        AZStd::unordered_set<AZStd::string> oldPathSet;
        for (pybind11::handle pathEntry : pybind11::module_::import("sys").attr("path"))
        {
            oldPathSet.emplace(pathEntry.cast<std::string>().c_str());
        }
        bool appended{ false };
        // site.addsitedir instead of sys.path.append: it also executes any
        // .pth files in the added directory, which is how pip's PEP 660
        // editable installs (__editable__.*.pth import hooks) become
        // importable; a plain sys.path entry never runs them.
        AZStd::string pathAppend{ "import sys\nimport site\n" };
        for (const auto& thisStr : extendPaths)
        {
            if (!oldPathSet.contains(thisStr))
            {
                pathAppend.append(AZStd::string::format("site.addsitedir(r'%s')\n", thisStr.c_str()));
                appended = true;
            }
        }
        if (appended)
        {
            ExecuteByString(pathAppend.c_str(), false);
            return true;
        }
        return false;
    }

    bool PythonSystemComponent::StopPythonInterpreter()
    {
        if (Py_IsInitialized())
        {
            // the modules imported during initialization are the same at every start: scan for them once per process
            static bool s_importedModulesScanned = false;
            PyRun_SimpleString(
                AzToolsFramework::EmbeddedPython::PythonLoader::GetBytecodeCacheUpdateScript(!s_importedModulesScanned).c_str());
            s_importedModulesScanned = true;
            RedirectOutput::Shutdown();
            pybind11::finalize_interpreter();
        }
        else
        {
            AZ_Warning("python", false, "Did not finalize since Py_IsInitialized() was false.");
        }
        // Python retains this table across restarts, but the binding DLL can be unloaded between applications.
        _inittab* destination = PyImport_Inittab;
        for (const _inittab* entry = PyImport_Inittab; entry->name; ++entry)
        {
            if (entry->initfunc != PyInit_azlmbr && entry->initfunc != RedirectOutput::PyInit_RedirectOutput)
            {
                *destination++ = *entry;
            }
        }
        *destination = {};
        return true;
    }

    void PythonSystemComponent::ExecuteByString(AZStd::string_view script, bool printResult)
    {
        if (!Py_IsInitialized())
        {
            AZ_Error("python", false, "Can not ExecuteByString() since the embeded Python VM is not ready.");
            return;
        }

        if (!script.empty())
        {
            AzToolsFramework::EditorPythonScriptNotificationsBus::Broadcast(
                &AzToolsFramework::EditorPythonScriptNotificationsBus::Events::OnStartExecuteByString, script);

            // Acquire GIL before calling Python code
            PythonGILScopedLock lock(m_lock, m_lockRecursiveCounter);

            // Acquire scope for __main__ for executing our script
            pybind11::object scope = pybind11::module::import("__main__").attr("__dict__");

            bool shouldPrintValue = false;

            if (printResult)
            {
                // Attempt to compile our code to determine if it's an expression
                // i.e. a Python code object with only an rvalue
                // If it is, it can be evaled to produce a PyObject
                // If it's not, we can't evaluate it into a result and should fall back to exec
                shouldPrintValue = true;

                using namespace pybind11::literals;

                // codeop.compile_command is a thin wrapper around the Python compile builtin
                // We attempt to compile using symbol="eval" to see if the string is valid for eval
                // This is similar to what the Python REPL does internally
                pybind11::object codeop = pybind11::module::import("codeop");
                pybind11::object compileCommand = codeop.attr("compile_command");
                try
                {
                    compileCommand(script.data(), "symbol"_a="eval");
                }
                catch (const pybind11::error_already_set&)
                {
                    shouldPrintValue = false;
                }
            }

            try
            {
                if (shouldPrintValue)
                {
                    // We're an expression, run and print the result
                    pybind11::object result = pybind11::eval(script.data(), scope);
                    pybind11::print(result);
                }
                else
                {
                    // Just exec the code block
                    pybind11::exec(script.data(), scope);
                }
            }
            catch (pybind11::error_already_set& pythonError)
            {
                // Release the exception stack and let Python print it to stderr
                pythonError.restore();
                PyErr_Print();
            }
        }
    }

    bool PythonSystemComponent::ExecuteByFilename(AZStd::string_view filename)
    {
        AZStd::vector<AZStd::string_view> args;
        AzToolsFramework::EditorPythonScriptNotificationsBus::Broadcast(
            &AzToolsFramework::EditorPythonScriptNotificationsBus::Events::OnStartExecuteByFilename, filename);
        return ExecuteByFilenameWithArgs(filename, args);
    }

    bool PythonSystemComponent::ExecuteByFilenameAsTest(AZStd::string_view filename, AZStd::string_view testCase, const AZStd::vector<AZStd::string_view>& args)
    {
        AZ_TracePrintf("python", "Running automated test: %.*s (testcase %.*s)", AZ_STRING_ARG(filename), AZ_STRING_ARG(testCase))
        AzToolsFramework::EditorPythonScriptNotificationsBus::Broadcast(
            &AzToolsFramework::EditorPythonScriptNotificationsBus::Events::OnStartExecuteByFilenameAsTest, filename, testCase, args);
        const Result evalResult = EvaluateFile(filename, args);
        return evalResult == Result::Okay;
    }

    bool PythonSystemComponent::ExecuteByFilenameWithArgs(AZStd::string_view filename, const AZStd::vector<AZStd::string_view>& args)
    {
        AzToolsFramework::EditorPythonScriptNotificationsBus::Broadcast(
            &AzToolsFramework::EditorPythonScriptNotificationsBus::Events::OnStartExecuteByFilenameWithArgs, filename, args);
        const Result result = EvaluateFile(filename, args);
        return result == Result::Okay;
    }

    PythonSystemComponent::Result PythonSystemComponent::EvaluateFile(AZStd::string_view filename, const AZStd::vector<AZStd::string_view>& args)
    {
        if (!Py_IsInitialized())
        {
            AZ_Error("python", false, "Can not evaluate file since the embedded Python VM is not ready.");
            return Result::Error_IsNotInitialized;
        }

        if (filename.empty())
        {
            AZ_Error("python", false, "Invalid empty filename detected.");
            return Result::Error_InvalidFilename;
        }

        // support the alias version of a script such as @engroot@/Editor/Scripts/select_story_anim_objects.py
        AZStd::string theFilename(filename);
        {
            char resolvedPath[AZ_MAX_PATH_LEN] = { 0 };
            AZ::IO::FileIOBase::GetDirectInstance()->ResolvePath(theFilename.c_str(), resolvedPath, AZ_MAX_PATH_LEN);
            theFilename = resolvedPath;
        }

        if (!AZ::IO::FileIOBase::GetInstance()->Exists(theFilename.c_str()))
        {
            AZ_Error("python", false, "Missing Python file named (%s)", theFilename.c_str());
            return Result::Error_MissingFile;
        }

        FILE* file = nullptr;
        azfopen(&file, theFilename.c_str(), "rb");

        if (!file)
        {
            AZ_Error("python", false, "Missing Python file named (%s)", theFilename.c_str());
            return Result::Error_FileOpenValidation;
        }

        Result pythonScriptResult = Result::Okay;
        try
        {
            // Acquire GIL before calling Python code
            PythonGILScopedLock lock(m_lock, m_lockRecursiveCounter);

            // Pass the standard command-line parameters to the Python script via sys.argv.
            // The first entry is always the script name; our expectation is that the args
            // passed into this function does *not* already contain the script name.
            // (PySys_SetArgvEx is deprecated.) Mirroring its updatePath behavior, the
            // script's folder is prepended to sys.path for "import" commands.
            pybind11::list pythonArgs;
            pythonArgs.append(theFilename.c_str());
            for (const AZStd::string_view& arg : args)
            {
                pythonArgs.append(AZStd::string(arg).c_str());
            }
            auto pySys = pybind11::module_::import("sys");
            pySys.attr("argv") = pythonArgs;

            AZStd::string scriptFolder;
            AzFramework::StringFunc::Path::GetFullPath(theFilename.c_str(), scriptFolder);
            pySys.attr("path").attr("insert")(0, scriptFolder.c_str());

            PyCompilerFlags flags;
            flags.cf_flags = 0;
            const int bAutoCloseFile = true;
            const int returnCode = PyRun_SimpleFileExFlags(file, theFilename.c_str(), bAutoCloseFile, &flags);
            if (returnCode != 0)
            {
                AZStd::string message = AZStd::string::format("Detected script failure in Python script(%s); return code %d!", theFilename.c_str(), returnCode);
                AZ_Warning("python", false, message.c_str());
                using namespace AzToolsFramework;
                EditorPythonConsoleNotificationBus::Broadcast(&EditorPythonConsoleNotificationBus::Events::OnExceptionMessage, message.c_str());
                pythonScriptResult = Result::Error_PythonException;
            }
        }
        catch ([[maybe_unused]] const std::exception& e)
        {
            AZ_Error("python", false, "Detected an internal exception %s while running script (%s)!", e.what(), theFilename.c_str());
            return Result::Error_InternalException;
        }
        return pythonScriptResult;
    }

} // namespace EditorPythonBindings
