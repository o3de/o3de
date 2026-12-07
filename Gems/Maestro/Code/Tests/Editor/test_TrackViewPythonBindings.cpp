/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */
#include <AzCore/RTTI/BehaviorContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/UnitTest/MockComponentApplication.h>
#include <AzCore/UnitTest/TestTypes.h>

#include <Maestro/Editor/TrackView/TrackViewPythonFuncs.h>

namespace TrackViewPythonBindingsUnitTests
{
    class TrackViewPythonBindingsFixture
        : public UnitTest::LeakDetectionFixture
    {
    protected:
        void SetUp() override
        {
            ON_CALL(m_application, QueryApplicationType(testing::_))
                .WillByDefault(
                    [this](AZ::ApplicationTypeQuery& applicationType)
                    {
                        applicationType.m_maskValue = m_applicationType;
                    });
        }

        AZ::ApplicationTypeQuery::Masks m_applicationType =
            AZ::ApplicationTypeQuery::Masks::Editor | AZ::ApplicationTypeQuery::Masks::Tool;
        testing::NiceMock<UnitTest::MockComponentApplication> m_application;
    };

    TEST_F(TrackViewPythonBindingsFixture, TrackViewDescriptorsReflectSerializationInEditor)
    {
        AZ::SerializeContext serializeContext;
        AzToolsFramework::TrackViewFuncsHandler::Reflect(&serializeContext);
        AzToolsFramework::TrackViewComponent::Reflect(&serializeContext);

        EXPECT_NE(serializeContext.FindClassData(azrtti_typeid<AzToolsFramework::TrackViewFuncsHandler>()), nullptr);
        EXPECT_NE(serializeContext.FindClassData(azrtti_typeid<AzToolsFramework::TrackViewComponent>()), nullptr);
    }

    TEST_F(TrackViewPythonBindingsFixture, TrackViewEditorCommands_ApiExists)
    {
        AZ::BehaviorContext behaviorContext;
        AzToolsFramework::TrackViewFuncsHandler::Reflect(&behaviorContext);

        EXPECT_TRUE(behaviorContext.m_methods.find("set_recording") != behaviorContext.m_methods.end());

        EXPECT_TRUE(behaviorContext.m_methods.find("new_sequence") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("delete_sequence") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("set_current_sequence") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("get_num_sequences") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("get_sequence_name") != behaviorContext.m_methods.end());

        EXPECT_TRUE(behaviorContext.m_methods.find("get_sequence_time_range") != behaviorContext.m_methods.end());

        EXPECT_TRUE(behaviorContext.m_methods.find("set_sequence_time_range") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("play_sequence") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("stop_sequence") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("set_time") != behaviorContext.m_methods.end());

        EXPECT_TRUE(behaviorContext.m_methods.find("add_node") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("add_selected_entities") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("add_layer_node") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("delete_node") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("add_track") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("delete_track") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("get_num_nodes") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("get_node_name") != behaviorContext.m_methods.end());

        EXPECT_TRUE(behaviorContext.m_methods.find("get_num_track_keys") != behaviorContext.m_methods.end());

        EXPECT_TRUE(behaviorContext.m_methods.find("get_key_value") != behaviorContext.m_methods.end());
        EXPECT_TRUE(behaviorContext.m_methods.find("get_interpolated_value") != behaviorContext.m_methods.end());
    }

    TEST_F(TrackViewPythonBindingsFixture, TrackViewDescriptorsReflectOnlySerializationInOtherTools)
    {
        m_applicationType = AZ::ApplicationTypeQuery::Masks::Tool;
        AZ::SerializeContext serializeContext;
        AZ::BehaviorContext behaviorContext;
        AzToolsFramework::TrackViewFuncsHandler::Reflect(&serializeContext);
        AzToolsFramework::TrackViewComponent::Reflect(&serializeContext);
        AzToolsFramework::TrackViewFuncsHandler::Reflect(&behaviorContext);
        AzToolsFramework::TrackViewComponent::Reflect(&behaviorContext);

        EXPECT_NE(serializeContext.FindClassData(azrtti_typeid<AzToolsFramework::TrackViewFuncsHandler>()), nullptr);
        EXPECT_NE(serializeContext.FindClassData(azrtti_typeid<AzToolsFramework::TrackViewComponent>()), nullptr);
        EXPECT_FALSE(behaviorContext.m_methods.contains("get_num_sequences"));
        EXPECT_FALSE(behaviorContext.m_ebuses.contains("EditorLayerTrackViewRequestBus"));
    }

    TEST_F(TrackViewPythonBindingsFixture, TrackViewComponent_ApiExists)
    {
        AZ::BehaviorContext behaviorContext;
        AzToolsFramework::TrackViewComponent::Reflect(&behaviorContext);

        auto itTrackViewBus = behaviorContext.m_ebuses.find("EditorLayerTrackViewRequestBus");
        ASSERT_NE(itTrackViewBus, behaviorContext.m_ebuses.end());
        {
            AZ::BehaviorEBus* behaviorBus = itTrackViewBus->second;
            EXPECT_TRUE(behaviorBus->m_events.find("AddNode") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddTrack") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddLayerNode") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddSelectedEntities") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddNode") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddTrack") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddLayerNode") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("AddSelectedEntities") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("DeleteNode") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("DeleteTrack") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("DeleteSequence") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetInterpolatedValue") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetKeyValue") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetNodeName") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetNumNodes") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetNumSequences") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetNumTrackKeys") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetSequenceName") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("GetSequenceTimeRange") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("NewSequence") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("PlaySequence") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("SetCurrentSequence") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("SetRecording") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("SetSequenceTimeRange") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("SetTime") != behaviorBus->m_events.end());
            EXPECT_TRUE(behaviorBus->m_events.find("StopSequence") != behaviorBus->m_events.end());
        }
    }
}
