/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Launcher.h>

#include <../Common/Apple/Launcher_Apple.h>
#include <../Common/UnixLike/Launcher_UnixLike.h>

#include <AzFramework/API/ApplicationAPI_Platform.h>

#include <AzCore/IO/SystemFile.h> // for AZ_MAX_PATH_LEN

#include <AzCore/Utils/SystemUtilsApple_Platform.h>

#import <UIKit/UIKit.h>


namespace
{
    const char* GetAppWriteStoragePath()
    {
        static char pathToApplicationPersistentStorage[AZ::IO::MaxPathLength];

        // Unlike Mac where we have unrestricted access to the filesystem, iOS apps are sandboxed such
        // that you can only access a pre-defined set of directories.
        // https://developer.apple.com/library/mac/documentation/FileManagement/Conceptual/FileSystemProgrammingGuide/FileSystemOverview/FileSystemOverview.html
        AZ::SystemUtilsApple::GetPathToUserApplicationSupportDirectory(AZStd::span(pathToApplicationPersistentStorage));
        return pathToApplicationPersistentStorage;
    }

    bool IsApplicationWindowScene(UIScene* scene)
    {
        return [scene isKindOfClass:[UIWindowScene class]] && [scene.session.role isEqualToString:UIWindowSceneSessionRoleApplication];
    }
}


@interface O3DEApplicationDelegate_iOS : NSObject<UIApplicationDelegate>
{
}
@end    // O3DEApplicationDelegate_iOS Interface

@implementation O3DEApplicationDelegate_iOS


- (int)runO3DEApplication
{
#if AZ_TESTS_ENABLED

    // TODO: iOS needs to determine how to get around being able to run in monolithic mode (ie no dynamic modules)
    return static_cast<int>(ReturnCode::ErrUnitTestNotSupported);

#else
    using namespace O3DELauncher;

    PlatformMainInfo mainInfo;
    mainInfo.m_updateResourceLimits = IncreaseResourceLimits;
    mainInfo.m_appResourcesPath = GetAppResourcePath();
    mainInfo.m_appWriteStoragePath = GetAppWriteStoragePath();
    mainInfo.m_additionalVfsResolution = "\t- Check that usbmuxconnect is running and not reporting any errors when connecting to localhost";

    NSArray* commandLine = [[NSProcessInfo processInfo] arguments];

    for (size_t argIndex = 0; argIndex < [commandLine count]; ++argIndex)
    {
        NSString* arg = commandLine[argIndex];
        if (!mainInfo.AddArgument([arg UTF8String]))
        {
            return static_cast<int>(ReturnCode::ErrCommandLine);
        }
    }

    ReturnCode status = Run(mainInfo);
    return static_cast<int>(status);
#endif // AZ_TESTS_ENABLED
}

- (void)launchO3DEApplication
{
    const int exitCode = [self runO3DEApplication];
    exit(exitCode);
}

- (BOOL)application:(UIApplication*)application didFinishLaunchingWithOptions:(NSDictionary*)launchOptions
{
    // The UIScene lifecycle doesn't call the delegate's lifecycle methods, but both lifecycles post these notifications.
    NSNotificationCenter* notificationCenter = [NSNotificationCenter defaultCenter];
    [notificationCenter addObserver:self
                           selector:@selector(onWillResignActive:)
                               name:UIApplicationWillResignActiveNotification
                             object:nil];
    [notificationCenter addObserver:self
                           selector:@selector(onDidEnterBackground:)
                               name:UIApplicationDidEnterBackgroundNotification
                             object:nil];
    [notificationCenter addObserver:self
                           selector:@selector(onWillEnterForeground:)
                               name:UIApplicationWillEnterForegroundNotification
                             object:nil];
    [notificationCenter addObserver:self
                           selector:@selector(onDidBecomeActive:)
                               name:UIApplicationDidBecomeActiveNotification
                             object:nil];

    // prevent the o3de runtime from running when launched in a xctest environment, otherwise the
    // testing framework will kill the "app" due to the lengthy bootstrap process
    if ([[NSProcessInfo processInfo] environment][@"XCTestConfigurationFilePath"] == nil)
    {
        bool hasWindowScene = false;
        for (UIScene* scene in [application connectedScenes])
        {
            hasWindowScene = hasWindowScene || IsApplicationWindowScene(scene);
        }
        if ([[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIApplicationSceneManifest"] != nil && !hasWindowScene)
        {
            // Under the UIScene lifecycle the scene connects after this returns, and the window must attach to it.
            [notificationCenter addObserver:self
                                   selector:@selector(onSceneWillConnect:)
                                       name:UISceneWillConnectNotification
                                     object:nil];
        }
        else
        {
            [self performSelector:@selector(launchO3DEApplication) withObject:nil afterDelay:0.0];
        }
    }
    return YES;
}

- (void)onSceneWillConnect:(NSNotification*)notification
{
    if (IsApplicationWindowScene(notification.object))
    {
        [[NSNotificationCenter defaultCenter] removeObserver:self name:UISceneWillConnectNotification object:nil];
        // Deferred so that UIKit finishes connecting the scene before the application's main loop takes over.
        [self performSelector:@selector(launchO3DEApplication) withObject:nil afterDelay:0.0];
    }
}

- (void)onWillResignActive:(NSNotification*)notification
{
    AzFramework::IosLifecycleEvents::Bus::Broadcast(
        &AzFramework::IosLifecycleEvents::Bus::Events::OnWillResignActive);
}

- (void)onDidEnterBackground:(NSNotification*)notification
{
    AzFramework::IosLifecycleEvents::Bus::Broadcast(
        &AzFramework::IosLifecycleEvents::Bus::Events::OnDidEnterBackground);
}

- (void)onWillEnterForeground:(NSNotification*)notification
{
    AzFramework::IosLifecycleEvents::Bus::Broadcast(
        &AzFramework::IosLifecycleEvents::Bus::Events::OnWillEnterForeground);
}

- (void)onDidBecomeActive:(NSNotification*)notification
{
    AzFramework::IosLifecycleEvents::Bus::Broadcast(
        &AzFramework::IosLifecycleEvents::Bus::Events::OnDidBecomeActive);
}

- (void)applicationWillTerminate:(UIApplication *)application
{
    AzFramework::IosLifecycleEvents::Bus::Broadcast(
        &AzFramework::IosLifecycleEvents::Bus::Events::OnWillTerminate);
}

- (void)applicationDidReceiveMemoryWarning:(UIApplication *)application
{
    AzFramework::IosLifecycleEvents::Bus::Broadcast(
        &AzFramework::IosLifecycleEvents::Bus::Events::OnDidReceiveMemoryWarning);
}

@end // O3DEApplicationDelegate_iOS Implementation
