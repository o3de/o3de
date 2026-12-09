/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <EMotionFX/Source/AnimGraph.h>
#include <EMotionFX/Source/AnimGraphMotionNode.h>
#include <EMotionFX/Source/BlendTree.h>
#include <EMotionFX/Source/BlendTreeBlend2AdditiveNode.h>
#include <EMotionFX/Source/BlendTreeFinalNode.h>
#include <EMotionFX/Source/BlendTreeFloatConstantNode.h>
#include <EMotionFX/Source/BlendTreePoseSubtractNode.h>
#include <EMotionFX/Source/Motion.h>
#include <EMotionFX/Source/MotionData/MotionData.h>
#include <Tests/AnimGraphFixture.h>
#include <Tests/Matchers.h>

namespace EMotionFX
{
    class BlendTreePoseSubtractNodeFixture
        : public AnimGraphFixture
        , public ::testing::WithParamInterface<float>
    {
    public:
        void ConstructGraph() override
        {
            auto animGraph = AnimGraphFactory::Create<OneBlendTreeNodeAnimGraph>();
            m_rootStateMachine = animGraph->GetRootStateMachine();
            BlendTree* blendTree = animGraph->GetBlendTreeNode();
            m_animGraph = AZStd::move(animGraph);

            AddStaticMotion("basePose", m_basePose);
            AddStaticMotion("animatedPose", m_animatedPose);

            AnimGraphMotionNode* basePoseNode = aznew AnimGraphMotionNode();
            basePoseNode->AddMotionId("basePose");
            blendTree->AddChildNode(basePoseNode);
            AnimGraphMotionNode* animatedPoseNode = aznew AnimGraphMotionNode();
            animatedPoseNode->AddMotionId("animatedPose");
            blendTree->AddChildNode(animatedPoseNode);
            BlendTreePoseSubtractNode* poseSubtractNode = aznew BlendTreePoseSubtractNode();
            blendTree->AddChildNode(poseSubtractNode);
            BlendTreeFloatConstantNode* weightNode = aznew BlendTreeFloatConstantNode();
            weightNode->SetValue(GetParam());
            blendTree->AddChildNode(weightNode);
            BlendTreeBlend2AdditiveNode* blendAdditiveNode = aznew BlendTreeBlend2AdditiveNode();
            blendTree->AddChildNode(blendAdditiveNode);
            BlendTreeFinalNode* finalNode = aznew BlendTreeFinalNode();
            blendTree->AddChildNode(finalNode);

            poseSubtractNode->AddConnection(animatedPoseNode, AnimGraphMotionNode::PORTID_OUTPUT_POSE, BlendTreePoseSubtractNode::INPUTPORT_POSE_A);
            poseSubtractNode->AddConnection(basePoseNode, AnimGraphMotionNode::PORTID_OUTPUT_POSE, BlendTreePoseSubtractNode::INPUTPORT_POSE_B);
            blendAdditiveNode->AddConnection(basePoseNode, AnimGraphMotionNode::PORTID_OUTPUT_POSE, BlendTreeBlend2AdditiveNode::INPUTPORT_POSE_A);
            blendAdditiveNode->AddConnection(poseSubtractNode, BlendTreePoseSubtractNode::PORTID_OUTPUT_POSE, BlendTreeBlend2AdditiveNode::INPUTPORT_POSE_B);
            blendAdditiveNode->AddConnection(weightNode, BlendTreeFloatConstantNode::PORTID_OUTPUT_RESULT, BlendTreeBlend2AdditiveNode::INPUTPORT_WEIGHT);
            finalNode->AddConnection(blendAdditiveNode, BlendTreeBlend2AdditiveNode::PORTID_OUTPUT_POSE, BlendTreeFinalNode::PORTID_INPUT_POSE);
        }

    protected:
        void AddStaticMotion(const char* motionId, const Transform& rootJointTransform)
        {
            Motion* motion = AddMotionEntry(motionId, 1.0f)->GetMotion();
            motion->GetMotionData()->AddJoint("rootJoint", rootJointTransform, Transform::CreateIdentity());
        }

        const Transform m_basePose{ AZ::Vector3(1.0f, 2.0f, 3.0f), AZ::Quaternion::CreateRotationZ(1.0f), AZ::Vector3(2.0f, 2.0f, 2.0f) };
        const Transform m_animatedPose{ AZ::Vector3(4.0f, -1.0f, 0.5f), AZ::Quaternion::CreateRotationX(0.5f), AZ::Vector3(1.5f, 0.5f, 1.0f) };
    };

    TEST_P(BlendTreePoseSubtractNodeFixture, AddingSubtractedPoseBackBlendsTowardsInputPose)
    {
        Evaluate();

        Transform expected = m_basePose;
        expected.Blend(m_animatedPose, GetParam());
        EXPECT_THAT(GetOutputTransform(), IsClose(expected));
    }

    INSTANTIATE_TEST_SUITE_P(BlendWeights, BlendTreePoseSubtractNodeFixture, ::testing::Values(0.0f, 0.5f, 1.0f));
} // namespace EMotionFX
