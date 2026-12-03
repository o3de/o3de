/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/UnitTest/TestTypes.h>
#include <AzFramework/Components/NativeUISystemComponent.h>
#include <AzFramework/Windowing/WindowBus.h>

namespace UnitTest
{
    class NativeWindowTest : public LeakDetectionFixture
    {
    public:
        NativeWindowTest()
            : m_nativeUiComponent(AZStd::make_unique<AzFramework::NativeUISystemComponent>())
        {
        }

    private:
        AZStd::unique_ptr<AzFramework::NativeUISystemComponent> m_nativeUiComponent;
    };

    class NativeWindowListener : public AzFramework::WindowNotificationBus::Handler
    {
    public:
        explicit NativeWindowListener(AzFramework::NativeWindowHandle windowHandle)
            : m_windowHandle(windowHandle)
        {
            BusConnect(m_windowHandle);
        }

        ~NativeWindowListener() override
        {
            BusDisconnect(m_windowHandle);
        }

        void OnWindowResized(uint32_t, uint32_t) override
        {
            m_wasOnWindowResizedReceived = true;
        }

        void OnWindowClosed() override
        {
            m_wasOnWindowClosedReceived = true;
        }

        AzFramework::NativeWindowHandle m_windowHandle = nullptr;
        bool m_wasOnWindowResizedReceived = false;
        bool m_wasOnWindowClosedReceived = false;
    };
} // namespace UnitTest
