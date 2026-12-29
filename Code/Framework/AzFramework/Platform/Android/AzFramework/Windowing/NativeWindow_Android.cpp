/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzFramework/Components/NativeUISystemComponent.h>
#include <AzFramework/Windowing/NativeWindow.h>
#include <AzCore/Android/Utils.h>
#include <AzCore/Android/AndroidEnv.h>
#include <AzCore/Android/JNI/JNI.h>
#include <AzCore/Android/Utils.h>
#include <android/native_window.h>
#include <android/api-level.h>

namespace AzFramework
{
    class NativeWindowImpl_Android final
        : public NativeWindow::Implementation
    {
    public:
        AZ_CLASS_ALLOCATOR(NativeWindowImpl_Android, AZ::SystemAllocator);
        NativeWindowImpl_Android() = default;
        ~NativeWindowImpl_Android() override = default;

        // NativeWindow::Implementation overrides...
        void InitWindowInternal(const AZStd::string& title,
                        const WindowGeometry& geometry,
                        const WindowStyleMasks& styleMasks) override;
        NativeWindowHandle GetWindowHandle() const override;
        uint32_t GetDisplayRefreshRate() const override;
        void SetRenderResolution(WindowSize resolution) override;


    private:
        ANativeWindow* m_nativeWindow = nullptr;
    };

    void NativeWindowImpl_Android::InitWindowInternal(
        [[maybe_unused]] const AZStd::string& title,
        const WindowGeometry& geometry,
        [[maybe_unused]]const WindowStyleMasks& styleMasks)
    {
        m_nativeWindow = AZ::Android::Utils::GetWindow();

        int windowWidth = 0;
        int windowHeight = 0;
        // Window size is determinate by the OS. We cannot set it like in other systems.
        if (AZ::Android::Utils::GetWindowSize(windowWidth, windowHeight))
        {
            // Use the size returned by the OS (most likely the fullscreen size).
            m_width = static_cast<uint32_t>(windowWidth);
            m_height = static_cast<uint32_t>(windowHeight);
        }
        else
        {
            AZ_Error("NativeWindow", false, "Failed to get native window size");
            m_width = geometry.m_width;
            m_height = geometry.m_height;
        }

        if (m_nativeWindow)
        {
            // Set the resolution to the same size of the window.
            ANativeWindow_setBuffersGeometry(m_nativeWindow, m_width, m_height, ANativeWindow_getFormat(m_nativeWindow));
        }
    }

    NativeWindowHandle NativeWindowImpl_Android::GetWindowHandle() const
    {
        return reinterpret_cast<NativeWindowHandle>(m_nativeWindow);
    }

