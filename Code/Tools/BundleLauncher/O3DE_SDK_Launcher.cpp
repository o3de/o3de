/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Component/ComponentApplication.h>
#include <AzCore/Memory/SystemAllocator.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>
#include <AzCore/Utils/Utils.h>
#include <AzFramework/Process/ProcessWatcher.h>

#include <cstdlib>
#include <unistd.h>

int main(int argc, char* argv[])
{
    const AZ::Debug::Trace tracer;
    // We need to pass in the engine path since we won't be able to find it by searching upwards.
    // We can't use any containers that use our custom allocator till after the call to ComponentApplication::Create()
    AZ::IO::FixedMaxPath processPath = AZ::Utils::GetExecutableDirectory();
    AZ::IO::FixedMaxPath enginePath = (processPath / "../Engine").LexicallyNormal();
    auto enginePathParam = AZ::SettingsRegistryInterface::FixedValueString::format(R"(--engine-path="%s")", enginePath.c_str());
    // Uses the fixed_vector deduction guide to determine the type is AZStd::fixed_vector<char*, 2>
    AZStd::fixed_vector commandLineParams{ processPath.Native().data(), enginePathParam.data() };


    // Create a ComponentApplication to initialize the AZ::SystemAllocator and initialize the SettingsRegistry
    AZ::ComponentApplication application(static_cast<int>(commandLineParams.size()), commandLineParams.data());
    application.Create(AZ::ComponentApplication::Descriptor());
 
    AZ::IO::FixedMaxPath installedBinariesFolder;
    auto* settingsRegistry = AZ::SettingsRegistry::Get();
    if (!settingsRegistry || !settingsRegistry->Get(installedBinariesFolder.Native(), AZ::SettingsRegistryMergeUtils::FilePathKey_InstalledBinaryFolder))
    {
        AZ_Error("O3DE_SDK", false, "Missing InstalledBinariesFolder in BinariesInstallPath.setreg");
        return EXIT_FAILURE;
    }

    const auto projectManagerPath = enginePath / installedBinariesFolder / "o3de.app/Contents/MacOS/o3de";
    if (access(projectManagerPath.c_str(), X_OK) != 0)
    {
        AZ_Error("O3DE_SDK", false, "Cannot run Project Manager at %s", projectManagerPath.c_str());
        return EXIT_FAILURE;
    }

    // Use argv and the engine working directory so the shell never parses the installation path.
    auto runScript = [&enginePath](AZStd::vector<AZStd::string> arguments)
    {
        AzFramework::ProcessLauncher::ProcessLaunchInfo info;
        info.m_processExecutableString = "/bin/bash";
        info.m_workingDirectory = enginePath.String();
        info.m_commandlineParameters = AZStd::move(arguments);
        AZStd::unique_ptr<AzFramework::ProcessWatcher> process(AzFramework::ProcessWatcher::LaunchProcess(info, AzFramework::ProcessCommunicationType::COMMUNICATOR_TYPE_NONE));
        AZ::u32 exitCode = 0;
        if (!process || !process->WaitForProcessToExit(120, &exitCode) || exitCode != 0)
        {
            AZ_Error("O3DE_SDK", false, "Failed to run %s", info.GetCommandLineParametersAsString().c_str());
            return false;
        }
        return true;
    };
    if (!runScript({ "python/get_python.sh" }) || !runScript({ "scripts/o3de.sh", "register", "--this-engine" }))
    {
        return EXIT_FAILURE;
    }

    AzFramework::ProcessLauncher::ProcessLaunchInfo processLaunchInfo;
    processLaunchInfo.m_processExecutableString = projectManagerPath.String();
    if (!AzFramework::ProcessLauncher::LaunchUnwatchedProcess(processLaunchInfo))
    {
        AZ_Error("O3DE_SDK", false, "Failed to launch %s", projectManagerPath.c_str());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
