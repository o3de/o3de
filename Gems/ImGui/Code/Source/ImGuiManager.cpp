/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "ImGuiManager.h"
#include <ImGuiContextScope.h>
#include <AzCore/PlatformIncl.h>
#include <AzCore/Debug/Profiler.h>

#ifdef IMGUI_ENABLED

#include <AzCore/Console/IConsole.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/Jobs/Algorithms.h>
#include <AzCore/Jobs/JobCompletion.h>
#include <AzCore/Jobs/JobFunction.h>
#include <ImGuiBackend.h>
#include <AzCore/Settings/SettingsRegistry.h>
#include <AzCore/Time/ITime.h>
#include <AzFramework/Input/Buses/Requests/InputTextEntryRequestBus.h>
#include <AzFramework/Input/Devices/Mouse/InputDeviceMouse.h>
#include <AzFramework/Input/Devices/Keyboard/InputDeviceKeyboard.h>
#include <AzFramework/Input/Devices/Gamepad/InputDeviceGamepad.h>
#include <AzFramework/Input/Devices/Touch/InputDeviceTouch.h>
#include <AzFramework/Input/Devices/VirtualKeyboard/InputDeviceVirtualKeyboard.h>
#include <AzFramework/StringFunc/StringFunc.h>
#include <AzFramework/Viewport/ViewportBus.h>
#include <IConsole.h>
#include <imgui/imgui_internal.h>
#include <ISystem.h>
#include <sstream>
#include <string>

using namespace AzFramework;
using namespace ImGui;

// Wheel Delta const value.
static const constexpr uint32_t IMGUI_WHEEL_DELTA = 120; // From WinUser.h, for Linux

 constexpr static const char* ImguiConsoleKeyBindingRegPath = "/O3DE/Imgui/ConsoleKey";

AZ_DEFINE_BUDGET(ImGui);

/**
    An anonymous namespace containing helper functions for interoperating with AzFrameworkInput.
 */
namespace
{
    /**
        Utility function to map an AzFrameworkInput mouse device button to its integer index.

        @param inputChannelId the ID for an AzFrameworkInput mouse device button.
        @return the index of the indicated button, or -1 if not found.
     */
    unsigned int GetAzMouseButtonIndex(const InputChannelId& inputChannelId)
    {
        const auto& buttons = InputDeviceMouse::Button::All;
        const auto& it = AZStd::find(buttons.cbegin(), buttons.cend(), inputChannelId);
        return it != buttons.cend() ? static_cast<unsigned int>(it - buttons.cbegin()) : UINT_MAX;
    }

    /**
        Utility function to find an AzFrameworkInput device key from it's name.

        @param  the name of the AzFrameworkInput device key.
        @return the inputChannelId found or null otherwise.
     */
    const InputChannelId* GetAzKeyChannelId(const AZStd::string& inputChannelName)
    {
        const auto& keys = InputDeviceKeyboard::Key::All;
        const auto& it = AZStd::find_if(
            keys.cbegin(),
            keys.cend(),
            [&](const InputChannelId& inputChannel)
        {
                return AZ::StringFunc::Equal(inputChannel.GetName(), inputChannelName.c_str());
        });

        return it != keys.cend() ? &*it : nullptr;
    }
}

void ImGuiManager::Initialize()
{
    // Register for Buses
    ImGuiManagerBus::Handler::BusConnect();

    // Register for Input Notifications
    InputChannelEventListener::Connect();
    InputTextEventListener::Connect();

    // Create ImGui Context
    m_imguiContext = ImGui::CreateContext();
    ImGui::ImGuiContextScope contextScope(m_imguiContext);

    // Set config file
    ImGuiIO& io = ImGui::GetIO();
#if defined(IMGUI_DISABLE_AUTOMATIC_INI_SAVING_LOADING)
    io.IniFilename = nullptr;
#endif

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;

    // Set the initial Display Size (gets updated each frame anyway)
    io.DisplaySize.x = 1920;
    io.DisplaySize.y = 1080;

    // Create a default font
    io.Fonts->AddFontDefaultVector();
    io.Fonts->Build();
    io.Fonts->SetTexID(ImGui::FontTextureId);

    // Broadcast ImGui Ready to Listeners
    ImGuiUpdateListenerBus::Broadcast(&IImGuiUpdateListener::OnImGuiInitialize);
    m_button1Pressed = m_button2Pressed = false;
    m_menuBarStatusChanged = false;

    // See if a hardware mouse device is connected on startup, we will use it to help determine if we should draw the mouse cursor and turn on controller support by default if one is not found.
    //  Future work here could include responding to the mouse being connected and disconnected at run-time, but this is fine for now.
    const AzFramework::InputDevice* mouseDevice = AzFramework::InputDeviceRequests::FindInputDevice(AzFramework::InputDeviceMouse::Id);
    m_hardwardeMouseConnected = mouseDevice && mouseDevice->IsConnected();

    m_consoleKeyInputChannelId = InputDeviceKeyboard::Key::PunctuationTilde;
    if (AZ::SettingsRegistryInterface* settingsRegistry = AZ::SettingsRegistry::Get())
    {
        AZStd::string consoleKeyName;
        if (settingsRegistry->Get(consoleKeyName, ImguiConsoleKeyBindingRegPath);
            const InputChannelId* consoleKey = GetAzKeyChannelId(consoleKeyName))
        {
            m_consoleKeyInputChannelId = *consoleKey;
        }
    }

    AZ::Interface<ImGui::IImGuiManager>::Register(this);
}