    uint32_t NativeWindowImpl_Android::GetDisplayRefreshRate() const
    {
        JNIEnv* jniEnv = AZ::Android::JNI::GetEnv();
        if (!jniEnv)
        {
            AZ_Warning("NativeWindow", false, "JNIEnv is null, falling back to 60Hz");
            return 60;
        }

        jobject activity = AZ::Android::Utils::GetActivityRef();
        jclass activityClass = AZ::Android::Utils::GetActivityClassRef();
        if (!activity || !activityClass)
        {
            AZ_Warning("NativeWindow", false, "Activity ref is null, falling back to 60Hz");
            return 60;
        }

        jstring displayServiceName = nullptr;
        jobject displayManager = nullptr;
        jclass displayManagerClass = nullptr;
        jobject display = nullptr;
        jclass displayClass = nullptr;
        jobject displayMode = nullptr;
        jclass displayModeClass = nullptr;

        auto releaseLocalRef = [jniEnv](jobject localRef)
        {
            if (localRef)
            {
                jniEnv->DeleteLocalRef(localRef);
            }
        };
        auto releaseLocalRefs = [&]()
        {
            releaseLocalRef(displayServiceName);
            releaseLocalRef(displayManager);
            releaseLocalRef(displayManagerClass);
            releaseLocalRef(display);
            releaseLocalRef(displayClass);
            releaseLocalRef(displayMode);
            releaseLocalRef(displayModeClass);
        };
        auto failAndFallback = [&](const char* reason) -> uint32_t
        {
            releaseLocalRefs();
            if (jniEnv->ExceptionCheck())
            {
                HANDLE_JNI_EXCEPTION(jniEnv);
            }
            AZ_Warning("NativeWindow", false, "%s, falling back to 60Hz", reason);
            return 60;
        };

        // Below the way we get the target SDK requires Android API level 24 (Android 7.0).
        // Considering our supported platforms, and to keep the code from getting uglier,
        // We call this function directly.
        int targetSdk = android_get_application_target_sdk_version();

        // Display.Mode.getRefreshRate() returns the physical/hardware refresh rate only when
        // the app targets Android 12 (API 31) or higher. Below that, it may return the app
        // frame rate instead (DISPLAY_MODE_RETURNS_PHYSICAL_REFRESH_RATE).
        if (targetSdk < 31)
        {
            AZ_WarningOnce(
                "NativeWindow",
                false,
                "targetSdkVersion is %d (below 31). Display.Mode.getRefreshRate() may not return the hardware refresh rate.",
                targetSdk);
        }

        jmethodID getSystemService =
            jniEnv->GetMethodID(activityClass, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
        if (!getSystemService)
        {
            return failAndFallback("Failed to get DisplayManager");
        }

        displayServiceName = jniEnv->NewStringUTF("display");
        if (!displayServiceName)
        {
            return failAndFallback("Failed to get DisplayManager");
        }

        displayManager = jniEnv->CallObjectMethod(activity, getSystemService, displayServiceName);
        if (!displayManager || jniEnv->ExceptionCheck())
        {
            return failAndFallback("Failed to get DisplayManager");
        }

        displayManagerClass = jniEnv->GetObjectClass(displayManager);
        if (!displayManagerClass)
        {
            return failAndFallback("Failed to get default Display");
        }

        jmethodID getDisplay = jniEnv->GetMethodID(displayManagerClass, "getDisplay", "(I)Landroid/view/Display;");
        if (!getDisplay)
        {
            return failAndFallback("Failed to get default Display");
        }

        constexpr jint defaultDisplayId = 0; // Display.DEFAULT_DISPLAY
        display = jniEnv->CallObjectMethod(displayManager, getDisplay, defaultDisplayId);
        if (!display || jniEnv->ExceptionCheck())
        {
            return failAndFallback("Failed to get default Display");
        }

        displayClass = jniEnv->GetObjectClass(display);
        if (!displayClass)
        {
            return failAndFallback("Failed to get Display.Mode");
        }

        jmethodID getMode = jniEnv->GetMethodID(displayClass, "getMode", "()Landroid/view/Display$Mode;");
        if (!getMode)
        {
            return failAndFallback("Failed to get Display.Mode");
        }

        displayMode = jniEnv->CallObjectMethod(display, getMode);
        if (!displayMode || jniEnv->ExceptionCheck())
        {
            return failAndFallback("Failed to get Display.Mode");
        }

        displayModeClass = jniEnv->GetObjectClass(displayMode);
        if (!displayModeClass)
        {
            return failAndFallback("Failed to find Display.Mode.getRefreshRate");
        }

        jmethodID getRefreshRate = jniEnv->GetMethodID(displayModeClass, "getRefreshRate", "()F");
        if (!getRefreshRate)
        {
            return failAndFallback("Failed to find Display.Mode.getRefreshRate");
        }

        jfloat refreshRate = jniEnv->CallFloatMethod(displayMode, getRefreshRate);
        if (jniEnv->ExceptionCheck() || refreshRate <= 0.0f)
        {
            return failAndFallback("Failed to query display refresh rate");
        }

        releaseLocalRefs();

        // Round to nearest integer (e.g. 59.94f -> 60)
        return static_cast<uint32_t>(refreshRate + 0.5f);
    }

    void NativeWindowImpl_Android::SetRenderResolution(WindowSize resolution)
    {
        WindowSize newResolution = resolution;
        if (m_nativeWindow)
        {
            // Fit the aspect ratio of the resolution so it matches the aspect ratio of the window
            // so when the window image is scaled by the OS compositor, it doesn't look stretched in any direction.
            float aspectRatio = static_cast<float>(m_width) / m_height;
            if (aspectRatio > 1.0f)
            {
                newResolution.m_width = AZStd::max(resolution.m_width, resolution.m_height);
                newResolution.m_height = newResolution.m_width / aspectRatio;
            }
            else
            {
                newResolution.m_height = AZStd::max(resolution.m_width, resolution.m_height);
                newResolution.m_width = newResolution.m_height * aspectRatio;
            }
            ANativeWindow_setBuffersGeometry(
                m_nativeWindow, newResolution.m_width, newResolution.m_height, ANativeWindow_getFormat(m_nativeWindow));
        }
        NativeWindow::Implementation::SetRenderResolution(newResolution);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////
    class AndroidNativeWindowFactory 
        : public NativeWindow::ImplementationFactory
    {
    public:
        AZStd::unique_ptr<NativeWindow::Implementation> Create() override
        {
            return AZStd::make_unique<NativeWindowImpl_Android>();
        }
    };

    ////////////////////////////////////////////////////////////////////////////////////////////////
    void NativeUISystemComponent::InitializeNativeWindowImplementationFactory()
    {
        m_nativeWindowImplFactory = AZStd::make_unique<AndroidNativeWindowFactory>();
        AZ::Interface<NativeWindow::ImplementationFactory>::Register(m_nativeWindowImplFactory.get());
    }
} // namespace AzFramework
