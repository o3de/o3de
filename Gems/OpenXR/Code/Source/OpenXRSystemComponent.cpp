/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "OpenXRSystemComponent.h"
#include "OpenXRBehaviorReflection.h"
#include <AzCore/Serialization/SerializeContext.h>
#include <OpenXR/InputDeviceXRController.h>

namespace OpenXR
{
    void SystemComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided)
    {
        provided.push_back(AZ_CRC_CE("OpenXRAssetService"));
    }

    void SystemComponent::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<SystemComponent, AZ::Component>()
                ->Version(0);
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
        {
            OpenXRBehaviorReflect(*behaviorContext);
        }

        AzFramework::InputDeviceXRController::Reflect(context);
        OpenXRInteractionProfilesAsset::Reflect(context);
        OpenXRActionSetsAsset::Reflect(context);
    }

    void SystemComponent::Activate()
    {
        m_actionSetsAssetHandler = AZStd::make_unique<OpenXRActionSetsAssetHandler>();
        m_actionSetsAssetHandler->Register();

        m_interactionProfilesAssetHandler = AZStd::make_unique<OpenXRInteractionProfilesAssetHandler>();
        m_interactionProfilesAssetHandler->Register();
    }

    void SystemComponent::Deactivate()
    {
        m_actionSetsAssetHandler->Unregister();
        m_interactionProfilesAssetHandler->Unregister();
    }
}
