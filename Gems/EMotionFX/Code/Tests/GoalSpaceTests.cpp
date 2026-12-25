/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <EMotionFX/Source/ActorInstance.h>
#include <EMotionFX/Source/AnimGraph.h>
#include <EMotionFX/Source/AnimGraphInstance.h>
#include <EMotionFX/Source/AnimGraphMotionNode.h>
#include <EMotionFX/Source/AnimGraphStateMachine.h>
#include <EMotionFX/Source/BlendTree.h>
#include <EMotionFX/Source/BlendTreeFinalNode.h>
#include <EMotionFX/Source/BlendTreeLookAtNode.h>
#include <EMotionFX/Source/BlendTreeParameterNode.h>
#include <EMotionFX/Source/BlendTreeTwoLinkIKNode.h>
#include <EMotionFX/Source/BlendTreeVector3Math2Node.h>
#include <EMotionFX/Source/EMotionFXManager.h>
#include <EMotionFX/Source/GoalSpace.h>
#include <EMotionFX/Source/Motion.h>
#include <EMotionFX/Source/MotionData/NonUniformMotionData.h>
#include <EMotionFX/Source/MotionSet.h>
#include <EMotionFX/Source/Node.h>
#include <EMotionFX/Source/Parameter/RotationParameter.h>
#include <EMotionFX/Source/Parameter/Vector3Parameter.h>
#include <EMotionFX/Source/Pose.h>
#include <EMotionFX/Source/Skeleton.h>
#include <EMotionFX/Source/TransformData.h>
#include <MCore/Source/AttributeQuaternion.h>
#include <MCore/Source/AttributeVector3.h>
#include <MCore/Source/AzCoreConversions.h>
#include <Tests/JackGraphFixture.h>