void ImGuiManager::Shutdown()
{
    AZ::Interface<ImGui::IImGuiManager>::Unregister(this);

    if (!gEnv)
    {
        AZ_Warning("ImGuiManager", false, "%s %s", __func__, "gEnv Invalid -- Skipping ImGui Shutdown.");
        return;
    }
    // Unregister from Buses
    ImGuiManagerBus::Handler::BusDisconnect();
    InputChannelEventListener::Disconnect();
    InputTextEventListener::Disconnect();
    AzFramework::WindowNotificationBus::Handler::BusDisconnect();

    // Finally, destroy the ImGui Context.
    ImGui::DestroyContext(m_imguiContext);
}

void ImGui::ImGuiManager::OverrideRenderWindowSize(uint32_t width, uint32_t height)
{
    m_windowSize.m_width = width;
    m_windowSize.m_height = height;
    m_overridingWindowSize = true;
    // Don't listen for window updates if our window size is being overridden
    AzFramework::WindowNotificationBus::Handler::BusDisconnect();
}

void ImGui::ImGuiManager::RestoreRenderWindowSizeToDefault()
{
    m_overridingWindowSize = false;
    InitWindowSize();
}

void ImGui::ImGuiManager::SetDpiScalingFactor(float dpiScalingFactor)
{
    ImGui::ImGuiContextScope contextScope(m_imguiContext);
    ImGui::GetStyle().FontScaleMain = dpiScalingFactor;
}

float ImGui::ImGuiManager::GetDpiScalingFactor() const
{
    ImGui::ImGuiContextScope contextScope(m_imguiContext);
    return ImGui::GetStyle().FontScaleMain;
}

