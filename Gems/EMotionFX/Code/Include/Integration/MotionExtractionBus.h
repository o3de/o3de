/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/ComponentBus.h>
#include <AzCore/Math/Transform.h>

namespace EMotionFX
{
    class ActorInstance;

    namespace Integration
    {
        class MotionExtractionRequests
            : public AZ::ComponentBus
        {
        public:
            virtual void ExtractMotion(const AZ::Vector3& deltaPosition, float deltaTime) = 0;
        };
        using MotionExtractionRequestBus = AZ::EBus<MotionExtractionRequests>;

        // Optional main-thread modifier, called after animation evaluation and before movement
        // is submitted to physics or the entity transform. ModifyRootMotion calculates a
        // replacement desired pose without applying movement. QueueRootMotionTranslation may
        // optionally defer physics translation to a separate movement owner.
        // No handler preserves existing behavior.
        //
        // The two calls are independent decisions, made in this order every tick:
        // 1. ModifyRootMotion decides which pose this tick ends at: the animated pose or a
        //    replacement (for example a warped one).
        // 2. QueueRootMotionTranslation decides who moves a physics character to that pose:
        //    EMotionFX (velocity for this tick) or the handler. It is asked whatever
        //    ModifyRootMotion returned, so a movement owner keeps ownership while no warp is
        //    active; it then receives the unmodified animation displacement.
        //
        // Both calls run synchronously inside EMotionFX's tick, and EMotionFX keeps using the
        // actor instance and the entity after they return. Handlers must therefore not
        // deactivate or destroy the entity or any of its components, replace or destroy the
        // actor instance, or set the entity's transform. Queue such changes for later (for
        // example on the TickBus).
        //
        // simulationDeltaTime is the EMotionFX tick time and may be zero (first tick, paused
        // or hit-stopped time). Handlers must accept zero and must not divide by it.
        class RootMotionModifierRequests : public AZ::ComponentBus
        {
        public:
            static constexpr AZ::EBusHandlerPolicy HandlerPolicy = AZ::EBusHandlerPolicy::Single;

            // Return true to accept desiredWorldTransform, false to retain the original pose.
            // desiredWorldTransform enters as the animated pose. Translation is a desired
            // endpoint for this simulation tick, not a teleport request. Scale must remain
            // unchanged; currentWorldTransform is the actual entity pose.
            // An accepted pose that is not finite, has a non-unit rotation or changes the scale
            // is discarded with a warning, and the animated pose is kept.
            virtual bool ModifyRootMotion(const ActorInstance& actorInstance, float simulationDeltaTime,
                const AZ::Transform& currentWorldTransform, AZ::Transform& desiredWorldTransform) = 0;

            // Optional ownership of physics translation. Called after ModifyRootMotion, whatever
            // it returned, and only for physics characters. Returning true defers this
            // displacement to the handler's physics integration; EMotionFX then submits no tick
            // velocity and moves the actor instance back to the entity position, so the next
            // tick's deltaPosition holds only that tick's motion.
            // deltaPosition is WORLD metres for the scaled animation tick, from the entity
            // position to the (possibly modified) pose. The owner must consume it once, through
            // collision movement, and support interruption before physics starts.
            // Default false preserves existing character-controller behavior.
            virtual bool QueueRootMotionTranslation(const AZ::Vector3& /*deltaPosition*/, float /*simulationDeltaTime*/)
            {
                return false;
            }
        };
        using RootMotionModifierRequestBus = AZ::EBus<RootMotionModifierRequests>;
    }
}