namespace EMotionFX
{
    // A character that walks a quarter circle and turns 180 degrees through motion extraction,
    // with a Two-Link IK node on the left hand and a Look At node on the head. Their goals come
    // from parameters, either straight from the Parameter node or through a Vector3 Math node.
    // Root motion moves the character after the Parameter and Math nodes have updated, so a goal
    // that is converted to world space before the solver runs is one frame late.
    class GoalSpaceRootMotionFixture
        : public JackGraphFixture
        , public ::testing::WithParamInterface<bool>
    {
    public:
        static constexpr float s_duration = 2.0f;
        static constexpr float s_timeStep = 1.0f / 30.0f;

        void ConstructGraph() override
        {
            JackGraphFixture::ConstructGraph();
            m_actorInstance->SetMotionExtractionEnabled(true);
            m_actor->AutoSetMotionExtractionNode();
            ASSERT_NE(m_actor->GetMotionExtractionNode(), nullptr);

            Skeleton* skeleton = m_actor->GetSkeleton();
            ASSERT_NE(skeleton->FindNodeAndIndexByName("l_hand", m_handIndex), nullptr);
            ASSERT_NE(skeleton->FindNodeAndIndexByName("head", m_headIndex), nullptr);

            MotionSet::MotionEntry* motionEntry = aznew MotionSet::MotionEntry();
            motionEntry->SetMotion(CreateWalkAndTurnMotion());
            m_motionSet->AddMotionEntry(motionEntry);
            m_motionSet->SetMotionEntryId(motionEntry, "walk_and_turn");

            AddParameter<Vector3Parameter>("HandGoal", AZ::Vector3::CreateZero());
            AddParameter<RotationParameter>("HandRotation", AZ::Quaternion::CreateIdentity());
            AddParameter<Vector3Parameter>("LookTarget", AZ::Vector3::CreateZero());

            /*
              +----------+    +-------------+    +----------+    +---------+
              |motionNode|--->|twoLinkIKNode|--->|lookAtNode|--->|finalNode|
              +----------+    +-------------+    +----------+    +---------+
              The goal inputs are connected in ConnectGoals(), once the Parameter node has its ports.
            */
            m_motionNode = aznew AnimGraphMotionNode();
            m_motionNode->AddMotionId("walk_and_turn");
            m_motionNode->SetLoop(true);
            m_motionNode->SetMotionExtraction(true);

            m_ikNode = aznew BlendTreeTwoLinkIKNode();
            m_ikNode->SetEndNodeName("l_hand");
            m_ikNode->SetRotationEnabled(true);

            m_lookAtNode = aznew BlendTreeLookAtNode();
            m_lookAtNode->SetTargetNodeName("head");
            m_lookAtNode->SetSmoothingEnabled(false);

            m_paramNode = aznew BlendTreeParameterNode();
            m_handGoalMathNode = aznew BlendTreeVector3Math2Node();
            m_handGoalMathNode->SetMathFunction(BlendTreeVector3Math2Node::MATHFUNCTION_ADD);
            m_handGoalMathNode->SetDefaultValue(s_mathOffset);
            m_lookTargetMathNode = aznew BlendTreeVector3Math2Node();
            m_lookTargetMathNode->SetMathFunction(BlendTreeVector3Math2Node::MATHFUNCTION_ADD);
            m_lookTargetMathNode->SetDefaultValue(s_mathOffset);
            BlendTreeFinalNode* finalNode = aznew BlendTreeFinalNode();

            BlendTree* blendTree = aznew BlendTree();
            blendTree->AddChildNode(m_motionNode);
            blendTree->AddChildNode(m_paramNode);
            blendTree->AddChildNode(m_handGoalMathNode);
            blendTree->AddChildNode(m_lookTargetMathNode);
            blendTree->AddChildNode(m_ikNode);
            blendTree->AddChildNode(m_lookAtNode);
            blendTree->AddChildNode(finalNode);
            m_animGraph->GetRootStateMachine()->AddChildNode(blendTree);
            m_animGraph->GetRootStateMachine()->SetEntryState(blendTree);

            m_ikNode->AddConnection(m_motionNode, AnimGraphMotionNode::OUTPUTPORT_POSE, BlendTreeTwoLinkIKNode::INPUTPORT_POSE);
            m_lookAtNode->AddConnection(m_ikNode, BlendTreeTwoLinkIKNode::OUTPUTPORT_POSE, BlendTreeLookAtNode::INPUTPORT_POSE);
            finalNode->AddConnection(m_lookAtNode, BlendTreeLookAtNode::OUTPUTPORT_POSE, BlendTreeFinalNode::INPUTPORT_POSE);
        }

        Motion* CreateWalkAndTurnMotion() const
        {
            const Pose* bindPose = m_actorInstance->GetTransformData()->GetBindPose();
            const Node* extractionNode = m_actor->GetMotionExtractionNode();
            const Transform& rootBind = bindPose->GetLocalSpaceTransform(extractionNode->GetNodeIndex());

            Motion* motion = aznew Motion("walk_and_turn");
            NonUniformMotionData* motionData = aznew NonUniformMotionData();
            motion->SetMotionData(motionData);
            const size_t joint = motionData->AddJoint(extractionNode->GetNameString(), rootBind, rootBind);
            constexpr size_t sampleCount = 41;
            motionData->AllocateJointPositionSamples(joint, sampleCount);
            motionData->AllocateJointRotationSamples(joint, sampleCount);
            for (size_t i = 0; i < sampleCount; ++i)
            {
                const float time = s_duration * static_cast<float>(i) / static_cast<float>(sampleCount - 1);
                const float angle = AZ::Constants::HalfPi * time / s_duration;
                const AZ::Vector3 offset(2.0f * sinf(angle), 2.0f * (1.0f - cosf(angle)), 0.0f);
                const float yaw = AZ::Constants::Pi * time / s_duration;
                motionData->SetJointPositionSample(joint, i, { time, rootBind.m_position + offset });
                motionData->SetJointRotationSample(joint, i, { time, AZ::Quaternion::CreateRotationZ(yaw) * rootBind.m_rotation });
            }
            motion->UpdateDuration();
            return motion;
        }

        // Connects the goal parameters to the solvers: directly, or through a Vector3 Math node that adds
        // s_mathOffset, in which case the parameter holds the goal minus that offset.
        void ConnectGoals()
        {
            const bool throughMathNode = GetParam();
            const AZ::u16 handGoalPort = GetParameterPort("HandGoal");
            const AZ::u16 lookTargetPort = GetParameterPort("LookTarget");
            if (throughMathNode)
            {
                m_handGoalMathNode->AddConnection(m_paramNode, handGoalPort, BlendTreeVector3Math2Node::INPUTPORT_X);
                m_lookTargetMathNode->AddConnection(m_paramNode, lookTargetPort, BlendTreeVector3Math2Node::INPUTPORT_X);
                m_ikNode->AddConnection(m_handGoalMathNode, BlendTreeVector3Math2Node::OUTPUTPORT_RESULT_VECTOR3, BlendTreeTwoLinkIKNode::INPUTPORT_GOALPOS);
                m_lookAtNode->AddConnection(m_lookTargetMathNode, BlendTreeVector3Math2Node::OUTPUTPORT_RESULT_VECTOR3, BlendTreeLookAtNode::INPUTPORT_GOALPOS);
            }
            else
            {
                m_ikNode->AddConnection(m_paramNode, handGoalPort, BlendTreeTwoLinkIKNode::INPUTPORT_GOALPOS);
                m_lookAtNode->AddConnection(m_paramNode, lookTargetPort, BlendTreeLookAtNode::INPUTPORT_GOALPOS);
            }
            m_ikNode->AddConnection(m_paramNode, GetParameterPort("HandRotation"), BlendTreeTwoLinkIKNode::INPUTPORT_GOALROT);
        }

        void SetGoals(const AZ::Vector3& handGoal, const AZ::Quaternion& handRotation, const AZ::Vector3& lookTarget)
        {
            const AZ::Vector3 parameterOffset = GetParam() ? s_mathOffset : AZ::Vector3::CreateZero();
            GetParameter<MCore::AttributeVector3>("HandGoal")->SetValue(handGoal - parameterOffset);
            GetParameter<MCore::AttributeQuaternion>("HandRotation")->SetValue(handRotation);
            GetParameter<MCore::AttributeVector3>("LookTarget")->SetValue(lookTarget - parameterOffset);
        }

        // The rotation the Look At node gives the head when it looks at the given world position.
        AZ::Quaternion HeadRotationLookingAt(const AZ::Vector3& worldTarget)
        {
            const AZ::Vector3 headPosition = GetCurrentPose()->GetWorldSpaceTransform(m_headIndex).m_position;
            AZ::Matrix4x4 lookAt;
            MCore::LookAt(lookAt, headPosition, worldTarget, AZ::Vector3::CreateAxisZ());
            return AZ::Quaternion::CreateFromMatrix4x4(lookAt.GetTranspose());
        }

        Pose* GetCurrentPose() const
        {
            return m_actorInstance->GetTransformData()->GetCurrentPose();
        }

        static bool RotationsMatch(const AZ::Quaternion& a, const AZ::Quaternion& b)
        {
            return fabsf(a.GetNormalized().Dot(b.GetNormalized())) > 0.99999f;
        }

    protected:
        static inline const AZ::Vector3 s_mathOffset = AZ::Vector3(0.1f, -0.2f, 0.3f);

        AnimGraphMotionNode* m_motionNode = nullptr;
        BlendTreeParameterNode* m_paramNode = nullptr;
        BlendTreeVector3Math2Node* m_handGoalMathNode = nullptr;
        BlendTreeVector3Math2Node* m_lookTargetMathNode = nullptr;
        BlendTreeTwoLinkIKNode* m_ikNode = nullptr;
        BlendTreeLookAtNode* m_lookAtNode = nullptr;
        size_t m_handIndex = InvalidIndex;
        size_t m_headIndex = InvalidIndex;

    private:
        template<class ParameterType, class ValueType>
        void AddParameter(const AZStd::string& name, const ValueType& defaultValue)
        {
            ParameterType* parameter = aznew ParameterType();
            parameter->SetName(name);
            parameter->SetDefaultValue(defaultValue);
            m_animGraph->AddParameter(parameter);
        }

        AZ::u16 GetParameterPort(const char* name) const
        {
            return static_cast<AZ::u16>(m_paramNode->FindOutputPortByName(name)->m_portId);
        }

        template<class AttributeType>
        AttributeType* GetParameter(const char* name) const
        {
            const AZ::Outcome<size_t> index = m_animGraphInstance->FindParameterIndex(name);
            EXPECT_TRUE(index.IsSuccess());
            return static_cast<AttributeType*>(m_animGraphInstance->GetParameterValue(index.GetValue()));
        }
    };