ImDrawData* ImGui::ImGuiManager::GetImguiDrawData()
{
    AZ_PROFILE_FUNCTION(ImGui);

    if (m_clientMenuBarState == DisplayState::Hidden)
    {
        m_pendingTextInputEvents.clear();

        // the first frame that this is true means that it has been deactivated, the following condtional is to avoid
        // continuous bus notifications
        if (m_imGuiBroadcastState.m_deactivationBroadcastStatus == ImGuiStateBroadcast::NotBroadcast)
        {
            AzFramework::ViewportImGuiNotificationBus::Broadcast(&AzFramework::ViewportImGuiNotificationBus::Events::OnImGuiDeactivated);
            m_imGuiBroadcastState.m_deactivationBroadcastStatus = ImGuiStateBroadcast::Broadcast;

            // reset the following state to ActivationNotBroadcasted so when ImGui is first activated,
            // it sends the activation bus notification
            m_imGuiBroadcastState.m_activationBroadcastStatus = ImGuiStateBroadcast::NotBroadcast;
        } 
        return nullptr;
    }
    else if (auto* console = AZ::Interface<AZ::IConsole>::Get(); console != nullptr)
    {
        int consoleDeactivated = 0;
        console->GetCvarValue("sys_DeactivateConsole", consoleDeactivated);
        if (consoleDeactivated != 0)
        {
            ToggleToImGuiVisibleState(DisplayState::Hidden);
            return nullptr;
        }
    }

    ImGui::ImGuiContextScope contextScope(m_imguiContext);

    // Update Display Size
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = m_lastRenderResolution;
    FlushPendingTextInputEvents(io);

    if (m_clientMenuBarState == DisplayState::Visible)
    {
        if (IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse))
        {
            const auto controllerValue = [this](ImGuiKey key)
            {
                return m_controllerValues[key - ImGuiKey_GamepadStart];
            };
            const float horizontal = controllerValue(ImGuiKey_GamepadLStickRight) - controllerValue(ImGuiKey_GamepadLStickLeft);
            const float vertical = controllerValue(ImGuiKey_GamepadLStickDown) - controllerValue(ImGuiKey_GamepadLStickUp);
            m_controllerMousePosition[0] = AZ::GetClamp(m_controllerMousePosition[0] + horizontal * m_controllerMouseSensitivity, 0.0f, io.DisplaySize.x);
            m_controllerMousePosition[1] = AZ::GetClamp(m_controllerMousePosition[1] + vertical * m_controllerMouseSensitivity, 0.0f, io.DisplaySize.y);
            io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
            io.AddMousePosEvent(m_controllerMousePosition[0], m_controllerMousePosition[1]);
            io.AddMouseButtonEvent(0, controllerValue(ImGuiKey_GamepadFaceDown) > 0.1f);
            io.AddMouseButtonEvent(1, controllerValue(ImGuiKey_GamepadFaceRight) > 0.1f);
        }
        else if (m_useLastPrimaryTouchPosition)
        {
            m_controllerMousePosition[0] = m_lastPrimaryTouchPosition[0];
            m_controllerMousePosition[1] = m_lastPrimaryTouchPosition[1];
            m_useLastPrimaryTouchPosition = false;
        }
        else
        {
            AZ::Vector2 systemCursorPositionNormalized = AZ::Vector2::CreateZero();
            InputSystemCursorRequestBus::EventResult(
                systemCursorPositionNormalized,
                InputDeviceMouse::Id,
                &InputSystemCursorRequests::GetSystemCursorPositionNormalized);

            m_controllerMousePosition[0] = systemCursorPositionNormalized.GetX() * m_lastRenderResolution.x;
            m_controllerMousePosition[1] = systemCursorPositionNormalized.GetY() * m_lastRenderResolution.y;
            io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
            io.AddMousePosEvent(m_controllerMousePosition[0], m_controllerMousePosition[1]);
        }
    }

    // If no item and no window is focused, we should artificially add focus to the Main Menu Bar, to save 1 step when navigating with a controller.
    if (!ImGui::IsAnyItemFocused() && !ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow))
    {
        ImGuiWindow* mainMenuWin = ImGui::FindWindowByName("##MainMenuBar");
        if (mainMenuWin)
        {
            ImGui::GetCurrentContext()->NavLayer = ImGuiNavLayer_Menu;
            ImGui::GetCurrentContext()->NavWindow = mainMenuWin;
            ImGui::NavInitWindow(mainMenuWin, true);
        }
    }

    // Show or hide the virtual keyboard as necessary
    bool hasTextEntryStarted = false;
    AzFramework::InputTextEntryRequestBus::EventResult(hasTextEntryStarted,
                                                       AzFramework::InputDeviceVirtualKeyboard::Id,
                                                       &AzFramework::InputTextEntryRequests::HasTextEntryStarted);
    if (io.WantTextInput && !hasTextEntryStarted)
    {
        AzFramework::InputTextEntryRequests::VirtualKeyboardOptions options;
        AzFramework::InputTextEntryRequestBus::Broadcast(&AzFramework::InputTextEntryRequests::TextEntryStart, options);
    }
    else if (!io.WantTextInput && hasTextEntryStarted)
    {
        AzFramework::InputTextEntryRequestBus::Broadcast(&AzFramework::InputTextEntryRequests::TextEntryStop);
    }

    // Feed input and timing before Dear ImGui starts the frame.
    const float deltaTime = AZ::TimeUsToSeconds(AZ::GetSimulationTickDeltaTimeUs());
    io.DeltaTime = 1.0f / 60.0f;
    if (deltaTime > 0.0f)
    {
        io.DeltaTime = deltaTime;
    }
    ImGui::NewFrame();

    AZ::u32 backBufferWidth = m_windowSize.m_width;
    AZ::u32 backBufferHeight = m_windowSize.m_height;

    // Find ImGui Render Resolution. 
    int renderRes[2];
    switch (m_resolutionMode)
    {
        default:
            break;

        case ImGuiResolutionMode::LockToResolution:
            renderRes[0] = static_cast<int>(m_renderResolution.x);
            renderRes[1] = static_cast<int>(m_renderResolution.y);
            break;

        case ImGuiResolutionMode::MatchRenderResolution:
            renderRes[0] = backBufferWidth;
            renderRes[1] = backBufferHeight;
            break;

        case ImGuiResolutionMode::MatchToMaxRenderResolution:
            if (backBufferWidth <= static_cast<AZ::u32>(m_renderResolution.x))
            {
                renderRes[0] = backBufferWidth;
                renderRes[1] = backBufferHeight;
            }
            else
            {
                renderRes[0] = static_cast<int>(m_renderResolution.x);
                renderRes[1] = static_cast<int>(m_renderResolution.y);
            }
            break;
    }

    ImVec2 scaleRects(  static_cast<float>(backBufferWidth) / static_cast<float>(renderRes[0]),
                        static_cast<float>(backBufferHeight / static_cast<float>(renderRes[1])));

    // Save off the last render resolution for input
    m_lastRenderResolution.x = static_cast<float>(renderRes[0]);
    m_lastRenderResolution.y = static_cast<float>(renderRes[1]);

    // Trigger all listeners to run their updates
    ImGuiUpdateListenerBus::Broadcast(&ImGuiUpdateListenerBus::Events::OnImGuiUpdate);

    // Draw ImGui's software cursor only when there is no system cursor to rely on, otherwise two cursors are shown.
    // This is evaluated every frame because the system cursor state can change while ImGui is open, and because
    // ImGui can also be shown through SetDisplayState (imgui_EnableImGui), which leaves the system cursor untouched.
    // - Controller mouse mode moves a virtual cursor independently of the system cursor.
    // - A hardware mouse only needs the software cursor while the system cursor is hidden.
    AzFramework::SystemCursorState systemCursorState = AzFramework::SystemCursorState::Unknown;
    InputSystemCursorRequestBus::EventResult(systemCursorState, InputDeviceMouse::Id, &InputSystemCursorRequests::GetSystemCursorState);
    const bool systemCursorHidden = systemCursorState == AzFramework::SystemCursorState::ConstrainedAndHidden ||
                                    systemCursorState == AzFramework::SystemCursorState::UnconstrainedAndHidden;
    io.MouseDrawCursor = IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse) ||
                         (m_hardwardeMouseConnected && systemCursorHidden);

    // Run imgui's internal render and retrieve resulting draw data
    ImGui::Render();
    ImDrawData* drawData = ImGui::GetDrawData();
    if (drawData != nullptr)
    {
        // Supply Scale Rects
        drawData->ScaleClipRects(scaleRects);
    }

    if (m_imGuiBroadcastState.m_activationBroadcastStatus == ImGuiStateBroadcast::NotBroadcast)
    {
        AzFramework::ViewportImGuiNotificationBus::Broadcast(&AzFramework::ViewportImGuiNotificationBus::Events::OnImGuiActivated);
        m_imGuiBroadcastState.m_activationBroadcastStatus = ImGuiStateBroadcast::Broadcast;
        m_imGuiBroadcastState.m_deactivationBroadcastStatus = ImGuiStateBroadcast::NotBroadcast;
    }

    // Clear the simulated backspace key
    if (m_simulateBackspaceKeyPressed)
    {
        io.AddKeyEvent(ImGuiKey_Backspace, false);
        m_simulateBackspaceKeyPressed = false;
    }

    return drawData;
}

