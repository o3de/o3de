/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <MCore/Source/AttributeFloat.h>
#include <EMotionFX/Source/AnimGraph.h>
#include <EMotionFX/Source/AnimGraphNode.h>
#include <EMotionFX/Source/AnimGraphMotionNode.h>
#include <EMotionFX/Source/AnimGraphStateMachine.h>
#include <EMotionFX/Source/AnimGraphParameterCondition.h>
#include <EMotionFX/Source/AnimGraphStateTransition.h>
#include <EMotionFX/Source/BlendTree.h>
#include <EMotionFX/Source/EMotionFXManager.h>
#include <EMotionFX/Source/Importer/Importer.h>
#include <EMotionFX/Source/Motion.h>
#include <EMotionFX/Source/MotionInstance.h>
#include <EMotionFX/Source/MotionSet.h>
#include <EMotionFX/Source/Node.h>
#include <EMotionFX/Source/Skeleton.h>
#include <EMotionFX/Source/TransformData.h>
#include <EMotionFX/Source/MotionEventTable.h>
#include <EMotionFX/Source/MotionEventTrack.h>
#include <EMotionFX/Source/TwoStringEventData.h>
#include <EMotionFX/Source/Parameter/BoolParameter.h>
#include <EMotionFX/Source/Parameter/ParameterFactory.h>
#include <EMotionFX/Source/MotionData/NonUniformMotionData.h>
#include <Tests/JackGraphFixture.h>
#include <Tests/TestAssetCode/TestMotionAssets.h>
#include <AzCore/Math/Vector2.h>
#include <limits>
#include <cmath>
#include <EMotionFX/Source/ActorInstance.h>


namespace EMotionFX
{
    struct MotionExtractionTestsData
    {
        std::vector<float> m_durationMultipliers;
        std::vector<AZ::u32> m_numOfLoops;
    };

    std::vector<MotionExtractionTestsData> motionExtractionTestData
    {
        {
            {0.001f, 0.01f, 1.0f},
            {1000, 100, 1}
        }
    };

    class MotionExtractionFixtureBase
        : public JackGraphFixture
    {
    public:
        virtual void ConstructGraph() override
        {
            JackGraphFixture::ConstructGraph();
            m_jackSkeleton = m_actor->GetSkeleton();
            m_actorInstance->SetMotionExtractionEnabled(true);
            m_actor->AutoSetMotionExtractionNode();

            m_rootNode = m_jackSkeleton->FindNodeAndIndexByName("jack_root", m_jackRootIndex);
            m_hipNode = m_jackSkeleton->FindNodeAndIndexByName("Bip01__pelvis", m_jackHipIndex);
            m_jackPose = m_actorInstance->GetTransformData()->GetCurrentPose();
            AddMotionEntry(TestMotionAssets::GetJackWalkForward(), "jack_walk_forward_aim_zup");

            /*
            +------------+       +---------+
            |m_motionNode+------>+finalNode|
            +------------+       +---------+
            */
            m_motionNode = aznew AnimGraphMotionNode();
            BlendTreeFinalNode* finalNode = aznew BlendTreeFinalNode();
            m_motionNode->AddMotionId("jack_walk_forward_aim_zup");
            m_motionNode->SetLoop(true);
            m_motionNode->SetMotionExtraction(true);
            
            m_blendTree = aznew BlendTree();
            m_blendTree->AddChildNode(m_motionNode);
            m_blendTree->AddChildNode(finalNode);
            m_animGraph->GetRootStateMachine()->AddChildNode(m_blendTree);
            m_animGraph->GetRootStateMachine()->SetEntryState(m_blendTree);
            finalNode->AddConnection(m_motionNode, AnimGraphMotionNode::OUTPUTPORT_POSE, BlendTreeFinalNode::INPUTPORT_POSE);
        }

        void AddMotionEntry(Motion* motion, const AZStd::string& motionId)
        {
            m_motion = motion;
            EMotionFX::MotionSet::MotionEntry* newMotionEntry = aznew EMotionFX::MotionSet::MotionEntry();
            newMotionEntry->SetMotion(m_motion);
            m_motionSet->AddMotionEntry(newMotionEntry);
            m_motionSet->SetMotionEntryId(newMotionEntry, motionId);
        }

        AZ::Vector3 ExtractLastFramePos()
        {
            Node* motionExtractionNode = m_actor->GetMotionExtractionNode();
            if (!motionExtractionNode)
            {
                return AZ::Vector3::CreateZero();
            }

            auto motionData = azdynamic_cast<NonUniformMotionData*>(m_motion->GetMotionData());
            auto result = motionData->FindJointIndexByNameId(motionExtractionNode->GetID());
            if (!result.IsSuccess())
            {
                return AZ::Vector3::CreateZero();
            }

            const size_t motionJointIndex = result.GetValue();
            AZ::Vector3 position = AZ::Vector3::CreateZero();
            if (motionData->IsJointPositionAnimated(motionJointIndex))
            {
                const size_t sampleIndex = motionData->GetNumJointPositionSamples(motionJointIndex) - 1;
                position = motionData->GetJointPositionSample(motionJointIndex, sampleIndex).m_value;
            }

            return position;
        }

    protected:
        size_t m_jackRootIndex = InvalidIndex;
        size_t m_jackHipIndex = InvalidIndex;
        AnimGraphMotionNode* m_motionNode = nullptr;
        BlendTree* m_blendTree = nullptr;
        Motion* m_motion = nullptr;
        Node* m_rootNode = nullptr;
        Node* m_hipNode = nullptr;
        Pose* m_jackPose = nullptr;
        Skeleton* m_jackSkeleton = nullptr;
    };
    