    // With Goal Space set to Actor, the goals follow the character through root motion with no
    // frame of lag: the hand ends exactly on its goal relative to the character, every frame.
    TEST_P(GoalSpaceRootMotionFixture, ActorGoalsFollowRootMotionWithoutLag)
    {
        m_ikNode->SetGoalSpace(GoalSpace::Actor);
        m_lookAtNode->SetGoalSpace(GoalSpace::Actor);
        ConnectGoals();

        const AZ::Vector3 handGoal(-0.08f, 0.03f, 1.5f);
        const AZ::Quaternion handRotation = AZ::Quaternion::CreateRotationX(AZ::DegToRad(30.0f));
        const AZ::Vector3 lookTarget(1.0f, -3.0f, 1.2f);
        SetGoals(handGoal, handRotation, lookTarget);

        GetEMotionFX().Update(0.01f); // Consume the runtime's one-time first-frame correction.
        const Transform startTransform = m_actorInstance->GetWorldSpaceTransform();

        for (int frame = 0; frame < 45; ++frame)
        {
            GetEMotionFX().Update(s_timeStep);

            const Transform& actorTransform = m_actorInstance->GetWorldSpaceTransform();
            const Transform& hand = GetCurrentPose()->GetModelSpaceTransform(m_handIndex);
            EXPECT_TRUE(hand.m_position.IsClose(handGoal, 0.001f))
                << "Frame " << frame << ": the hand is at (" << hand.m_position.GetX() << ", " << hand.m_position.GetY() << ", "
                << hand.m_position.GetZ() << ") relative to the character, not on its goal.";
            EXPECT_TRUE(RotationsMatch(hand.m_rotation, handRotation))
                << "Frame " << frame << ": the hand rotation does not match its goal relative to the character.";

            const AZ::Quaternion headRotation = GetCurrentPose()->GetWorldSpaceTransform(m_headIndex).m_rotation;
            EXPECT_TRUE(RotationsMatch(headRotation, HeadRotationLookingAt(actorTransform.TransformPoint(lookTarget))))
                << "Frame " << frame << ": the head does not look at its target relative to the character.";
        }

        // The character really moved and turned, so a goal one frame late would have missed.
        const Transform& endTransform = m_actorInstance->GetWorldSpaceTransform();
        EXPECT_GT(endTransform.m_position.GetDistance(startTransform.m_position), 1.0f);
        EXPECT_LT(fabsf(endTransform.m_rotation.Dot(startTransform.m_rotation)), 0.9f);
    }