/**
    @return true if input should be consumed, false otherwise.
 */
bool ImGuiManager::OnInputChannelEventFiltered(const InputChannel& inputChannel)
{
    if (!m_imguiContext)
    {
        return false;
    }

    ImGui::ImGuiContextScope contextScope(m_imguiContext);

    ImGuiIO& io = ImGui::GetIO();
    const InputChannelId& inputChannelId = inputChannel.GetInputChannelId();
    const InputDeviceId& inputDeviceId = inputChannel.GetInputDevice().GetInputDeviceId();

    // Preserve input order when text is followed by a key or pointer event.
    FlushPendingTextInputEvents(io);

    bool consumeEvent = false;

    // Handle Keyboard Inputs
    if (InputDeviceKeyboard::IsKeyboardDevice(inputDeviceId))
    {
        if (inputChannelId == m_consoleKeyInputChannelId)
        {
            m_consoleKeyDown = inputChannel.IsActive();
            if (inputChannel.IsStateBegan())
            {
                ToggleThroughImGuiVisibleState();
            }
        }

        const ImGuiKey key = ImGui::FindKeyboardKey(inputChannelId);
        if (m_clientMenuBarState == DisplayState::Visible && key != ImGuiKey_None)
        {
            if (key == ImGuiKey_Backspace && inputChannel.IsActive())
            {
                // A physical press takes over from any backspace synthesized from text earlier in the tick.
                m_simulateBackspaceKeyPressed = false;
            }
            ImGui::QueueKeyboardEvent(io, inputChannel, key);
        }
    }
    else if (InputDeviceGamepad::IsGamepadDevice(inputDeviceId))
    {
        const ImGuiKey key = ImGui::FindGamepadKey(inputChannelId);
        if (key != ImGuiKey_None)
        {
            const float value = inputChannel.GetValue();
            m_controllerValues[key - ImGuiKey_GamepadStart] = value;
            if (m_clientMenuBarState == DisplayState::Visible && (io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad))
            {
                io.AddKeyAnalogEvent(key, inputChannel.IsActive(), value);
            }
        }

        //Switch menu bar display only if two buttons are pressed at the same time
        if (inputChannelId == InputDeviceGamepad::Button::L1)
        {
            if (inputChannel.IsStateBegan())
            {
                m_button1Pressed = true;
            }
            if (inputChannel.IsStateEnded())
            {
                m_button1Pressed = false;
                m_menuBarStatusChanged = false;
            }
        }
        if (inputChannelId == InputDeviceGamepad::Button::R1)
        {
            if (inputChannel.IsStateBegan())
            {
                m_button2Pressed = true;
            }
            if (inputChannel.IsStateEnded())
            {
                m_button2Pressed = false;
                m_menuBarStatusChanged = false;
            }
        }
        if (!m_menuBarStatusChanged && m_button1Pressed && m_button2Pressed)
        {
            ToggleThroughImGuiVisibleState();
        }
    }

    // Handle Mouse Inputs
    else if (m_clientMenuBarState == DisplayState::Visible && InputDeviceMouse::IsMouseDevice(inputDeviceId))
    {
        const int mouseButtonIndex = GetAzMouseButtonIndex(inputChannelId);
        if (0 <= mouseButtonIndex && mouseButtonIndex < AZ_ARRAY_SIZE(io.MouseDown))
        {
            if (!IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse))
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                ImGui::QueuePointerPosition(io, inputChannel, m_lastRenderResolution);
                io.AddMouseButtonEvent(mouseButtonIndex, inputChannel.IsActive());
            }

            // only consume the event during edit mode in the editor so the viewport doesn't also respond to it
            consumeEvent = gEnv->IsEditing() && io.WantCaptureMouse;
        }
        else if (inputChannelId == InputDeviceMouse::Movement::Z)
        {
            io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
            if (!IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse))
            {
                ImGui::QueuePointerPosition(io, inputChannel, m_lastRenderResolution);
            }
            io.AddMouseWheelEvent(0.0f, inputChannel.GetValue() / static_cast<float>(IMGUI_WHEEL_DELTA));

            // only consume the event during edit mode in the editor so the viewport doesn't also respond to it
            consumeEvent = gEnv->IsEditing() && io.WantCaptureMouse;
        }
    }

    // Handle Touch Inputs
    else if (m_clientMenuBarState == DisplayState::Visible && InputDeviceTouch::IsTouchDevice(inputDeviceId))
    {
        const auto& touches = InputDeviceTouch::Touch::All;
        const auto touch = AZStd::find(touches.begin(), touches.end(), inputChannelId);
        const auto button = static_cast<ImGuiMouseButton>(touch - touches.begin());
        if (touch != touches.end() && button < ImGuiMouseButton_COUNT
            && (button > ImGuiMouseButton_Right || !IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse)))
        {
            io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
            if (button == ImGuiMouseButton_Left)
            {
                if (const auto* positionData2D = inputChannel.GetCustomData<InputChannel::PositionData2D>())
                {
                    m_lastPrimaryTouchPosition[0] = positionData2D->m_normalizedPosition.GetX() * m_lastRenderResolution.x;
                    m_lastPrimaryTouchPosition[1] = positionData2D->m_normalizedPosition.GetY() * m_lastRenderResolution.y;
                    m_useLastPrimaryTouchPosition = true;
                    io.AddMousePosEvent(m_lastPrimaryTouchPosition[0], m_lastPrimaryTouchPosition[1]);
                }
            }
            io.AddMouseButtonEvent(button, inputChannel.IsActive());
        }
    }

    // Handle Virtual Keyboard Inputs
    else if (m_clientMenuBarState == DisplayState::Visible
        && InputDeviceVirtualKeyboard::IsVirtualKeyboardDevice(inputDeviceId))
    {
        if (inputChannelId == InputDeviceVirtualKeyboard::Command::EditEnter)
        {
            // Earlier text has already been queued. Keep Enter ahead of any text that follows it.
            io.AddKeyEvent(ImGuiKey_Enter, true);
            io.AddKeyEvent(ImGuiKey_Enter, false);
        }
    }

    if (m_clientMenuBarState == DisplayState::Visible)
    {
        // If we have the Discrete Input Mode Enabled.. then consume the input here.
        if (m_enableDiscreteInputMode)
        {
            return true;
        }

        return consumeEvent;
    }

    // don't allow event capturing when ImGui isn't active
    return false;
}

