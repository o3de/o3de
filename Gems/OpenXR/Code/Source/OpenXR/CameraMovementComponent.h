/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/Component.h>
#include <AzCore/Component/TickBus.h>
#include <AzFramework/Components/CameraBus.h>

#include <OpenXR/ActionsInterface.h>


namespace OpenXR
{
    //! CameraMovementComponent uses the OpenXR::ActionsInterface to read user input to control a camera.
    //! This is an example that hooks up a limited set of inputs, mostly thumbsticks, to
    //! drive the camera position to new places.
    class CameraMovementComponent
        : public AZ::Component
        , public AZ::TickBus::Handler
        , public Camera::CameraNotificationBus::Handler
    {
    public:
        AZ_COMPONENT(OpenXR::CameraMovementComponent, "{7FEC0A04-D994-445C-B8DE-190D03BC3820}");

        static void DeprecatedTypeNameVisitor(const AZ::DeprecatedTypeNameCallback& visitCallback)
        {
            visitCallback("OpenXR::XRCameraMovementComponent");
            visitCallback("OpenXRVk::XRCameraMovementComponent");
        }

        static void Reflect(AZ::ReflectContext* context);

        static void GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided);
        static void GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& incompatible);
        static void GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& required);
        static void GetDependentServices(AZ::ComponentDescriptor::DependencyArrayType& dependent);

    protected:
        // AZ::Component
        void Activate() override;
        void Deactivate() override;

        // AZ::TickBus::Handler
        void OnTick(float deltaTime, AZ::ScriptTimePoint timePoint) override;

        // Camera::CameraNotificationBus::Handler overrides
        void OnActiveViewChanged(const AZ::EntityId&) override;

    private:
        void ProcessActions();

        // Transient data...
        AZ::Vector3 m_movement = AZ::Vector3::CreateZero();
        float m_heightZ = 0.f;

        // Serialized data...
        float m_moveSpeed = 20.f;
        float m_movementSensitivity = 0.025f;

        // We will process XR Actions only if the entity that owns this component is the active camera. 
        bool m_isActive = false;

        //! A cache of OpenXR Action Handles that provide straight
        //! access into the user's input.
        IActions::ActionHandle m_moveFrontwaysHandle; // Float
        IActions::ActionHandle m_moveSidewaysHandle; // Float
        IActions::ActionHandle m_moveUpHandle; // Boolean
        IActions::ActionHandle m_moveDownHandle; // Boolean
    };

} // namespace OpenXR
