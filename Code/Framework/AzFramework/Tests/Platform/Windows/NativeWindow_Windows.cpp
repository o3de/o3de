/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/PlatformIncl.h>
#include <AzFramework/Windowing/NativeWindow.h>
#include <Tests/NativeWindowTestFixtures.h>

using namespace AzFramework;

namespace UnitTest
{
    static void DispatchKeyDown(
        NativeWindowHandle windowHandle,
        UINT messageType,
        WPARAM key,
        LPARAM keyFlags = 0)
    {
        const auto hwnd = static_cast<HWND>(windowHandle);
        const auto scanCode = static_cast<LPARAM>(MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC));
        SendMessageW(hwnd, messageType, key, 1 | ((scanCode | keyFlags) << 16));

        // DefWindowProc can post a follow-up command to the test window.
        MSG message{};
        for (int i = 0; i < 100 && PeekMessageW(&message, hwnd, 0, 0, PM_REMOVE); ++i)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    class NativeWindowSystemKeyTest
        : public NativeWindowTest
        , public ::testing::WithParamInterface<bool>
    {
    };

    TEST_P(NativeWindowSystemKeyTest, AltF4DeactivatesWindowAndNotifiesListeners)
    {
        // Match the game launcher's resizable window style.
        const WindowStyleMasks styleMasks{ WindowStyleMasks::WINDOW_STYLE_RESIZEABLE };
        NativeWindow nativeWindow("System key test", WindowGeometry(0, 0, 640, 480), styleMasks);
        const auto handle = nativeWindow.GetWindowHandle();
        ASSERT_NE(handle, nullptr);
        NativeWindowListener listener(handle);
        nativeWindow.Activate();
        ASSERT_TRUE(nativeWindow.IsActive());

        const bool fullscreen = GetParam();
        nativeWindow.SetFullScreenState(fullscreen);
        ASSERT_EQ(nativeWindow.GetFullScreenState(), fullscreen);
        ASSERT_FALSE(listener.m_wasOnWindowClosedReceived);

        DispatchKeyDown(handle, WM_SYSKEYDOWN, VK_F4, KF_ALTDOWN);

        EXPECT_FALSE(nativeWindow.IsActive());
        EXPECT_TRUE(listener.m_wasOnWindowClosedReceived);
    }

    INSTANTIATE_TEST_SUITE_P(WindowModes, NativeWindowSystemKeyTest, ::testing::Bool());

    TEST_F(NativeWindowTest, AltEnterStillTogglesFullscreen)
    {
        NativeWindow nativeWindow("System key test", WindowGeometry(0, 0, 640, 480));
        const auto handle = nativeWindow.GetWindowHandle();
        ASSERT_NE(handle, nullptr);
        NativeWindowListener listener(handle);
        nativeWindow.Activate();
        ASSERT_TRUE(nativeWindow.IsActive());
        ASSERT_FALSE(nativeWindow.GetFullScreenState());

        DispatchKeyDown(handle, WM_SYSKEYDOWN, VK_RETURN, KF_ALTDOWN);
        EXPECT_TRUE(nativeWindow.GetFullScreenState());
        EXPECT_TRUE(nativeWindow.IsActive());
        EXPECT_FALSE(listener.m_wasOnWindowClosedReceived);

        DispatchKeyDown(handle, WM_SYSKEYDOWN, VK_RETURN, KF_ALTDOWN);
        EXPECT_FALSE(nativeWindow.GetFullScreenState());
        EXPECT_TRUE(nativeWindow.IsActive());
        EXPECT_FALSE(listener.m_wasOnWindowClosedReceived);
    }

    TEST_F(NativeWindowTest, F4WithoutAltDoesNotCloseWindow)
    {
        NativeWindow nativeWindow("System key test", WindowGeometry(0, 0, 640, 480));
        const auto handle = nativeWindow.GetWindowHandle();
        ASSERT_NE(handle, nullptr);
        NativeWindowListener listener(handle);
        nativeWindow.Activate();
        ASSERT_TRUE(nativeWindow.IsActive());

        DispatchKeyDown(handle, WM_KEYDOWN, VK_F4);
        EXPECT_TRUE(nativeWindow.IsActive());
        EXPECT_FALSE(listener.m_wasOnWindowClosedReceived);
    }
} // namespace UnitTest