    class MotionExtractionFixture
        : public MotionExtractionFixtureBase
        , public ::testing::WithParamInterface<testing::tuple<bool, MotionExtractionTestsData>>
    {
    public:
        void ConstructGraph() override
        {
            MotionExtractionFixtureBase::ConstructGraph();
            m_reverse = testing::get<0>(GetParam());
            m_param = testing::get<1>(GetParam());
        }

    protected:
        MotionExtractionTestsData m_param;
        bool m_reverse = false;
    };

    class SyncMotionExtractionFixture
        : public MotionExtractionFixture
    {
    public:
        void ConstructGraph() override
        {
            JackGraphFixture::ConstructGraph();
            m_jackSkeleton = m_actor->GetSkeleton();
            m_actorInstance->SetMotionExtractionEnabled(true);
            m_actor->AutoSetMotionExtractionNode();

            m_jackPose = m_actorInstance->GetTransformData()->GetCurrentPose();

            Motion* motion = TestMotionAssets::GetJackWalkForward();
            AddMotionEntry(motion, "jack_walk_forward_aim_zup");

            /*
                +-------------+        +-------------+
                |m_motionNode1|---o--->+m_motionNode2|
                +-------------+        +-------------+

                Where o = parameter condition, checking if the parameter "Trigger" is set to a value of 1.
            */
            m_motionNode1 = aznew AnimGraphMotionNode();
            m_motionNode1->AddMotionId("jack_walk_forward_aim_zup");

            m_motionNode2 = aznew AnimGraphMotionNode();
            m_motionNode2->AddMotionId("jack_walk_forward_aim_zup");

            m_triggerParameter = static_cast<BoolParameter*>(ParameterFactory::Create(azrtti_typeid<BoolParameter>()));
            m_triggerParameter->SetName("Trigger");
            m_triggerParameter->SetDefaultValue(false);
            m_animGraph->AddParameter(m_triggerParameter);

            m_motion->GetEventTable()->GetSyncTrack()->AddEvent(0.3f, AZStd::make_shared<TwoStringEventData>("SyncA"));
            m_motion->GetEventTable()->GetSyncTrack()->AddEvent(0.6f, AZStd::make_shared<TwoStringEventData>("SyncB"));

            AnimGraphParameterCondition* paramCondition = aznew AnimGraphParameterCondition("Trigger", 1.0f, AnimGraphParameterCondition::EFunction::FUNCTION_EQUAL);
            AnimGraphStateTransition* transition = aznew AnimGraphStateTransition(m_motionNode1, m_motionNode2, {paramCondition}, 0.1f);
            transition->SetSyncMode(AnimGraphObject::ESyncMode::SYNCMODE_CLIPBASED);
            transition->SetExtractionMode(AnimGraphObject::EExtractionMode::EXTRACTIONMODE_TARGETONLY);
            transition->SetEventFilterMode(AnimGraphObject::EEventMode::EVENTMODE_FOLLOWERONLY);
            m_animGraph->GetRootStateMachine()->AddTransition(transition);
            
            m_animGraph->GetRootStateMachine()->AddChildNode(m_motionNode1);
            m_animGraph->GetRootStateMachine()->AddChildNode(m_motionNode2);
            m_animGraph->GetRootStateMachine()->SetEntryState(m_motionNode1);
        }

    protected:
        AnimGraphMotionNode* m_motionNode1 = nullptr;
        AnimGraphMotionNode* m_motionNode2 = nullptr;
        BoolParameter* m_triggerParameter = nullptr;
    };


#ifndef EMFX_SCALE_DISABLED
    TEST_F(MotionExtractionFixtureBase, ScaleTest)
    {
        const float scale = 2.0f;
        m_actorInstance->SetLocalSpaceScale(AZ::Vector3(scale, scale, scale));

        ASSERT_TRUE(m_motionNode->GetIsMotionExtraction()) << "Motion node should use motion extraction effect.";
        ASSERT_NE(m_actor->GetMotionExtractionNode(), nullptr) << "Actor's motion extraction node should not be nullptr.";

        // Move the character forward in 30 steps.
        // Make it so it exactly ends at the end of the motion.
        // The amount we move should be scaled up with the actor instance scale.
        const float expectedY = ExtractLastFramePos().GetY() * scale;
        const float duration = m_motion->GetDuration();
        const AZ::u32 numSteps = 30;
        const float stepSize = duration / static_cast<float>(numSteps);
        for (AZ::u32 i = 0; i < numSteps; ++i)
        {
            GetEMotionFX().Update(stepSize);
        }

        // Make sure we also really end where we expect.
        // Motion extraction will introduce some small inaccuracies, so we can't use AZ::g_fltEps here, but need a slightly larger value in our AZ::IsClose().
        const float yPos = m_actorInstance->GetWorldSpaceTransform().m_position.GetY();
        EXPECT_TRUE(AZ::IsClose(yPos, expectedY, 0.01f));
    }
#endif

