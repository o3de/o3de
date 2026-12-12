/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>
#include <AzCore/Math/Quaternion.h>
#include <AzCore/Math/Vector3.h>
#include <AzCore/RTTI/TypeInfo.h>

namespace AZ
{
    class ReflectContext;
}

namespace EMotionFX
{
    class ActorInstance;

    //! Space of the goal inputs of the IK and Look At nodes.
    //! World: goals are world positions and rotations.
    //! Actor: goals are relative to the actor instance, so they move, turn and scale with it.
    //! A node converts an Actor goal while it outputs its pose, using the actor instance transform that pose is
    //! placed with, which already includes this update's root motion. The goal value itself, and every node or script
    //! that computes it, stays in the space the node expects.
    enum class GoalSpace : AZ::u8
    {
        World = 0,
        Actor = 1
    };

    namespace GoalSpaceUtils
    {
        void Reflect(AZ::ReflectContext* context);

        //! Converts a goal position to world space.
        AZ::Vector3 PositionToWorld(GoalSpace goalSpace, const ActorInstance& actorInstance, const AZ::Vector3& position);

        //! Converts a goal offset (a position relative to another point, such as an Align To joint) to world space:
        //! an Actor offset turns and scales with the actor but is not moved with it.
        AZ::Vector3 OffsetToWorld(GoalSpace goalSpace, const ActorInstance& actorInstance, const AZ::Vector3& offset);

        //! Converts a goal rotation to world space.
        AZ::Quaternion RotationToWorld(GoalSpace goalSpace, const ActorInstance& actorInstance, const AZ::Quaternion& rotation);
    } // namespace GoalSpaceUtils
} // namespace EMotionFX

namespace AZ
{
    AZ_TYPE_INFO_SPECIALIZE(EMotionFX::GoalSpace, "{8F9700C3-6A87-4B0A-90EF-8B2FDE87F3AA}");
} // namespace AZ
