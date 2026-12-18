/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once


#include <AzCore/Memory/SystemAllocator.h>
#include <AzCore/RTTI/ReflectContext.h>
#include <AzCore/std/containers/vector.h>
#include <AzCore/std/string/string.h>
#include <OpenXR/ActionsInterface.h>

namespace OpenXR
{
    //! Configuration that is used by ControllerAnimationsComponent to animate an VR controller.
    struct ControllersConfig final
    {
        enum class ControlItemType : AZ::u32 {
            Boolean,
            Float,
            Vector2
        };

        AZ_RTTI(ControllersConfig, "{A32512BD-124A-723B-AA24-214BCD02CCAA}");

        static void DeprecatedTypeNameVisitor(const AZ::DeprecatedTypeNameCallback& visitCallback)
        {
            visitCallback("XRControllersConfig");
        }
        AZ_CLASS_ALLOCATOR(ControllersConfig, AZ::SystemAllocator);

        static void Reflect(AZ::ReflectContext* context);

        // Editor configuration properties
        ControlItemType m_controlItemType;
        AZStd::string m_animGraphParameter;
        AZStd::string m_actionName;

        // Runtime variables
        IActions::ActionHandle m_actionHandle;
        bool m_prevBoolean = false;
        float m_prevFloat = 0;
    };

} // namespace OpenXR
