/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/Component.h>
#include <OpenXR/OpenXRActionSetsAsset.h>
#include <OpenXR/OpenXRInteractionProfilesAsset.h>

namespace OpenXR
{
    class SystemComponent final
        : public AZ::Component
    {
    public:
        AZ_COMPONENT(SystemComponent, "{00CE1031-3E7D-4183-A5DA-BB5081AEAD13}");

        static void GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided);
        static void Reflect(AZ::ReflectContext* context);

        void Activate() override;
        void Deactivate() override;

    private:
        AZStd::unique_ptr<OpenXRActionSetsAssetHandler> m_actionSetsAssetHandler;
        AZStd::unique_ptr<OpenXRInteractionProfilesAssetHandler> m_interactionProfilesAssetHandler;
    };
}