    // World Goal Space, the default, keeps the goal fixed in the world while the character moves.
    TEST_P(GoalSpaceRootMotionFixture, WorldGoalStaysFixedInTheWorld)
    {
        EXPECT_EQ(m_lookAtNode->GetGoalSpace(), GoalSpace::World);
        ConnectGoals();

        const AZ::Vector3 lookTarget(1.0f, -3.0f, 1.2f);
        SetGoals(AZ::Vector3(-0.08f, 0.03f, 1.5f), AZ::Quaternion::CreateIdentity(), lookTarget);

        GetEMotionFX().Update(0.01f);
        for (int frame = 0; frame < 45; ++frame)
        {
            GetEMotionFX().Update(s_timeStep);
            const AZ::Quaternion headRotation = GetCurrentPose()->GetWorldSpaceTransform(m_headIndex).m_rotation;
            EXPECT_TRUE(RotationsMatch(headRotation, HeadRotationLookingAt(lookTarget)))
                << "Frame " << frame << ": the head does not look at the world target.";
        }
    }

    INSTANTIATE_TEST_SUITE_P(GoalSpace, GoalSpaceRootMotionFixture, ::testing::Bool(),
        [](const ::testing::TestParamInfo<bool>& info)
        {
            return info.param ? "ThroughVector3MathNode" : "DirectFromParameter";
        });
} // namespace EMotionFX
