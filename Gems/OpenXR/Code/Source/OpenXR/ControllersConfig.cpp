/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/Json/RegistrationContext.h>

#include "ControllersConfig.h"

namespace OpenXR
{
        void ControllersConfig::Reflect(AZ::ReflectContext* context)
        {
            if (AZ::SerializeContext* serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serializeContext->Class<ControllersConfig>()
                    ->Field("controlItemType", &ControllersConfig::m_controlItemType)
                    ->Field("parameterControlLabel", &ControllersConfig::m_animGraphParameter)
                    ->Field("controlActionLabel", &ControllersConfig::m_actionName)
                ;

                if (AZ::EditContext* editContext = serializeContext->GetEditContext())
                {
                    editContext->Class<ControllersConfig>("XRControllersConfig", "")
                        ->DataElement(AZ::Edit::UIHandlers::ComboBox, &ControllersConfig::m_controlItemType, "Type of the item", "Is it button or grip slider or thumbstick")
                            ->EnumAttribute(ControllersConfig::ControlItemType::Boolean, "Button (boolean)")
                            ->EnumAttribute(ControllersConfig::ControlItemType::Float, "Trigger (float)")
                            ->EnumAttribute(ControllersConfig::ControlItemType::Vector2, "Thumbstick (360 degrees)")
                        ->DataElement(AZ::Edit::UIHandlers::Default, &ControllersConfig::m_animGraphParameter, "AnimGraph parameter", "Name of parameter that controls an animation of the control item in AnimGraph")
                        ->DataElement(AZ::Edit::UIHandlers::Default, &ControllersConfig::m_actionName, "Action name", "OpenXRActionsInterface ActionHandle label")
                    ;
                }
            }
        }

} // namespace OpenXR