bool ImGuiManager::IsControllerSupportModeEnabled(ImGuiControllerModeFlags::FlagType controllerMode) const
{
    return !!(m_controllerModeFlags & controllerMode);
}

void ImGuiManager::EnableControllerSupportMode(ImGuiControllerModeFlags::FlagType controllerMode, bool enable)
{
    ImGui::ImGuiContextScope contextScope(m_imguiContext);

    ImGuiIO& io = ImGui::GetIO();
    const bool wasControllerMouseEnabled = IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse);
    if (enable)
    {
        m_controllerModeFlags |= controllerMode;
    }
    else
    {
        m_controllerModeFlags &= ~controllerMode;
    }

    const bool controllerMouseEnabled = IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Mouse);
    const bool controllerNavigationEnabled = !controllerMouseEnabled && IsControllerSupportModeEnabled(ImGuiControllerModeFlags::Contextual);
    io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard);
    io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    if (!controllerMouseEnabled)
    {
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    }
    if (controllerNavigationEnabled)
    {
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    }

    if (m_clientMenuBarState == DisplayState::Visible)
    {
        if (wasControllerMouseEnabled != controllerMouseEnabled)
        {
            io.AddMouseButtonEvent(0, false);
            io.AddMouseButtonEvent(1, false);
        }
        for (const auto& mapping : ImGui::GamepadKeys)
        {
            float value = 0.0f;
            if (controllerNavigationEnabled)
            {
                value = m_controllerValues[mapping.m_key - ImGuiKey_GamepadStart];
            }
            io.AddKeyAnalogEvent(mapping.m_key, value > 0.0f, value);
        }
    }
}