    TEST_P(MotionExtractionFixture, ReverseRotationMotionExtractionOutputsCorrectDelta)
    {
        // Test motion extraction with reverse effect on and off, rotation to 90 degrees left and right
        m_motionNode->FindMotionInstance(m_animGraphInstance)->SetMotionExtractionEnabled(true);
        m_motionNode->SetReverse(m_reverse);
        GetEMotionFX().Update(0.0f);
        EXPECT_TRUE(m_motionNode->GetIsMotionExtraction()) << "Motion node should use motion extraction effect.";
        EXPECT_NE(m_actor->GetMotionExtractionNode(), nullptr) << "Actor's motion extraction node should not be nullptr.";

        // The expected delta used is the distance of the jack walk forward motion will move in 1 complete duration
        const float expectedDelta = ExtractLastFramePos().GetY();
        for (size_t paramIndex = 0; paramIndex < m_param.m_durationMultipliers.size(); paramIndex++)
        {
            // Test motion extraction under different durations/time deltas
            const float motionDuration = 1.066f * m_param.m_durationMultipliers[paramIndex];
            const float originalPositionY = m_actorInstance->GetWorldSpaceTransform().m_position.GetY();
            for (AZ::u32 i = 0; i < m_param.m_numOfLoops[paramIndex]; i++)
            {
                GetEMotionFX().Update(motionDuration);
            }
            const float updatedPositionY = m_actorInstance->GetWorldSpaceTransform().m_position.GetY();
            const float actualDeltaY = AZ::GetAbs(updatedPositionY - originalPositionY);
            EXPECT_TRUE(AZ::GetAbs(actualDeltaY - expectedDelta) < 0.002f)
                << "The absolute difference between actual delta and expected delta of Y-axis should be less than 0.002f.";
        }

        // Test motion extraction with rotation
        const AZ::Quaternion actorRotation(0.0f, 0.0f, -1.0f, 1.0f);
        m_actorInstance->SetLocalSpaceRotation(actorRotation.GetNormalized());
        GetEMotionFX().Update(0.0f);
        for (size_t paramIndex = 0; paramIndex < m_param.m_durationMultipliers.size(); paramIndex++)
        {
            const float motionDuration = 1.066f * m_param.m_durationMultipliers[paramIndex];
            const float originalPositionX = m_actorInstance->GetWorldSpaceTransform().m_position.GetX();
            for (AZ::u32 i = 0; i < m_param.m_numOfLoops[paramIndex]; i++)
            {
                GetEMotionFX().Update(motionDuration);
            }
            const float updatedPositionX = m_actorInstance->GetWorldSpaceTransform().m_position.GetX();
            const float actualDeltaX = AZ::GetAbs(updatedPositionX - originalPositionX);
            EXPECT_TRUE(AZ::GetAbs(actualDeltaX - expectedDelta) < 0.002f)
                << "The absolute difference between actual delta and expected delta of X-axis should be less than 0.002f.";
        }
    }

