/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzFramework/Input/Devices/Gamepad/InputDeviceGamepad.h>
#include <AzFramework/Input/Devices/Keyboard/InputDeviceKeyboard.h>
#include <imgui/imgui.h>

namespace ImGui
{
    inline constexpr ImTextureID FontTextureId = 1;

    struct KeyMapping final
    {
        AzFramework::InputChannelId m_channel;
        ImGuiKey m_key;
    };

    constexpr ImGuiKey FindKeyboardKey(const AzFramework::InputChannelId& channel)
    {
        switch (static_cast<AZ::u32>(channel.GetNameCrc32()))
        {
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric0.GetNameCrc32(): return ImGuiKey_0;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric1.GetNameCrc32(): return ImGuiKey_1;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric2.GetNameCrc32(): return ImGuiKey_2;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric3.GetNameCrc32(): return ImGuiKey_3;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric4.GetNameCrc32(): return ImGuiKey_4;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric5.GetNameCrc32(): return ImGuiKey_5;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric6.GetNameCrc32(): return ImGuiKey_6;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric7.GetNameCrc32(): return ImGuiKey_7;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric8.GetNameCrc32(): return ImGuiKey_8;
        case AzFramework::InputDeviceKeyboard::Key::Alphanumeric9.GetNameCrc32(): return ImGuiKey_9;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericA.GetNameCrc32(): return ImGuiKey_A;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericB.GetNameCrc32(): return ImGuiKey_B;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericC.GetNameCrc32(): return ImGuiKey_C;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericD.GetNameCrc32(): return ImGuiKey_D;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericE.GetNameCrc32(): return ImGuiKey_E;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericF.GetNameCrc32(): return ImGuiKey_F;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericG.GetNameCrc32(): return ImGuiKey_G;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericH.GetNameCrc32(): return ImGuiKey_H;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericI.GetNameCrc32(): return ImGuiKey_I;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericJ.GetNameCrc32(): return ImGuiKey_J;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericK.GetNameCrc32(): return ImGuiKey_K;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericL.GetNameCrc32(): return ImGuiKey_L;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericM.GetNameCrc32(): return ImGuiKey_M;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericN.GetNameCrc32(): return ImGuiKey_N;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericO.GetNameCrc32(): return ImGuiKey_O;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericP.GetNameCrc32(): return ImGuiKey_P;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericQ.GetNameCrc32(): return ImGuiKey_Q;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericR.GetNameCrc32(): return ImGuiKey_R;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericS.GetNameCrc32(): return ImGuiKey_S;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericT.GetNameCrc32(): return ImGuiKey_T;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericU.GetNameCrc32(): return ImGuiKey_U;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericV.GetNameCrc32(): return ImGuiKey_V;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericW.GetNameCrc32(): return ImGuiKey_W;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericX.GetNameCrc32(): return ImGuiKey_X;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericY.GetNameCrc32(): return ImGuiKey_Y;
        case AzFramework::InputDeviceKeyboard::Key::AlphanumericZ.GetNameCrc32(): return ImGuiKey_Z;
        case AzFramework::InputDeviceKeyboard::Key::EditBackspace.GetNameCrc32(): return ImGuiKey_Backspace;
        case AzFramework::InputDeviceKeyboard::Key::EditCapsLock.GetNameCrc32(): return ImGuiKey_CapsLock;
        case AzFramework::InputDeviceKeyboard::Key::EditEnter.GetNameCrc32(): return ImGuiKey_Enter;
        case AzFramework::InputDeviceKeyboard::Key::EditSpace.GetNameCrc32(): return ImGuiKey_Space;
        case AzFramework::InputDeviceKeyboard::Key::EditTab.GetNameCrc32(): return ImGuiKey_Tab;
        case AzFramework::InputDeviceKeyboard::Key::Escape.GetNameCrc32(): return ImGuiKey_Escape;
        case AzFramework::InputDeviceKeyboard::Key::Function01.GetNameCrc32(): return ImGuiKey_F1;
        case AzFramework::InputDeviceKeyboard::Key::Function02.GetNameCrc32(): return ImGuiKey_F2;
        case AzFramework::InputDeviceKeyboard::Key::Function03.GetNameCrc32(): return ImGuiKey_F3;
        case AzFramework::InputDeviceKeyboard::Key::Function04.GetNameCrc32(): return ImGuiKey_F4;
        case AzFramework::InputDeviceKeyboard::Key::Function05.GetNameCrc32(): return ImGuiKey_F5;
        case AzFramework::InputDeviceKeyboard::Key::Function06.GetNameCrc32(): return ImGuiKey_F6;
        case AzFramework::InputDeviceKeyboard::Key::Function07.GetNameCrc32(): return ImGuiKey_F7;
        case AzFramework::InputDeviceKeyboard::Key::Function08.GetNameCrc32(): return ImGuiKey_F8;
        case AzFramework::InputDeviceKeyboard::Key::Function09.GetNameCrc32(): return ImGuiKey_F9;
        case AzFramework::InputDeviceKeyboard::Key::Function10.GetNameCrc32(): return ImGuiKey_F10;
        case AzFramework::InputDeviceKeyboard::Key::Function11.GetNameCrc32(): return ImGuiKey_F11;
        case AzFramework::InputDeviceKeyboard::Key::Function12.GetNameCrc32(): return ImGuiKey_F12;
        case AzFramework::InputDeviceKeyboard::Key::Function13.GetNameCrc32(): return ImGuiKey_F13;
        case AzFramework::InputDeviceKeyboard::Key::Function14.GetNameCrc32(): return ImGuiKey_F14;
        case AzFramework::InputDeviceKeyboard::Key::Function15.GetNameCrc32(): return ImGuiKey_F15;
        case AzFramework::InputDeviceKeyboard::Key::Function16.GetNameCrc32(): return ImGuiKey_F16;
        case AzFramework::InputDeviceKeyboard::Key::Function17.GetNameCrc32(): return ImGuiKey_F17;
        case AzFramework::InputDeviceKeyboard::Key::Function18.GetNameCrc32(): return ImGuiKey_F18;
        case AzFramework::InputDeviceKeyboard::Key::Function19.GetNameCrc32(): return ImGuiKey_F19;
        case AzFramework::InputDeviceKeyboard::Key::Function20.GetNameCrc32(): return ImGuiKey_F20;
        case AzFramework::InputDeviceKeyboard::Key::ModifierAltL.GetNameCrc32(): return ImGuiKey_LeftAlt;
        case AzFramework::InputDeviceKeyboard::Key::ModifierAltR.GetNameCrc32(): return ImGuiKey_RightAlt;
        case AzFramework::InputDeviceKeyboard::Key::ModifierCtrlL.GetNameCrc32(): return ImGuiKey_LeftCtrl;
        case AzFramework::InputDeviceKeyboard::Key::ModifierCtrlR.GetNameCrc32(): return ImGuiKey_RightCtrl;
        case AzFramework::InputDeviceKeyboard::Key::ModifierShiftL.GetNameCrc32(): return ImGuiKey_LeftShift;
        case AzFramework::InputDeviceKeyboard::Key::ModifierShiftR.GetNameCrc32(): return ImGuiKey_RightShift;
        case AzFramework::InputDeviceKeyboard::Key::ModifierSuperL.GetNameCrc32(): return ImGuiKey_LeftSuper;
        case AzFramework::InputDeviceKeyboard::Key::ModifierSuperR.GetNameCrc32(): return ImGuiKey_RightSuper;
        case AzFramework::InputDeviceKeyboard::Key::NavigationArrowDown.GetNameCrc32(): return ImGuiKey_DownArrow;
        case AzFramework::InputDeviceKeyboard::Key::NavigationArrowLeft.GetNameCrc32(): return ImGuiKey_LeftArrow;
        case AzFramework::InputDeviceKeyboard::Key::NavigationArrowRight.GetNameCrc32(): return ImGuiKey_RightArrow;
        case AzFramework::InputDeviceKeyboard::Key::NavigationArrowUp.GetNameCrc32(): return ImGuiKey_UpArrow;
        case AzFramework::InputDeviceKeyboard::Key::NavigationDelete.GetNameCrc32(): return ImGuiKey_Delete;
        case AzFramework::InputDeviceKeyboard::Key::NavigationEnd.GetNameCrc32(): return ImGuiKey_End;
        case AzFramework::InputDeviceKeyboard::Key::NavigationHome.GetNameCrc32(): return ImGuiKey_Home;
        case AzFramework::InputDeviceKeyboard::Key::NavigationInsert.GetNameCrc32(): return ImGuiKey_Insert;
        case AzFramework::InputDeviceKeyboard::Key::NavigationPageDown.GetNameCrc32(): return ImGuiKey_PageDown;
        case AzFramework::InputDeviceKeyboard::Key::NavigationPageUp.GetNameCrc32(): return ImGuiKey_PageUp;
        case AzFramework::InputDeviceKeyboard::Key::NumLock.GetNameCrc32(): return ImGuiKey_NumLock;
        case AzFramework::InputDeviceKeyboard::Key::NumPad0.GetNameCrc32(): return ImGuiKey_Keypad0;
        case AzFramework::InputDeviceKeyboard::Key::NumPad1.GetNameCrc32(): return ImGuiKey_Keypad1;
        case AzFramework::InputDeviceKeyboard::Key::NumPad2.GetNameCrc32(): return ImGuiKey_Keypad2;
        case AzFramework::InputDeviceKeyboard::Key::NumPad3.GetNameCrc32(): return ImGuiKey_Keypad3;
        case AzFramework::InputDeviceKeyboard::Key::NumPad4.GetNameCrc32(): return ImGuiKey_Keypad4;
        case AzFramework::InputDeviceKeyboard::Key::NumPad5.GetNameCrc32(): return ImGuiKey_Keypad5;
        case AzFramework::InputDeviceKeyboard::Key::NumPad6.GetNameCrc32(): return ImGuiKey_Keypad6;
        case AzFramework::InputDeviceKeyboard::Key::NumPad7.GetNameCrc32(): return ImGuiKey_Keypad7;
        case AzFramework::InputDeviceKeyboard::Key::NumPad8.GetNameCrc32(): return ImGuiKey_Keypad8;
        case AzFramework::InputDeviceKeyboard::Key::NumPad9.GetNameCrc32(): return ImGuiKey_Keypad9;
        case AzFramework::InputDeviceKeyboard::Key::NumPadAdd.GetNameCrc32(): return ImGuiKey_KeypadAdd;
        case AzFramework::InputDeviceKeyboard::Key::NumPadDecimal.GetNameCrc32(): return ImGuiKey_KeypadDecimal;
        case AzFramework::InputDeviceKeyboard::Key::NumPadDivide.GetNameCrc32(): return ImGuiKey_KeypadDivide;
        case AzFramework::InputDeviceKeyboard::Key::NumPadEnter.GetNameCrc32(): return ImGuiKey_KeypadEnter;
        case AzFramework::InputDeviceKeyboard::Key::NumPadMultiply.GetNameCrc32(): return ImGuiKey_KeypadMultiply;
        case AzFramework::InputDeviceKeyboard::Key::NumPadSubtract.GetNameCrc32(): return ImGuiKey_KeypadSubtract;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationApostrophe.GetNameCrc32(): return ImGuiKey_Apostrophe;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationBackslash.GetNameCrc32(): return ImGuiKey_Backslash;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationBracketL.GetNameCrc32(): return ImGuiKey_LeftBracket;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationBracketR.GetNameCrc32(): return ImGuiKey_RightBracket;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationComma.GetNameCrc32(): return ImGuiKey_Comma;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationEquals.GetNameCrc32(): return ImGuiKey_Equal;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationHyphen.GetNameCrc32(): return ImGuiKey_Minus;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationPeriod.GetNameCrc32(): return ImGuiKey_Period;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationSemicolon.GetNameCrc32(): return ImGuiKey_Semicolon;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationSlash.GetNameCrc32(): return ImGuiKey_Slash;
        case AzFramework::InputDeviceKeyboard::Key::PunctuationTilde.GetNameCrc32(): return ImGuiKey_GraveAccent;
        case AzFramework::InputDeviceKeyboard::Key::SupplementaryISO.GetNameCrc32(): return ImGuiKey_Oem102;
        case AzFramework::InputDeviceKeyboard::Key::WindowsSystemPause.GetNameCrc32(): return ImGuiKey_Pause;
        case AzFramework::InputDeviceKeyboard::Key::WindowsSystemPrint.GetNameCrc32(): return ImGuiKey_PrintScreen;
        case AzFramework::InputDeviceKeyboard::Key::WindowsSystemScrollLock.GetNameCrc32(): return ImGuiKey_ScrollLock;
        default: return ImGuiKey_None;
        }
    }