bool ImGuiManager::OnInputTextEventFiltered(const AZStd::string& textUtf8)
{
    if (m_clientMenuBarState != DisplayState::Visible)
    {
        return false;
    }

    ImGui::ImGuiContextScope contextScope(m_imguiContext);

    ImGuiIO& io = ImGui::GetIO();
    if (m_consoleKeyDown)
    {
        return io.WantTextInput && m_clientMenuBarState == DisplayState::Visible;
    }

    m_pendingTextInputEvents.push_back(textUtf8);

    return io.WantTextInput;
}

void ImGuiManager::FlushPendingTextInputEvents(ImGuiIO& io)
{
    for (const AZStd::string& textUtf8 : m_pendingTextInputEvents)
    {
        if (textUtf8 == "\b")
        {
            const auto* physicalBackspace = InputChannelRequests::FindInputChannel(InputDeviceKeyboard::Key::EditBackspace);
            if (!physicalBackspace || !physicalBackspace->IsActive())
            {
                io.AddKeyEvent(ImGuiKey_Backspace, true);
                m_simulateBackspaceKeyPressed = true;
            }
        }
        else
        {
            io.AddInputCharactersUTF8(textUtf8.c_str());
        }
    }

    m_pendingTextInputEvents.clear();
}

void ImGuiManager::SetDisplayState(DisplayState state)
{
    m_clientMenuBarState = state;
    if (state == DisplayState::Hidden)
    {
        if (m_imguiContext)
        {
            ImGui::ImGuiContextScope contextScope(m_imguiContext);
            ImGuiIO& io = ImGui::GetIO();
            io.ClearEventsQueue();
            io.ClearInputKeys();
            io.ClearInputMouse();
        }
        m_pendingTextInputEvents.clear();
        m_useLastPrimaryTouchPosition = false;
        m_simulateBackspaceKeyPressed = false;
    }
}

void ImGuiManager::ToggleToImGuiVisibleState(DisplayState state)
{
    if (state != m_clientMenuBarState)
    {
        DisplayState initialState = m_clientMenuBarState;

        while (m_clientMenuBarState != state)
        {
            ToggleThroughImGuiVisibleState();

            // Prevent infinite loop if the Toggle function can't get to the desired state naturally
            if (m_clientMenuBarState == initialState)
            {
                AZ_Warning("ImGuiManager", false, "SetClientMenuBarState failed to naturally enter the reguested state");
                SetDisplayState(state);
                break;
            }
        }
    }
}

