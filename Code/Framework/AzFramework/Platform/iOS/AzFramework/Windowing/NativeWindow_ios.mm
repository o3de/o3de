
/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzFramework/Windowing/NativeWindow.h>
#include <AzFramework/Components/NativeUISystemComponent.h>

#include <UIKit/UIKit.h>
@class NSWindow;

namespace AzFramework
{
    namespace
    {
        bool IsApplicationWindowScene(UIScene* scene)
        {
            return [scene isKindOfClass: [UIWindowScene class]] &&
                [scene.session.role isEqualToString: UIWindowSceneSessionRoleApplication];
        }

        UIScene* FindApplicationWindowScene()
        {
            for (UIScene* scene in [[UIApplication sharedApplication] connectedScenes])
            {
                if (IsApplicationWindowScene(scene))
                {
                    return scene;
                }
            }
            return nil;
        }
    }

    class NativeWindowImpl_Ios final
        : public NativeWindow::Implementation
    {
    public:
        AZ_CLASS_ALLOCATOR(NativeWindowImpl_Ios, AZ::SystemAllocator);
        NativeWindowImpl_Ios() = default;
        ~NativeWindowImpl_Ios() override;
        
        // NativeWindow::Implementation overrides...
        void InitWindowInternal(const AZStd::string& title,
                        const WindowGeometry& geometry,
                        const WindowStyleMasks& styleMasks) override;
        NativeWindowHandle GetWindowHandle() const override;
        uint32_t GetDisplayRefreshRate() const override;
        
    private:
        bool IsLandscape() const;
        void AttachToWindowScene(UIScene* scene);

        UIWindow* m_nativeWindow;
        id m_sceneWillConnectObserver = nil;
        id m_sceneDidDisconnectObserver = nil;
        uint32_t m_mainDisplayRefreshRate = 0;
    };
    
    NativeWindowImpl_Ios::~NativeWindowImpl_Ios()
    {
        NSNotificationCenter* notificationCenter = [NSNotificationCenter defaultCenter];
        if (m_sceneWillConnectObserver)
        {
            [notificationCenter removeObserver: m_sceneWillConnectObserver];
        }
        if (m_sceneDidDisconnectObserver)
        {
            [notificationCenter removeObserver: m_sceneDidDisconnectObserver];
        }

        if (m_nativeWindow)
        {
            [m_nativeWindow release];
            m_nativeWindow = nil;
        }
    }
    
    void NativeWindowImpl_Ios::InitWindowInternal([[maybe_unused]]const AZStd::string& title,
                                          const WindowGeometry& geometry,
                                          [[maybe_unused]]const WindowStyleMasks& styleMasks)
    {
        CGRect screenBounds = [[UIScreen mainScreen] bounds];
        m_nativeWindow = [[UIWindow alloc] initWithFrame: screenBounds];
        // The UIScene lifecycle (required by the iOS 27 SDK) only shows windows that belong to a window scene.
        AttachToWindowScene(FindApplicationWindowScene());
        if (m_nativeWindow.windowScene != nil)
        {
            // Without a scene manifest UIKit may already have attached the window to the implicit scene.
            [m_nativeWindow makeKeyAndVisible];
        }
        NSNotificationCenter* notificationCenter = [NSNotificationCenter defaultCenter];
        m_sceneWillConnectObserver = [notificationCenter addObserverForName: UISceneWillConnectNotification
                                                                     object: nil
                                                                      queue: nil
                                                                 usingBlock: ^(NSNotification* notification)
        {
            AttachToWindowScene(notification.object);
        }];
        m_sceneDidDisconnectObserver = [notificationCenter addObserverForName: UISceneDidDisconnectNotification
                                                                       object: nil
                                                                        queue: nil
                                                                   usingBlock: ^(NSNotification* notification)
        {
            if (m_nativeWindow.windowScene == notification.object)
            {
                m_nativeWindow.windowScene = nil;
            }
        }];
        
        // On iOS we don't set the window size, we use the OS window's' size
        m_width = [[UIScreen mainScreen] nativeBounds].size.width;
        m_height = [[UIScreen mainScreen] nativeBounds].size.height;

        // The rectangle returned by nativeBounds is always in a portrait orientation.
        // If the app is landscape, width and height must be swapped.
        if (IsLandscape())
        {
            AZStd::swap(m_width, m_height);
        }
        
        m_mainDisplayRefreshRate = [[UIScreen mainScreen] maximumFramesPerSecond];
    }
    
    NativeWindowHandle NativeWindowImpl_Ios::GetWindowHandle() const
    {
        return m_nativeWindow;
    }
   
    uint32_t NativeWindowImpl_Ios::GetDisplayRefreshRate() const
    {
        return m_mainDisplayRefreshRate;
    }

    void NativeWindowImpl_Ios::AttachToWindowScene(UIScene* scene)
    {
        if (m_nativeWindow.windowScene == nil && IsApplicationWindowScene(scene))
        {
            UIWindowScene* windowScene = static_cast<UIWindowScene*>(scene);
            m_nativeWindow.windowScene = windowScene;
            m_nativeWindow.frame = windowScene.coordinateSpace.bounds;
            [m_nativeWindow makeKeyAndVisible];
        }
    }

    bool NativeWindowImpl_Ios::IsLandscape() const
    {
        UIInterfaceOrientation uiOrientation = m_nativeWindow.windowScene.interfaceOrientation;
        return uiOrientation == UIInterfaceOrientationLandscapeLeft || uiOrientation == UIInterfaceOrientationLandscapeRight;
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////
    class IosNativeWindowFactory 
        : public NativeWindow::ImplementationFactory
    {
    public:
        AZStd::unique_ptr<NativeWindow::Implementation> Create() override
        {
            return AZStd::make_unique<NativeWindowImpl_Ios>();
        }
    };

    ////////////////////////////////////////////////////////////////////////////////////////////////
    void NativeUISystemComponent::InitializeNativeWindowImplementationFactory()
    {
        m_nativeWindowImplFactory = AZStd::make_unique<IosNativeWindowFactory>();
        AZ::Interface<NativeWindow::ImplementationFactory>::Register(m_nativeWindowImplFactory.get());
    }
} // namespace AzFramework

