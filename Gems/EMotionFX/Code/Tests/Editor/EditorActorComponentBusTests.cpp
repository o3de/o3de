/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <limits>

#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/UserSettings/UserSettingsComponent.h>
#include <AzFramework/Components/TransformComponent.h>
#include <AzToolsFramework/Component/EditorComponentAPIComponent.h>
#include <Entity/EditorEntityActionComponent.h>
#include <UI/PropertyEditor/PropertyManagerComponent.h>

#include <Integration/ActorComponentBus.h>
#include <Integration/Editor/Components/EditorActorComponent.h>
#include <Tests/SystemComponentFixture.h>
#include <Tests/TestAssetCode/ActorFactory.h>
#include <Tests/TestAssetCode/SimpleActors.h>
#include <Tests/TestAssetCode/TestActorAssets.h>

namespace EMotionFX
{
    using EditorActorComponentBusFixture = ComponentFixture<
        AZ::AssetManagerComponent,
        AZ::JobManagerComponent,
        AZ::TaskGraphSystemComponent,
        AZ::StreamerComponent,
        AZ::UserSettingsComponent,
        AzToolsFramework::Components::PropertyManagerComponent,
        AzToolsFramework::Components::EditorEntityActionComponent,
        AzToolsFramework::Components::EditorComponentAPIComponent,
        EMotionFX::Integration::SystemComponent
    >;

    class EditorActorComponentBusTests
        : public EditorActorComponentBusFixture
    {
    public:
        void SetUp() override
        {
            EditorActorComponentBusFixture::SetUp();

            m_app.RegisterComponentDescriptor(AzFramework::TransformComponent::CreateDescriptor());
            // BoundingBoxConfiguration must be serialized before EditorActorComponent adds its edit context.
            Integration::ActorComponent::Reflect(m_app.GetSerializeContext());
            m_app.RegisterComponentDescriptor(Integration::EditorActorComponent::CreateDescriptor());

            m_entity = aznew AZ::Entity();
            m_entity->CreateComponent<AzFramework::TransformComponent>();
            m_actorComponent = m_entity->CreateComponent<Integration::EditorActorComponent>();
            m_entity->Init();
            m_entity->Activate();
        }

        void TearDown() override
        {
            if (m_entity)
            {
                AZ::ComponentApplicationBus::Broadcast(&AZ::ComponentApplicationRequests::DeleteEntity, m_entity->GetId());
                m_entity = nullptr;
                m_actorComponent = nullptr;
            }

            EditorActorComponentBusFixture::TearDown();
        }

        AZ::Entity* m_entity = nullptr;
        Integration::EditorActorComponent* m_actorComponent = nullptr;
    };

    TEST_F(EditorActorComponentBusTests, JointQueriesWithoutActor_ReturnSentinels)
    {
        const size_t invalidJoint = std::numeric_limits<size_t>::max();

        size_t jointIndex = 0;
        Integration::ActorComponentRequestBus::EventResult(
            jointIndex, m_entity->GetId(), &Integration::ActorComponentRequestBus::Events::GetJointIndexByName, "rootJoint");
        EXPECT_EQ(jointIndex, invalidJoint);

        jointIndex = 0;
        Integration::ActorComponentRequestBus::EventResult(
            jointIndex, m_entity->GetId(), &Integration::ActorComponentRequestBus::Events::GetJointIndexByName, nullptr);
        EXPECT_EQ(jointIndex, invalidJoint);

        for (const Integration::Space space :
            { Integration::Space::LocalSpace, Integration::Space::ModelSpace, Integration::Space::WorldSpace })
        {
            AZ::Transform jointTransform = AZ::Transform::CreateTranslation(AZ::Vector3(4.0f, 5.0f, 6.0f));
            Integration::ActorComponentRequestBus::EventResult(
                jointTransform, m_entity->GetId(), &Integration::ActorComponentRequestBus::Events::GetJointTransform, 0, space);
            EXPECT_TRUE(jointTransform.IsClose(AZ::Transform::CreateIdentity()));
        }
    }

    TEST_F(EditorActorComponentBusTests, JointQueriesWithActor_ReturnJointData)
    {
        const AZ::Data::AssetId actorAssetId("{5060227D-B6F4-422E-BF82-41AAC5F228A5}");
        AZ::Data::Asset<Integration::ActorAsset> actorAsset = TestActorAssets::GetAssetFromActor(
            actorAssetId, ActorFactory::CreateAndInit<SimpleJointChainActor>(3));
        m_actorComponent->SetActorAsset(actorAsset);

        size_t jointIndex = std::numeric_limits<size_t>::max();
        Integration::ActorComponentRequestBus::EventResult(
            jointIndex, m_entity->GetId(), &Integration::ActorComponentRequestBus::Events::GetJointIndexByName, "rootJoint");
        EXPECT_EQ(jointIndex, 0);
        Integration::ActorComponentRequestBus::EventResult(
            jointIndex, m_entity->GetId(), &Integration::ActorComponentRequestBus::Events::GetJointIndexByName, "joint1");
        EXPECT_EQ(jointIndex, 1);
        Integration::ActorComponentRequestBus::EventResult(
            jointIndex, m_entity->GetId(), &Integration::ActorComponentRequestBus::Events::GetJointIndexByName, "missingJoint");
        EXPECT_EQ(jointIndex, std::numeric_limits<size_t>::max());

        AZ::Transform jointTransform = AZ::Transform::CreateIdentity();
        Integration::ActorComponentRequestBus::EventResult(
            jointTransform,
            m_entity->GetId(),
            &Integration::ActorComponentRequestBus::Events::GetJointTransform,
            1,
            Integration::Space::LocalSpace);
        EXPECT_TRUE(jointTransform.GetTranslation().IsClose(AZ::Vector3::CreateAxisX(1.0f)));
    }
} // namespace EMotionFX
