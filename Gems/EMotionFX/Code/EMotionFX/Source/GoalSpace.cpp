/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <EMotionFX/Source/ActorInstance.h>
#include <EMotionFX/Source/GoalSpace.h>
#include <EMotionFX/Source/Transform.h>

namespace EMotionFX
{
    namespace GoalSpaceUtils
    {
        void Reflect(AZ::ReflectContext* context)
        {
            AZ::SerializeContext* serializeContext = azrtti_cast<AZ::SerializeContext*>(context);
            if (!serializeContext)
            {
                return;
            }

            AZ::EditContext* editContext = serializeContext->GetEditContext();
            if (!editContext)
            {
                return;
            }

            editContext->Enum<GoalSpace>("Goal Space", "The space the goal inputs are given in.")
                ->Value("World", GoalSpace::World)
                ->Value("Actor", GoalSpace::Actor)
                ;
        }

        AZ::Vector3 PositionToWorld(GoalSpace goalSpace, const ActorInstance& actorInstance, const AZ::Vector3& position)
        {
            if (goalSpace != GoalSpace::Actor)
            {
                return position;
            }
            return actorInstance.GetWorldSpaceTransform().TransformPoint(position);
        }

        AZ::Vector3 OffsetToWorld(GoalSpace goalSpace, const ActorInstance& actorInstance, const AZ::Vector3& offset)
        {
            if (goalSpace != GoalSpace::Actor)
            {
                return offset;
            }
            return actorInstance.GetWorldSpaceTransform().TransformVector(offset);
        }

        AZ::Quaternion RotationToWorld(GoalSpace goalSpace, const ActorInstance& actorInstance, const AZ::Quaternion& rotation)
        {
            if (goalSpace != GoalSpace::Actor)
            {
                return rotation;
            }
            return (actorInstance.GetWorldSpaceTransform().m_rotation * rotation).GetNormalized();
        }
    } // namespace GoalSpaceUtils
} // namespace EMotionFX