void ImGuiManager::ToggleThroughImGuiVisibleState()
{
    ImGui::ImGuiContextScope contextScope(m_imguiContext);

    switch (m_clientMenuBarState)
    {
        case DisplayState::Hidden:
            m_clientMenuBarState = DisplayState::Visible;
            
            if (gEnv->IsEditor() && !gEnv->IsEditorGameMode())
            {
                // Disable discrete input in edit mode because the user has to click in the viewport to navigate,
                // so there's no concern about ImGui mouse movements also navigating the camera.
                m_enableDiscreteInputMode = false;
            }
            else
            {
                // We're either in game launcher or in Editor game mode.
                // During gameplay, the mouse usually affects the camera, so we want the discrete mode to be available by default,
                // so the user can easily turn off gameplay input while interacting with ImGui.
                m_enableDiscreteInputMode = true;
            }

            // Fetch old cursor state
            AzFramework::InputSystemCursorRequestBus::EventResult(m_previousSystemCursorState,
                AzFramework::InputDeviceMouse::Id,
                &AzFramework::InputSystemCursorRequests::GetSystemCursorState);
            // Show and release the system cursor. The Editor relies on this state to pass input through to Qt in game mode.
            AzFramework::InputSystemCursorRequestBus::Event(AzFramework::InputDeviceMouse::Id,
                &AzFramework::InputSystemCursorRequests::SetSystemCursorState,
                AzFramework::SystemCursorState::UnconstrainedAndVisible);

            // Get window size if it wasn't initialized
            InitWindowSize();
            break;

        default:
        case DisplayState::Visible:
            SetDisplayState(DisplayState::Hidden);

            // Avoid hiding the cursor when in the Editor and not in game mode
            const bool inGame = !gEnv->IsEditor() || gEnv->IsEditorGameMode(); 
            const bool cursorWasVisible = m_previousSystemCursorState == AzFramework::SystemCursorState::ConstrainedAndVisible ||
                                          m_previousSystemCursorState == AzFramework::SystemCursorState::UnconstrainedAndVisible;
            if (inGame || cursorWasVisible)
            {
                AzFramework::InputSystemCursorRequestBus::Event(AzFramework::InputDeviceMouse::Id,
                    &AzFramework::InputSystemCursorRequests::SetSystemCursorState,
                    m_previousSystemCursorState);
            }
            m_previousSystemCursorState = AzFramework::SystemCursorState::Unknown;

            break;
    }

    m_menuBarStatusChanged = true;
    m_setEnabledEvent.Signal(m_clientMenuBarState == DisplayState::Hidden);
}

void ImGuiManager::OnResolutionChanged(uint32_t width, uint32_t height)
{
    m_windowSize.m_width = width;
    m_windowSize.m_height = height;
}

void ImGuiManager::InitWindowSize()
{
    // We only need to initialize the window size by querying the window the first time.
    // After that we will get OnWindowResize notifications
    if (!m_overridingWindowSize && !AzFramework::WindowNotificationBus::Handler::BusIsConnected())
    {
        AzFramework::NativeWindowHandle windowHandle = nullptr;
        AzFramework::WindowSystemRequestBus::BroadcastResult(windowHandle, &AzFramework::WindowSystemRequestBus::Events::GetDefaultWindowHandle);

        if (windowHandle)
        {
            AzFramework::WindowRequestBus::EventResult(m_windowSize, windowHandle, &AzFramework::WindowRequestBus::Events::GetRenderResolution);
            AzFramework::WindowNotificationBus::Handler::BusConnect(windowHandle);
        }
    }
}


//////  IMGUI CVAR STUFF /////////

namespace ImGuiCVARNames
{
    static const char* s_imgui_AutoEnableComponents_Name =          "imgui_AutoEnableComponents";
    static const char* s_imgui_DiscreteInputMode_Name =             "imgui_DiscreteInputMode";
    static const char* s_imgui_EnableAssetExplorer_Name =           "imgui_EnableAssetExplorer";
    static const char* s_imgui_EnableCameraMonitor_Name =           "imgui_EnableCameraMonitor";
    static const char* s_imgui_EnableEntityOutliner_Name =          "imgui_EnableEntityOutliner";
    static const char* s_imgui_EnableImGui_Name =                   "imgui_EnableImGui";
    static const char* s_imgui_EnableController_Name =              "imgui_EnableController";
    static const char* s_imgui_EnableControllerMouse_Name =         "imgui_EnableControllerMouse";
    static const char* s_imgui_ControllerMouseSensitivity_Name =    "imgui_ControllerMouseSensitivity";
}

void OnAutoEnableComponentsCBFunc(ICVar* pArgs)
{
    std::string token;
    std::istringstream tokenStream(pArgs->GetString());
    while (std::getline(tokenStream, token, ','))
    {
        AZStd::string enableSearchString = token.c_str();
        ImGui::ImGuiEntityOutlinerRequestBus::Broadcast(&ImGui::IImGuiEntityOutlinerRequests::AddAutoEnableSearchString, enableSearchString);
    }
}

void OnEnableEntityOutlinerCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiEntityOutlinerRequestBus::Broadcast(&ImGui::IImGuiEntityOutlinerRequests::SetEnabled, pArgs->GetIVal() != 0);
}

void OnEnableAssetExplorerCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiAssetExplorerRequestBus::Broadcast(&ImGui::IImGuiAssetExplorerRequests::SetEnabled, pArgs->GetIVal() != 0);
}

void OnEnableCameraMonitorCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiCameraMonitorRequestBus::Broadcast(&ImGui::IImGuiCameraMonitorRequests::SetEnabled, pArgs->GetIVal() != 0);
}

void OnShowImGuiCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiManagerBus::Broadcast(&ImGui::IImGuiManager::SetDisplayState, pArgs->GetIVal() != 0 ? ImGui::DisplayState::Visible : ImGui::DisplayState::Hidden);
}

void OnDiscreteInputModeCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiManagerBus::Broadcast(&ImGui::IImGuiManager::SetEnableDiscreteInputMode, pArgs->GetIVal() != 0 );
}

void OnEnableControllerCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiManagerBus::Broadcast(&ImGui::IImGuiManager::EnableControllerSupportMode, ImGuiControllerModeFlags::Contextual, (pArgs->GetIVal() != 0));
}

void OnEnableControllerMouseCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiManagerBus::Broadcast(&ImGui::IImGuiManager::EnableControllerSupportMode, ImGuiControllerModeFlags::Mouse, (pArgs->GetIVal() != 0));
}

void OnControllerMouseSensitivityCBFunc(ICVar* pArgs)
{
    ImGui::ImGuiManagerBus::Broadcast(&ImGui::IImGuiManager::SetControllerMouseSensitivity, pArgs->GetFVal());
}


void ImGuiManager::RegisterImGuiCVARs()
{
    // These are already checked before we enter this function, but lets make double sure and prevent crashes.
    if (!gEnv || !gEnv->pConsole)
    {
        return;
    }

    // We should also just make sure we aren't registering these twice. Check by just checking the first one.
    if (gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableImGui_Name) != nullptr)
    {
        return;
    }

    // Register CVARs
    gEnv->pConsole->RegisterString(ImGuiCVARNames::s_imgui_AutoEnableComponents_Name, nullptr, VF_DEV_ONLY, CVARHELP("Enable ImGui Components by search string, as they are added to the Scene. Comma delimited list."), OnAutoEnableComponentsCBFunc);
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_EnableImGui_Name, 0, VF_DEV_ONLY, CVARHELP("Enable ImGui on Startup"), OnShowImGuiCBFunc);
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_EnableEntityOutliner_Name, 0, VF_DEV_ONLY, CVARHELP("Enable ImGui Entity Outliner on Startup"), OnEnableEntityOutlinerCBFunc);
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_EnableCameraMonitor_Name, 0, VF_DEV_ONLY, CVARHELP("Enable ImGui Camera Monitor on Startup"), OnEnableCameraMonitorCBFunc);
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_EnableAssetExplorer_Name, 0, VF_DEV_ONLY, CVARHELP("Enable ImGui Asset Explorer on Startup"), OnEnableAssetExplorerCBFunc);
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_DiscreteInputMode_Name, 0, VF_DEV_ONLY, CVARHELP("Enable ImGui Discrete Input Mode, adds a 2nd Visibility Mode, with the 1st having input going toward ImGui and the 2nd having input going toward the game. If not set, Input will go to both ImGui and the game when ImGui is enabled."), OnDiscreteInputModeCBFunc);
    // Enable the Contextual Controller support by default when the hardware mouse is not detected.
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_EnableController_Name, (m_hardwardeMouseConnected ? 0 : 1), VF_DEV_ONLY, CVARHELP("Enable ImGui Controller support. Default to Off on PC, On on Console."), OnEnableControllerCBFunc);
    gEnv->pConsole->RegisterInt(ImGuiCVARNames::s_imgui_EnableControllerMouse_Name, 0, VF_DEV_ONLY, CVARHELP("Enable ImGui Controller Mouse support. Default to Off on PC, On on Console."), OnEnableControllerMouseCBFunc);
    gEnv->pConsole->RegisterFloat(ImGuiCVARNames::s_imgui_ControllerMouseSensitivity_Name, 5.0f, VF_DEV_ONLY, CVARHELP("ImGui Controller Mouse Sensitivty. Frame Multiplier for stick mouse sensitivity"), OnControllerMouseSensitivityCBFunc);

    // Init CVARs to current values
    OnAutoEnableComponentsCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_AutoEnableComponents_Name));
    OnShowImGuiCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableImGui_Name));
    OnEnableAssetExplorerCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableAssetExplorer_Name));
    OnEnableCameraMonitorCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableCameraMonitor_Name));
    OnEnableEntityOutlinerCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableEntityOutliner_Name));
    OnDiscreteInputModeCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_DiscreteInputMode_Name));
    OnEnableControllerCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableController_Name));
    OnEnableControllerMouseCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_EnableControllerMouse_Name));
    OnControllerMouseSensitivityCBFunc(gEnv->pConsole->GetCVar(ImGuiCVARNames::s_imgui_ControllerMouseSensitivity_Name));
}
//////  IMGUI CVAR STUFF /////////

void AddMenuItemHelper(bool& control, const char* show, const char* hide)
{
    if (control)
    {
        if (ImGui::MenuItem(hide))
        {
            control = false;
        }
    }
    else if (ImGui::MenuItem(show))
    {
        control = true;
    }
}

#endif // ~IMGUI_ENABLED