    TEST_P(MotionExtractionFixture, DiagonalRotationMotionExtractionOutputsCorrectDelta)
    {
        // Test motion extraction with diagonal rotation
        m_motionNode->FindMotionInstance(m_animGraphInstance)->SetMotionExtractionEnabled(true);
        GetEMotionFX().Update(0.0f);

        const float expectedDeltaX = 1.30162f;
        const float expectedDeltaY = 0.97622f;

        // Use m_reverse to decide rotating diagonally to the left(0.5) or right(-0.5)
        const AZ::Quaternion diagonalRotation = m_reverse ? AZ::Quaternion(0.0f, 0.0f, 0.5f, 1.0f) : AZ::Quaternion(0.0f, 0.0f, -0.5f, 1.0f);
        m_actorInstance->SetLocalSpaceRotation(diagonalRotation.GetNormalized());
        GetEMotionFX().Update(0.0f);
        for (size_t paramIndex = 0; paramIndex < m_param.m_durationMultipliers.size(); paramIndex++)
        {
            const float originalPositionX = m_actorInstance->GetWorldSpaceTransform().m_position.GetX();
            const float originalPositionY = m_actorInstance->GetWorldSpaceTransform().m_position.GetY();
            const float motionDuration = 1.066f * m_param.m_durationMultipliers[paramIndex];
            for (AZ::u32 i = 0; i < m_param.m_numOfLoops[paramIndex]; i++)
            {
                GetEMotionFX().Update(motionDuration);
            }
            const float updatedPositionX = m_actorInstance->GetWorldSpaceTransform().m_position.GetX();
            const float updatedPositionY = m_actorInstance->GetWorldSpaceTransform().m_position.GetY();
            const float actualDeltaX = AZ::GetAbs(updatedPositionX - originalPositionX);
            const float actualDeltaY = AZ::GetAbs(updatedPositionY - originalPositionY);
            EXPECT_NEAR(actualDeltaX, expectedDeltaX, 0.001f)
                << "Diagonal Rotation: The absolute difference between actual delta and expected delta of X-axis should be less than 0.001f.";
            EXPECT_NEAR(actualDeltaY, expectedDeltaY, 0.001f)
                << "Diagonal Rotation: The absolute difference between actual delta and expected delta of Y-axis should be less than 0.001f.";
        }
    }