    inline constexpr KeyMapping GamepadKeys[] = {
        { AzFramework::InputDeviceGamepad::Button::A, ImGuiKey_GamepadFaceDown },
        { AzFramework::InputDeviceGamepad::Button::B, ImGuiKey_GamepadFaceRight },
        { AzFramework::InputDeviceGamepad::Button::X, ImGuiKey_GamepadFaceLeft },
        { AzFramework::InputDeviceGamepad::Button::Y, ImGuiKey_GamepadFaceUp },
        { AzFramework::InputDeviceGamepad::Button::DU, ImGuiKey_GamepadDpadUp },
        { AzFramework::InputDeviceGamepad::Button::DD, ImGuiKey_GamepadDpadDown },
        { AzFramework::InputDeviceGamepad::Button::DL, ImGuiKey_GamepadDpadLeft },
        { AzFramework::InputDeviceGamepad::Button::DR, ImGuiKey_GamepadDpadRight },
        { AzFramework::InputDeviceGamepad::Button::L1, ImGuiKey_GamepadL1 },
        { AzFramework::InputDeviceGamepad::Button::R1, ImGuiKey_GamepadR1 },
        { AzFramework::InputDeviceGamepad::Trigger::L2, ImGuiKey_GamepadL2 },
        { AzFramework::InputDeviceGamepad::Trigger::R2, ImGuiKey_GamepadR2 },
        { AzFramework::InputDeviceGamepad::ThumbStickDirection::LU, ImGuiKey_GamepadLStickUp },
        { AzFramework::InputDeviceGamepad::ThumbStickDirection::LD, ImGuiKey_GamepadLStickDown },
        { AzFramework::InputDeviceGamepad::ThumbStickDirection::LL, ImGuiKey_GamepadLStickLeft },
        { AzFramework::InputDeviceGamepad::ThumbStickDirection::LR, ImGuiKey_GamepadLStickRight },
    };

