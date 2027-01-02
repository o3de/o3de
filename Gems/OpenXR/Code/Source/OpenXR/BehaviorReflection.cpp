/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <OpenXR/ReferenceSpacesInterface.h>
#include <OpenXR/ActionsInterface.h>

#include "BehaviorReflection.h"

namespace OpenXR
{
    void PoseWithVelocities::Reflect(AZ::ReflectContext* context)
    {
        if (AZ::SerializeContext* serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<PoseWithVelocities>()
                ->Version(1)
                ->Field("Pose", &PoseWithVelocities::m_pose)
                ->Field("LinearVelocity", &PoseWithVelocities::m_linearVelocity)
                ->Field("AngularVelocitu", &PoseWithVelocities::m_angularVelocity)
                ;
        }

        if (AZ::BehaviorContext* behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
        {
            behaviorContext->Class<PoseWithVelocities>()
                ->Attribute(AZ::Script::Attributes::Scope, AZ::Script::Attributes::ScopeFlags::Common)
                ->Attribute(AZ::Script::Attributes::Module, "openxr")
                ->Property("pose", BehaviorValueGetter(&PoseWithVelocities::m_pose), nullptr)
                ->Property("linearVelocity", BehaviorValueGetter(&PoseWithVelocities::m_linearVelocity), nullptr)
                ->Property("angularVelocity", BehaviorValueGetter(&PoseWithVelocities::m_angularVelocity), nullptr)
                ;
        }
    }


    //! This class implements the functions that are exported into the Behavior Context
    //! as a means to provide scripting access to ReferenceSpacesInterface.
    class ReferenceSpaces
    {
    public:
        AZ_TYPE_INFO(ReferenceSpaces, "{A060D5C5-1514-421B-9AAA-1E276BA2E33E}");
        AZ_CLASS_ALLOCATOR(ReferenceSpaces, AZ::SystemAllocator);

        static constexpr char LogName[] = "OpenXRReferenceSpaces";

        ReferenceSpaces() = default;
        ~ReferenceSpaces() = default;

        static AZStd::vector<AZStd::string> GetReferenceSpaceNames()
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                return {};
            }
            return iface->GetReferenceSpaceNames();
        }