    TEST_F(SyncMotionExtractionFixture, VerifyFirstFrameSync)
    {
        ASSERT_NE(m_motionNode1->FindMotionInstance(m_animGraphInstance), nullptr);
        ASSERT_NE(m_motionNode2->FindMotionInstance(m_animGraphInstance), nullptr);
        GetEMotionFX().Update(0.0f);

        // Make sure we're out of sync first.
        m_motionNode1->SetCurrentPlayTimeNormalized(m_animGraphInstance, 0.75f);
        m_motionNode2->SetCurrentPlayTimeNormalized(m_animGraphInstance, 0.2f);
        auto* param = m_animGraphInstance->GetParameterValueChecked<MCore::AttributeBool>(0); 
        param->SetValue(true); // Trigger the transition into motion 2.

        // Update one frame, which is the first frame during the synced transition.
        // We currently expect the motion extraction delta to be zero here. This is in order to prevent possible teleports which can happen.
        // This is because the presync time value of the second motion node is from the unsynced playback.
        // When we improve our syncing system we can handle this differently and we won't expect a zero trajectory delta anymore.
        GetEMotionFX().Update(0.15f);
        EXPECT_FLOAT_EQ(m_actorInstance->GetTrajectoryDeltaTransform().m_position.GetLength(), 0.0f);
        EXPECT_FLOAT_EQ(m_motionNode1->GetCurrentPlayTime(m_animGraphInstance), m_motionNode2->GetCurrentPlayTime(m_animGraphInstance));
        EXPECT_EQ(m_animGraphInstance->GetEventBuffer().GetNumEvents(), 0);

        // The second frame should be as normal.
        GetEMotionFX().Update(0.15f);
        EXPECT_GT(m_actorInstance->GetTrajectoryDeltaTransform().m_position.GetLength(), 0.0f);
        EXPECT_LE(m_actorInstance->GetTrajectoryDeltaTransform().m_position.GetLength(), 0.3f);
        EXPECT_FLOAT_EQ(m_motionNode1->GetCurrentPlayTime(m_animGraphInstance), m_motionNode2->GetCurrentPlayTime(m_animGraphInstance));
        EXPECT_EQ(m_animGraphInstance->GetEventBuffer().GetNumEvents(), 0);
    }
    
    class MotionExtractionSamplingFixture : public MotionExtractionFixtureBase
    {
    public:
        void ConstructGraph() override
        {
            MotionExtractionFixtureBase::ConstructGraph();
            m_motionNode->SetLoop(false);
        }
    };