    inline ImGuiKey FindGamepadKey(const AzFramework::InputChannelId& channel)
    {
        for (const auto& [mappedChannel, key] : GamepadKeys)
        {
            if (mappedChannel == channel)
            {
                return key;
            }
        }
        return ImGuiKey_None;
    }

    inline void QueuePointerPosition(
        ImGuiIO& io,
        const AzFramework::InputChannel& channel,
        ImVec2 displaySize)
    {
        if (const auto* position = channel.GetCustomData<AzFramework::InputChannel::PositionData2D>())
        {
            const AZ::Vector2 cursor = position->ConvertToScreenSpaceCoordinates(displaySize.x, displaySize.y);
            io.AddMousePosEvent(cursor.GetX(), cursor.GetY());
        }
    }

    inline void QueueKeyboardEvent(
        ImGuiIO& io,
        const AzFramework::InputChannel& channel,
        ImGuiKey key)
    {
        if (const auto* modifiers = channel.GetCustomData<AzFramework::ModifierKeyStates>())
        {
            io.AddKeyEvent(ImGuiMod_Ctrl, modifiers->IsActive(AzFramework::ModifierKeyMask::CtrlAny));
            io.AddKeyEvent(ImGuiMod_Shift, modifiers->IsActive(AzFramework::ModifierKeyMask::ShiftAny));
            io.AddKeyEvent(ImGuiMod_Alt, modifiers->IsActive(AzFramework::ModifierKeyMask::AltAny));
            io.AddKeyEvent(ImGuiMod_Super, modifiers->IsActive(AzFramework::ModifierKeyMask::SuperAny));
        }

        io.AddKeyEvent(key, channel.IsActive());
    }
}