        static AZ::Outcome<bool, AZStd::string> AddReferenceSpace(IReferenceSpaces::ReferenceSpaceId referenceSpaceType,
            const AZStd::string& spaceName, const AZ::Transform& poseInReferenceSpace)
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__)
                );
            }
            return iface->AddReferenceSpace(referenceSpaceType, spaceName, poseInReferenceSpace);
        }


        static AZ::Outcome<bool, AZStd::string> RemoveReferenceSpace(const AZStd::string& spaceName)
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__)
                );
            }
            return iface->RemoveReferenceSpace(spaceName);
        }


        static AZ::Outcome<AZ::Transform, AZStd::string> GetReferenceSpacePose(const AZStd::string& spaceName, const AZStd::string& baseSpaceName)
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__)
                );
            }
            return iface->GetReferenceSpacePose(spaceName, baseSpaceName);
        }


        static AZ::Outcome<bool, AZStd::string> SetBaseSpaceForViewSpacePose(const AZStd::string& spaceName)
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__)
                );
            }
            return iface->SetBaseSpaceForViewSpacePose(spaceName);
        }


        static const AZStd::string& GetBaseSpaceForViewSpacePose()
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                static const AZStd::string emptyStr;
                return emptyStr;
            }
            return iface->GetBaseSpaceForViewSpacePose();
        }


        static const AZ::Transform& GetViewSpacePose()
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                return AZ::Transform::Identity();
            }
            return iface->GetViewSpacePose();
        }


        static uint32_t GetViewCount()
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                return 0;
            }
            return iface->GetViewCount();
        }


        static const AZ::Transform& GetViewPose(uint32_t eyeIndex)
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                return AZ::Transform::Identity();
            }
            return iface->GetViewPose(eyeIndex);
        }


        static const AZStd::vector<AZ::Transform>& GetViewPoses()
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                static AZStd::vector<AZ::Transform> EmptyList;
                return EmptyList;
            }
            return iface->GetViewPoses();
        }


        static void ForceViewPosesCacheUpdate()
        {
            const auto iface = ReferenceSpacesInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRReferenceSpacesInterface is not available.", __FUNCTION__);
                return;
            }
            iface->ForceViewPosesCacheUpdate();
        }

    }; // class ReferenceSpaces


    //! This class implements the functions that are exported into the Behavior Context
    //! as a means to provide scripting access to ActionsInterface.
    class Actions
    {
    public:
        AZ_TYPE_INFO(Actions, "{290DF9D5-4042-4843-BF23-D49F9FAD6D90}");
        AZ_CLASS_ALLOCATOR(Actions, AZ::SystemAllocator);

        static constexpr char LogName[] = "OpenXRActions";

        Actions() = default;
        ~Actions() = default;


        static AZStd::vector<AZStd::string> GetAllActionSets()
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRActionsInterface is not available.", __FUNCTION__);
                return {};
            }
            return iface->GetAllActionSets();
        }


        static AZ::Outcome<bool, AZStd::string> GetActionSetState(const AZStd::string& actionSetName)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRActionsInterface is not available.", __FUNCTION__);
                return {};
            }
            return iface->GetActionSetState(actionSetName);
        }


        static AZ::Outcome<bool, AZStd::string> SetActionSetState(const AZStd::string& actionSetName, bool activate)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRActionsInterface is not available.", __FUNCTION__);
                return {};
            }
            return iface->SetActionSetState(actionSetName, activate);
        }


        //! REMARK: The original idea was to return an:
        //! AZ::Outcome<IActions::ActionHandle, AZStd::string>
        //! But when compiling for Android the Behavior Context ->Method() would statically
        //! fail claiming that it was not constructible.
        static IActions::ActionHandle GetActionHandle(const AZStd::string& actionSetName, const AZStd::string& actionName)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRActionsInterface is not available.", __FUNCTION__);
                return {};
            }
            return iface->GetActionHandle(actionSetName, actionName);
        }


        static AZ::Outcome<bool, AZStd::string> GetActionStateBoolean(IActions::ActionHandle actionHandle)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->GetActionStateBoolean(actionHandle);
        }


        static AZ::Outcome<float, AZStd::string> GetActionStateFloat(IActions::ActionHandle actionHandle)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->GetActionStateFloat(actionHandle);
        }


        static AZ::Outcome<AZ::Vector2, AZStd::string> GetActionStateVector2(IActions::ActionHandle actionHandle)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->GetActionStateVector2(actionHandle);
        }


        static AZ::Outcome<bool, AZStd::string> SetBaseReferenceSpaceForPoseActions(const AZStd::string& visualizedSpaceName)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->SetBaseReferenceSpaceForPoseActions(visualizedSpaceName);
        }


        static const AZStd::string& GetBaseReferenceSpaceForPoseActions()
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                AZ_Error(LogName, false, "%s: OpenXRActionsInterface is not available.", __FUNCTION__);
                static const AZStd::string emptyStr;
                return emptyStr;
            }
            return iface->GetBaseReferenceSpaceForPoseActions();
        }


        static AZ::Outcome<AZ::Transform, AZStd::string> GetActionStatePose(IActions::ActionHandle actionHandle)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->GetActionStatePose(actionHandle);
        }


        static AZ::Outcome<PoseWithVelocities, AZStd::string> GetActionStatePoseWithVelocities(IActions::ActionHandle actionHandle)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->GetActionStatePoseWithVelocities(actionHandle);
        }


        static AZ::Outcome<bool, AZStd::string> ApplyHapticVibrationAction(IActions::ActionHandle actionHandle, uint64_t durationNanos, float frequencyHz, float amplitude)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->ApplyHapticVibrationAction(actionHandle, durationNanos, frequencyHz, amplitude);
        }


        static AZ::Outcome<bool, AZStd::string> StopHapticVibrationAction(IActions::ActionHandle actionHandle)
        {
            const auto iface = ActionsInterface::Get();
            if (!iface)
            {
                return AZ::Failure(
                    AZStd::string::format("%s: OpenXRActionsInterface is not available.", __FUNCTION__)
                );
            }
            return iface->StopHapticVibrationAction(actionHandle);
        }

    }; // class Actions


    void ReflectBehavior(AZ::BehaviorContext& context)
    {
        IActions::ActionHandle::Reflect(&context);
        PoseWithVelocities::Reflect(&context);

        context.Class<ReferenceSpaces>("OpenXRReferenceSpaces")
            ->Attribute(AZ::Script::Attributes::Scope, AZ::Script::Attributes::ScopeFlags::Common)
            ->Attribute(AZ::Script::Attributes::Module, "openxr")
            ->Constant("ReferenceSpaceIdView", BehaviorConstant(IReferenceSpaces::ReferenceSpaceIdView))
            ->Constant("ReferenceSpaceIdLocal", BehaviorConstant(IReferenceSpaces::ReferenceSpaceIdLocal))
            ->Constant("ReferenceSpaceIdStage", BehaviorConstant(IReferenceSpaces::ReferenceSpaceIdStage))
            ->Constant("ReferenceSpaceNameView", BehaviorConstant(AZStd::string(IReferenceSpaces::ReferenceSpaceNameView)))
            ->Constant("ReferenceSpaceNameLocal", BehaviorConstant(AZStd::string(IReferenceSpaces::ReferenceSpaceNameLocal)))
            ->Constant("ReferenceSpaceNameStage", BehaviorConstant(AZStd::string(IReferenceSpaces::ReferenceSpaceNameStage)))
            ->Constant("LeftEyeViewId", BehaviorConstant(IReferenceSpaces::LeftEyeView))
            ->Constant("RightEyeViewId", BehaviorConstant(IReferenceSpaces::RightEyeView))
            ->Method("GetReferenceSpaceNames", &ReferenceSpaces::GetReferenceSpaceNames)
            ->Method("AddReferenceSpace", &ReferenceSpaces::AddReferenceSpace)
            ->Method("RemoveReferenceSpace", &ReferenceSpaces::RemoveReferenceSpace)
            ->Method("GetReferenceSpacePose", &ReferenceSpaces::GetReferenceSpacePose)
            ->Method("SetBaseSpaceForViewSpacePose", &ReferenceSpaces::SetBaseSpaceForViewSpacePose)
            ->Method("GetBaseSpaceForViewSpacePose", &ReferenceSpaces::GetBaseSpaceForViewSpacePose)
            ->Method("GetViewSpacePose", &ReferenceSpaces::GetViewSpacePose)
            ->Method("GetViewCount", &ReferenceSpaces::GetViewCount)
            ->Method("GetViewPose", &ReferenceSpaces::GetViewPose)
            ->Method("GetViewPoses", &ReferenceSpaces::GetViewPoses)
            ->Method("ForceViewPosesCacheUpdate", &ReferenceSpaces::ForceViewPosesCacheUpdate)
             ;

        context.Class<Actions>("OpenXRActions")
            ->Attribute(AZ::Script::Attributes::Scope, AZ::Script::Attributes::ScopeFlags::Common)
            ->Attribute(AZ::Script::Attributes::Module, "openxr")
            ->Method("GetAllActionSets", &Actions::GetAllActionSets)
            ->Method("GetActionSetState", &Actions::GetActionSetState)
            ->Method("SetActionSetState", &Actions::SetActionSetState)
            ->Method("GetActionHandle", &Actions::GetActionHandle)
            ->Method("GetActionStateBoolean", &Actions::GetActionStateBoolean)
            ->Method("GetActionStateFloat", &Actions::GetActionStateFloat)
            ->Method("GetActionStateVector2", &Actions::GetActionStateVector2)
            ->Method("SetBaseReferenceSpaceForPoseActions", &Actions::SetBaseReferenceSpaceForPoseActions)
            ->Method("GetBaseReferenceSpaceForPoseActions", &Actions::GetBaseReferenceSpaceForPoseActions)
            ->Method("GetActionStatePose", &Actions::GetActionStatePose)
            ->Method("GetActionStatePoseWithVelocities", &Actions::GetActionStatePoseWithVelocities)
            ->Method("ApplyHapticVibrationAction", &Actions::ApplyHapticVibrationAction)
            ->Method("StopHapticVibrationAction", &Actions::StopHapticVibrationAction)
            ;
    }

}