    TEST_F(MotionExtractionSamplingFixture, SampledRangeMatchesRuntimeExtractionWithoutChangingPlayback)
    {
        Evaluate(0.01f); // Consume the runtime's one-time first-frame correction.
        MotionInstance* motion = m_motionNode->FindMotionInstance(m_animGraphInstance);
        ASSERT_NE(motion, nullptr);
        const AZ::Quaternion startRotation = m_actorInstance->GetLocalSpaceTransform().m_rotation;
        Evaluate(0.1f);
        const float previous = motion->GetLastCurrentTime();
        const float current = motion->GetCurrentTime();
        const auto loops = motion->GetNumCurrentLoops();
        const Transform runtime = m_actorInstance->GetTrajectoryDeltaTransform();
        Transform sampled;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(previous, current, startRotation, sampled));
        EXPECT_TRUE(sampled.m_position.IsClose(runtime.m_position, 0.0001f));
        EXPECT_GT(fabsf(sampled.m_rotation.Dot(runtime.m_rotation)), 0.999999f);
        EXPECT_FLOAT_EQ(motion->GetLastCurrentTime(), previous);
        EXPECT_FLOAT_EQ(motion->GetCurrentTime(), current);
        EXPECT_EQ(motion->GetNumCurrentLoops(), loops);
        EXPECT_TRUE(m_actorInstance->GetTrajectoryDeltaTransform().m_position.IsClose(runtime.m_position));
    }

    TEST_F(MotionExtractionSamplingFixture, ExactSubrangesComposeToTheOriginalInterval)
    {
        Evaluate(0.01f);
        MotionInstance* motion = m_motionNode->FindMotionInstance(m_animGraphInstance);
        ASSERT_NE(motion, nullptr);
        const float start = motion->GetCurrentTime();
        const float middle = motion->GetDuration() * 0.4f;
        const float end = motion->GetDuration() * 0.8f;
        ASSERT_LT(start, middle);
        Transform fullPose = m_actorInstance->GetLocalSpaceTransform();
        fullPose.m_rotation = AZ::Quaternion::CreateRotationZ(AZ::DegToRad(45.0f));
        EMFX_SCALECODE(fullPose.m_scale = AZ::Vector3(2.0f);)
        Transform splitPose = fullPose;
        Transform delta;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(start, end, fullPose.m_rotation, delta));
        ActorInstance::ApplyMotionExtractionDelta(fullPose, delta);
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(start, middle, splitPose.m_rotation, delta));
        ActorInstance::ApplyMotionExtractionDelta(splitPose, delta);
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(middle, end, splitPose.m_rotation, delta));
        ActorInstance::ApplyMotionExtractionDelta(splitPose, delta);
        EXPECT_TRUE(splitPose.m_position.IsClose(fullPose.m_position, 0.001f));
        EXPECT_GT(fabsf(splitPose.m_rotation.Dot(fullPose.m_rotation)), 0.999999f);
    }

    TEST_F(MotionExtractionSamplingFixture, SamplerRejectsInvalidRangesAndDisabledExtraction)
    {
        Evaluate(0.01f);
        MotionInstance* motion = m_motionNode->FindMotionInstance(m_animGraphInstance);
        ASSERT_NE(motion, nullptr);
        Transform delta;
        const auto rotation = AZ::Quaternion::CreateIdentity();
        EXPECT_FALSE(motion->SampleMotionExtractionDelta(-0.1f, 0.1f, rotation, delta));
        EXPECT_FALSE(motion->SampleMotionExtractionDelta(0.2f, 0.1f, rotation, delta));
        EXPECT_FALSE(motion->SampleMotionExtractionDelta(0.0f, motion->GetDuration() + 1.0f, rotation, delta));
        EXPECT_FALSE(motion->SampleMotionExtractionDelta(0.0f, std::numeric_limits<float>::quiet_NaN(), rotation, delta));
        EXPECT_TRUE(motion->SampleMotionExtractionDelta(0.1f, 0.1f, rotation, delta));
        EXPECT_TRUE(delta.m_position.IsClose(AZ::Vector3::CreateZero()));
        motion->SetMotionExtractionEnabled(false);
        EXPECT_FALSE(motion->SampleMotionExtractionDelta(0.0f, 0.1f, rotation, delta));
    }

    // Root motion that walks a quarter circle of radius 2 while turning 180 degrees about Z and
    // climbing 0.5, starting 30 degrees away from the bind pose. The motion also carries the
    // pelvis with half the actor's bind height, so retargeting doubles root translation.
    class TurningMotionExtractionFixture : public MotionExtractionSamplingFixture
    {
    public:
        static constexpr float s_duration = 2.0f;
        static constexpr float s_startYawDegrees = 30.0f;
        static constexpr float s_turnDegrees = 180.0f;
        static constexpr float s_climb = 0.5f;
        static constexpr float s_retargetHeightFactor = 2.0f;

        void ConstructGraph() override
        {
            MotionExtractionSamplingFixture::ConstructGraph();
            AddMotionEntry(CreateTurningMotion(), "synthetic_turn");
            m_motionNode->ReplaceMotionId("jack_walk_forward_aim_zup", "synthetic_turn");
        }

        Motion* CreateTurningMotion()
        {
            const Pose* bindPose = m_actorInstance->GetTransformData()->GetBindPose();
            const Node* extractionNode = m_actor->GetMotionExtractionNode();
            const Transform& rootBind = bindPose->GetLocalSpaceTransform(extractionNode->GetNodeIndex());

            Motion* motion = aznew Motion("synthetic_turn");
            NonUniformMotionData* motionData = aznew NonUniformMotionData();
            motion->SetMotionData(motionData);
            const size_t joint = motionData->AddJoint(extractionNode->GetNameString(), rootBind, rootBind);
            constexpr size_t sampleCount = 41;
            motionData->AllocateJointPositionSamples(joint, sampleCount);
            motionData->AllocateJointRotationSamples(joint, sampleCount);
            for (size_t i = 0; i < sampleCount; ++i)
            {
                const float time = s_duration * static_cast<float>(i) / static_cast<float>(sampleCount - 1);
                const float progress = time / s_duration;
                const float angle = AZ::Constants::HalfPi * progress;
                const AZ::Vector3 offset(2.0f * sinf(angle), 2.0f * (1.0f - cosf(angle)), s_climb * progress);
                const float yaw = AZ::DegToRad(s_startYawDegrees + s_turnDegrees * progress);
                motionData->SetJointPositionSample(joint, i, { time, rootBind.m_position + offset });
                motionData->SetJointRotationSample(joint, i, { time, AZ::Quaternion::CreateRotationZ(yaw) * rootBind.m_rotation });
            }

            if (m_hipNode && m_hipNode != extractionNode)
            {
                const Transform& hipBind = bindPose->GetLocalSpaceTransform(m_jackHipIndex);
                Transform motionHipBind = hipBind;
                motionHipBind.m_position.SetZ(hipBind.m_position.GetZ() / s_retargetHeightFactor);
                motionData->AddJoint(m_hipNode->GetNameString(), hipBind, motionHipBind);
            }

            motion->UpdateDuration();
            return motion;
        }

        MotionInstance* StartTurningMotion()
        {
            Evaluate(0.01f); // Consume the runtime's one-time first-frame correction.
            MotionInstance* motion = m_motionNode->FindMotionInstance(m_animGraphInstance);
            if (motion)
            {
                EXPECT_FLOAT_EQ(motion->GetDuration(), s_duration);
            }
            return motion;
        }

        // Applies [start, end] in one step and as [start, middle] + [middle, end], from a turned,
        // scaled pose, and expects the same result.
        void ExpectSubrangesCompose(const MotionInstance* motion)
        {
            const float start = 0.25f;
            const float middle = 1.1f;
            const float end = 1.9f;
            Transform fullPose = Transform::CreateIdentity();
            fullPose.m_position = AZ::Vector3(1.0f, -2.0f, 0.5f);
            fullPose.m_rotation = AZ::Quaternion::CreateRotationZ(AZ::DegToRad(-60.0f));
            EMFX_SCALECODE(fullPose.m_scale = AZ::Vector3(2.0f);)
            const AZ::Quaternion startRotation = fullPose.m_rotation;
            Transform splitPose = fullPose;
            Transform delta;
            ASSERT_TRUE(motion->SampleMotionExtractionDelta(start, end, fullPose.m_rotation, delta));
            ActorInstance::ApplyMotionExtractionDelta(fullPose, delta);
            ASSERT_TRUE(motion->SampleMotionExtractionDelta(start, middle, splitPose.m_rotation, delta));
            ActorInstance::ApplyMotionExtractionDelta(splitPose, delta);
            ASSERT_TRUE(motion->SampleMotionExtractionDelta(middle, end, splitPose.m_rotation, delta));
            ActorInstance::ApplyMotionExtractionDelta(splitPose, delta);
            EXPECT_TRUE(splitPose.m_position.IsClose(fullPose.m_position, 0.001f));
            EXPECT_GT(fabsf(splitPose.m_rotation.Dot(fullPose.m_rotation)), 0.99999f);

            // The interval turns 148.5 degrees: the trajectory really changes direction.
            EXPECT_LT(fabsf(fullPose.m_rotation.Dot(startRotation)), 0.5f);
        }
    };

    TEST_F(TurningMotionExtractionFixture, SampledRangeMatchesRuntimeExtractionWhileTurning)
    {
        MotionInstance* motion = StartTurningMotion();
        ASSERT_NE(motion, nullptr);
        Evaluate(0.5f);
        const AZ::Quaternion startRotation = m_actorInstance->GetLocalSpaceTransform().m_rotation;
        ASSERT_LT(fabsf(startRotation.Dot(AZ::Quaternion::CreateIdentity())), 0.99f); // The actor has turned.
        Evaluate(0.4f);
        const Transform runtime = m_actorInstance->GetTrajectoryDeltaTransform();
        Transform sampled;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(motion->GetLastCurrentTime(), motion->GetCurrentTime(), startRotation, sampled));
        EXPECT_TRUE(sampled.m_position.IsClose(runtime.m_position, 0.0001f));
        EXPECT_GT(fabsf(sampled.m_rotation.Dot(runtime.m_rotation)), 0.999999f);
        EXPECT_GT(runtime.m_position.GetLength(), 0.1f);
    }

    TEST_F(TurningMotionExtractionFixture, SubrangesComposeWhileTurning)
    {
        MotionInstance* motion = StartTurningMotion();
        ASSERT_NE(motion, nullptr);
        ExpectSubrangesCompose(motion);
    }

    TEST_F(TurningMotionExtractionFixture, SubrangesComposeWithVerticalExtraction)
    {
        MotionInstance* motion = StartTurningMotion();
        ASSERT_NE(motion, nullptr);
        const AZ::Quaternion rotation = AZ::Quaternion::CreateRotationZ(AZ::DegToRad(-60.0f));
        Transform flat;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(0.0f, s_duration, rotation, flat));
        EXPECT_NEAR(flat.m_position.GetZ(), 0.0f, 0.0001f);

        m_motion->SetMotionExtractionFlags(MOTIONEXTRACT_CAPTURE_Z);
        Transform vertical;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(0.0f, s_duration, rotation, vertical));
        EXPECT_NEAR(vertical.m_position.GetZ(), s_climb, 0.0001f);
        EXPECT_TRUE(AZ::Vector2(vertical.m_position).IsClose(AZ::Vector2(flat.m_position), 0.0001f));
        ExpectSubrangesCompose(motion);
    }

    TEST_F(TurningMotionExtractionFixture, SubrangesComposeWithRetargeting)
    {
        ASSERT_NE(m_hipNode, nullptr);
        ASSERT_NE(m_hipNode, m_actor->GetMotionExtractionNode());
        ASSERT_TRUE(m_actor->GetMotionExtractionNode()->GetIsRootNode());
        MotionInstance* motion = StartTurningMotion();
        ASSERT_NE(motion, nullptr);
        const AZ::Quaternion rotation = AZ::Quaternion::CreateIdentity();
        Transform plain;
        motion->SetRetargetingEnabled(false);
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(0.25f, 1.9f, rotation, plain));

        m_actor->SetRetargetRootNodeIndex(m_jackHipIndex);
        motion->SetRetargetingEnabled(true);
        Transform retargeted;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(0.25f, 1.9f, rotation, retargeted));
        EXPECT_TRUE(retargeted.m_position.IsClose(plain.m_position * s_retargetHeightFactor, 0.001f));
        EXPECT_GT(fabsf(retargeted.m_rotation.Dot(plain.m_rotation)), 0.999999f);
        ExpectSubrangesCompose(motion);
    }

    TEST_F(TurningMotionExtractionFixture, SubrangesComposeWithMirroring)
    {
        MotionInstance* motion = StartTurningMotion();
        ASSERT_NE(motion, nullptr);
        const AZ::Quaternion rotation = AZ::Quaternion::CreateIdentity();
        Transform plain;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(0.25f, 1.9f, rotation, plain));

        // Mirror the root across the YZ plane: the turn and the sideways travel change sign.
        m_actor->AllocateNodeMirrorInfos();
        m_actor->GetNodeMirrorInfo(m_actor->GetMotionExtractionNode()->GetNodeIndex()).m_axis = 0;
        motion->SetMirrorMotion(true);
        Transform mirrored;
        ASSERT_TRUE(motion->SampleMotionExtractionDelta(0.25f, 1.9f, rotation, mirrored));
        EXPECT_GT(fabsf(plain.m_rotation.GetZ()), 0.5f);
        EXPECT_NEAR(mirrored.m_rotation.GetZ() * mirrored.m_rotation.GetW(), -plain.m_rotation.GetZ() * plain.m_rotation.GetW(), 0.0001f);
        EXPECT_FALSE(mirrored.m_position.IsClose(plain.m_position, 0.01f));
        ExpectSubrangesCompose(motion);
    }

    INSTANTIATE_TEST_SUITE_P(MotionExtraction_OutputTests,
        MotionExtractionFixture,
        ::testing::Combine(
            ::testing::Bool(),
            ::testing::ValuesIn(motionExtractionTestData)
        )
    );
    
} // end namespace EMotionFX
