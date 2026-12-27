/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzNetworking/Serialization/DeltaSerializer.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/std/containers/fixed_vector.h>
#include <AzCore/std/containers/list.h>
#include <AzCore/std/containers/map.h>
#include <AzCore/std/containers/set.h>

namespace UnitTest
{
    struct DeltaDataElement
    {
        AzNetworking::PacketId m_packetId = AzNetworking::InvalidPacketId;
        bool m_isValid = true;
        char m_charKey = 'a';
        uint8_t m_bitfield = 0;
        uint16_t m_subId = 0;
        uint32_t m_id = 0;
        uint64_t m_sequence = 0;
        int8_t m_offset = 0;
        int16_t m_index = 0;
        AZ::TimeMs m_timeMs = AZ::Time::ZeroTimeMs;
        double m_frequency = 0;
        float m_blendFactor = 0.f;
        AZStd::vector<int> m_forwardVector, m_reverseVector;
        AZStd::fixed_string<32> m_name = "DeltaElem";

        bool Serialize(AzNetworking::ISerializer& serializer)
        {
            if (!serializer.Serialize(m_isValid, "Valid")
             || !serializer.Serialize(m_charKey, "CharKey")
             || !serializer.Serialize(m_packetId, "PacketId")
             || !serializer.Serialize(m_bitfield, "Bitfield")
             || !serializer.Serialize(m_subId, "SubId")
             || !serializer.Serialize(m_id, "Id")
             || !serializer.Serialize(m_sequence, "Sequence")
             || !serializer.Serialize(m_offset, "Offset")
             || !serializer.Serialize(m_index, "Index")
             || !serializer.Serialize(m_timeMs, "TimeMs")
             || !serializer.Serialize(m_frequency, "Frequency")
             || !serializer.Serialize(m_blendFactor, "BlendFactor")
             || !serializer.Serialize(m_forwardVector, "ForwardVector")
             || !serializer.Serialize(m_reverseVector, "ReverseVector")
             || !serializer.Serialize(m_name, "Name"))
            {
                return false;
            }

            return true;
        }
    };

    struct DeltaDataContainer
    {
        AZStd::string m_containerName;
        AZStd::array<DeltaDataElement, 32> m_container;

        // This logic is modeled after NetworkInputArray serialization in the Multiplayer Gem
        bool Serialize(AzNetworking::ISerializer& serializer)
        {
            // Always serialize the full first element
            if(!m_container[0].Serialize(serializer))
            {
                return false;
            }

            for (uint32_t i = 1; i < m_container.size(); ++i)
            {
                if (serializer.GetSerializerMode() == AzNetworking::SerializerMode::WriteToObject)
                {
                    AzNetworking::SerializerDelta deltaSerializer;
                    // Read out the delta
                    if (!deltaSerializer.Serialize(serializer))
                    {
                        return false;
                    }

                    // Start with previous value
                    m_container[i] = m_container[i - 1];
                    // Then apply delta
                    AzNetworking::DeltaSerializerApply applySerializer(deltaSerializer);
                    if (!applySerializer.ApplyDelta(m_container[i]))
                    {
                        return false;
                    }
                }
                else
                {
                    AzNetworking::SerializerDelta deltaSerializer;
                    // Create the delta
                    AzNetworking::DeltaSerializerCreate createSerializer(deltaSerializer);
                    if (!createSerializer.CreateDelta(m_container[i - 1], m_container[i]))
                    {
                        return false;
                    }

                    // Then write out the delta
                    if (!deltaSerializer.Serialize(serializer))
                    {
                        return false;
                    }
                }
            }

            return true;
        }

        // This logic is modeled after NetworkInputArray serialization in the Multiplayer Gem
        bool SerializeNoDelta(AzNetworking::ISerializer& serializer)
        {
            for (uint32_t i = 0; i < m_container.size(); ++i)
            {
                if(!m_container[i].Serialize(serializer))
                {
                    return false;
                }
            }

            return true;
        }
    };

    class DeltaSerializerTests
        : public UnitTest::LeakDetectionFixture
    {
    };

    static constexpr float BLEND_FACTOR_SCALE = 1.1f;
    static constexpr uint32_t TIME_SCALE = 10;

    DeltaDataContainer TestDeltaContainer()
    {
        DeltaDataContainer testContainer;
        AZStd::vector<int> forwardVector, reverseVector;
        forwardVector.resize(testContainer.m_container.size());
        reverseVector.resize(testContainer.m_container.size());

        testContainer.m_containerName = "TestContainer";
        for (uint8_t i = 0; i < testContainer.m_container.size(); ++i)
        {
            testContainer.m_container[i].m_packetId = AzNetworking::PacketId(i);
            testContainer.m_container[i].m_id = i;
            testContainer.m_container[i].m_bitfield = i;
            testContainer.m_container[i].m_subId = i;
            testContainer.m_container[i].m_sequence = i;
            testContainer.m_container[i].m_charKey = i;
            testContainer.m_container[i].m_offset = i;
            testContainer.m_container[i].m_index = i;
            testContainer.m_container[i].m_frequency = i;
            testContainer.m_container[i].m_timeMs = AZ::TimeMs(i * TIME_SCALE);
            testContainer.m_container[i].m_blendFactor = BLEND_FACTOR_SCALE * i;
            forwardVector[i] = i;
            testContainer.m_container[i].m_forwardVector = forwardVector;
            reverseVector[testContainer.m_container.size() - i - 1] = i;
            testContainer.m_container[i].m_reverseVector = reverseVector;
        }

        return testContainer;
    }

    template<class Container>
    struct DeltaValues
    {
        Container m_values;

        bool Serialize(AzNetworking::ISerializer& serializer)
        {
            return serializer.Serialize(m_values, "Values");
        }
    };

    template<class Container>
    static void CheckContainerDelta(DeltaValues<Container> base, DeltaValues<Container> current)
    {
        AzNetworking::SerializerDelta delta;
        AzNetworking::DeltaSerializerCreate create(delta);
        ASSERT_TRUE(create.CreateDelta(base, current));

        AzNetworking::DeltaSerializerApply apply(delta);
        ASSERT_TRUE(apply.ApplyDelta(base));
        EXPECT_EQ(base.m_values, current.m_values);
    }

    TEST_F(DeltaSerializerTests, SameSizeSequencesPreserveUnchangedElements)
    {
        CheckContainerDelta<AZStd::fixed_vector<int, 3>>({{1, 2, 3}}, {{1, 4, 3}});
        CheckContainerDelta<AZStd::list<int>>({{1, 2, 3}}, {{1, 4, 3}});
    }

    TEST_F(DeltaSerializerTests, OrderedMapsPreserveUnchangedKeysAndValues)
    {
        using Map = AZStd::map<int, int>;
        using Multimap = AZStd::multimap<int, int>;
        CheckContainerDelta<Multimap>({{{7, 11}}}, {{{7, 11}}});
        CheckContainerDelta<Multimap>({{{7, 11}, {7, 12}, {9, 13}}}, {{{7, 11}, {7, 15}, {9, 13}}});
        // The first new key is still present in the baseline. Its old value belongs to the second entry.
        CheckContainerDelta<Map>({{{7, 11}, {9, 12}}}, {{{9, 11}, {10, 12}}});
    }

    TEST_F(DeltaSerializerTests, OrderedSetsPreserveUnchangedKeys)
    {
        CheckContainerDelta<AZStd::set<int>>({{1, 2, 3}}, {{1, 2, 4}});
        CheckContainerDelta<AZStd::multiset<int>>({{1, 2, 3}}, {{1, 2, 2}});
    }

    TEST_F(DeltaSerializerTests, EmptyOrderedContainersPreserveWireSize)
    {
        auto serializedSize = [](auto container)
        {
            AZStd::array<uint8_t, 16> buffer;
            AzNetworking::NetworkInputSerializer input(buffer.data(), aznumeric_cast<uint32_t>(buffer.size()));
            AzNetworking::ISerializer& serializer = input;
            EXPECT_TRUE(serializer.Serialize(container, "Values"));
            return input.GetSize();
        };

        using Multimap = AZStd::multimap<int, int>;
        EXPECT_EQ(serializedSize(AZStd::map<int, int>{}), sizeof(uint32_t));
        EXPECT_EQ(serializedSize(Multimap{}), sizeof(Multimap::size_type));
        EXPECT_EQ(serializedSize(AZStd::set<int>{}), sizeof(uint32_t));
        EXPECT_EQ(serializedSize(AZStd::multiset<int>{}), sizeof(uint32_t));
    }

    TEST_F(DeltaSerializerTests, FullSnapshotReplacesExistingOrderedEntries)
    {
        using State = DeltaValues<AZStd::multimap<int, int>>;
        State current{{{7, 11}, {7, 12}}};
        State output{{{1, 2}, {3, 4}}};
        AZStd::array<uint8_t, 64> buffer;
        AzNetworking::NetworkInputSerializer input(buffer.data(), aznumeric_cast<uint32_t>(buffer.size()));
        ASSERT_TRUE(current.Serialize(input));
        AzNetworking::NetworkOutputSerializer reader(buffer.data(), input.GetSize());
        ASSERT_TRUE(output.Serialize(reader));
        EXPECT_EQ(output.m_values, current.m_values);
    }

    TEST_F(DeltaSerializerTests, ShorterBaselineRejectsUnconsumedDirtyBits)
    {
        using State = DeltaValues<AZStd::fixed_vector<int, 3>>;
        State base{{1, 2, 3}};
        State current{{1, 4, 3}};
        State output{{1, 2}};
        AzNetworking::SerializerDelta delta;
        AzNetworking::DeltaSerializerCreate create(delta);
        ASSERT_TRUE(create.CreateDelta(base, current));
        AzNetworking::DeltaSerializerApply apply(delta);
        EXPECT_FALSE(apply.ApplyDelta(output));
    }

    TEST_F(DeltaSerializerTests, TrailingPayloadBytesRejectTheDelta)
    {
        using State = DeltaValues<AZStd::fixed_vector<int, 1>>;
        State base{{1}};
        State current{{2}};
        AzNetworking::SerializerDelta delta;
        AzNetworking::DeltaSerializerCreate create(delta);
        ASSERT_TRUE(create.CreateDelta(base, current));
        delta.SetBufferSize(delta.GetBufferSize() + 1);
        AzNetworking::DeltaSerializerApply apply(delta);
        EXPECT_FALSE(apply.ApplyDelta(base));
    }

    TEST_F(DeltaSerializerTests, FailedDeltaCreationClearsPartialOutput)
    {
        struct State
        {
            uint32_t m_version = 0;
            AZStd::vector<uint8_t> m_data;

            bool Serialize(AzNetworking::ISerializer& serializer)
            {
                uint32_t size = aznumeric_cast<uint32_t>(m_data.size());
                return serializer.Serialize(m_version, "Version")
                    && serializer.SerializeBytes(m_data.data(), size, false, size, "Data");
            }
        };

        AzNetworking::SerializerDelta delta;
        const uint32_t size = delta.GetBufferCapacity();
        State base{1, AZStd::vector<uint8_t>(size, 1)};
        State current{2, AZStd::vector<uint8_t>(size, 2)};
        AzNetworking::DeltaSerializerCreate create(delta);
        EXPECT_FALSE(create.CreateDelta(base, current));
        EXPECT_EQ(delta.GetNumDirtyBits(), 0);
        EXPECT_EQ(delta.GetBufferSize(), 0);
    }

    TEST_F(DeltaSerializerTests, ChangedSequenceLengthRejectsTheDelta)
    {
        struct State
        {
            AZStd::vector<int> m_values;
            bool m_enabled = true;

            bool Serialize(AzNetworking::ISerializer& serializer)
            {
                return serializer.Serialize(m_values, "Values") && serializer.Serialize(m_enabled, "Enabled");
            }
        };

        State shorter{{1}};
        State longer{{1, 2}};
        AzNetworking::SerializerDelta delta;
        AzNetworking::DeltaSerializerCreate grow(delta);
        EXPECT_FALSE(grow.CreateDelta(shorter, longer));
        EXPECT_EQ(delta.GetNumDirtyBits(), 0);
        AzNetworking::DeltaSerializerCreate shrink(delta);
        EXPECT_FALSE(shrink.CreateDelta(longer, shorter));
        EXPECT_EQ(delta.GetNumDirtyBits(), 0);
    }

    TEST_F(DeltaSerializerTests, DeltaArray)
    {
        DeltaDataContainer inContainer = TestDeltaContainer();
        AZStd::array<uint8_t, 4096> buffer;
        AzNetworking::NetworkInputSerializer inSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));

        // Always serialize the full first element
        EXPECT_TRUE(inContainer.Serialize(inSerializer));

        DeltaDataContainer outContainer;
        AzNetworking::NetworkOutputSerializer outSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));

        EXPECT_TRUE(outContainer.Serialize(outSerializer));

        for (uint32_t i = 0; i < outContainer.m_container.size(); ++i)
        {
            EXPECT_EQ(inContainer.m_container[i].m_isValid, outContainer.m_container[i].m_isValid);
            EXPECT_EQ(inContainer.m_container[i].m_blendFactor, outContainer.m_container[i].m_blendFactor);
            EXPECT_EQ(inContainer.m_container[i].m_id, outContainer.m_container[i].m_id);
            EXPECT_EQ(inContainer.m_container[i].m_subId, outContainer.m_container[i].m_subId);
            EXPECT_EQ(inContainer.m_container[i].m_sequence, outContainer.m_container[i].m_sequence);
            EXPECT_EQ(inContainer.m_container[i].m_offset, outContainer.m_container[i].m_offset);
            EXPECT_EQ(inContainer.m_container[i].m_bitfield, outContainer.m_container[i].m_bitfield);
            EXPECT_EQ(inContainer.m_container[i].m_charKey, outContainer.m_container[i].m_charKey);
            EXPECT_EQ(inContainer.m_container[i].m_index, outContainer.m_container[i].m_index);
            EXPECT_EQ(inContainer.m_container[i].m_frequency, outContainer.m_container[i].m_frequency);
            EXPECT_EQ(inContainer.m_container[i].m_packetId, outContainer.m_container[i].m_packetId);
            EXPECT_EQ(inContainer.m_container[i].m_timeMs, outContainer.m_container[i].m_timeMs);
            EXPECT_EQ(inContainer.m_container[i].m_forwardVector, outContainer.m_container[i].m_forwardVector);
            EXPECT_EQ(inContainer.m_container[i].m_reverseVector, outContainer.m_container[i].m_reverseVector);
            EXPECT_EQ(inContainer.m_container[i].m_name, outContainer.m_container[i].m_name);
        }
    }

    TEST_F(DeltaSerializerTests, DeltaSerializerCreateUnused)
    {
        // Every function here should return a constant value regardless of inputs
        AzNetworking::SerializerDelta deltaSerializer;
        AzNetworking::DeltaSerializerCreate createSerializer(deltaSerializer);

        EXPECT_EQ(createSerializer.GetCapacity(), 0);
        EXPECT_EQ(createSerializer.GetSize(), 0);
        EXPECT_EQ(createSerializer.GetBuffer(), nullptr);
        EXPECT_EQ(createSerializer.GetSerializerMode(), AzNetworking::SerializerMode::ReadFromObject);

        createSerializer.ClearTrackedChangesFlag(); //NO-OP
        EXPECT_FALSE(createSerializer.GetTrackedChangesFlag());
        EXPECT_TRUE(createSerializer.BeginObject("CreateSerializer"));
        EXPECT_TRUE(createSerializer.EndObject("CreateSerializer"));
    }

    TEST_F(DeltaSerializerTests, DeltaArraySize)
    {
        DeltaDataContainer deltaContainer = TestDeltaContainer();
        DeltaDataContainer noDeltaContainer = TestDeltaContainer();

        AZStd::array<uint8_t, 4096> deltaBuffer;
        AzNetworking::NetworkInputSerializer deltaSerializer(deltaBuffer.data(), static_cast<uint32_t>(deltaBuffer.size()));
        AZStd::array<uint8_t, 4096> noDeltaBuffer;
        AzNetworking::NetworkInputSerializer noDeltaSerializer(noDeltaBuffer.data(), static_cast<uint32_t>(noDeltaBuffer.size()));

        EXPECT_TRUE(deltaContainer.Serialize(deltaSerializer));
        EXPECT_FALSE(noDeltaContainer.SerializeNoDelta(noDeltaSerializer)); // Should run out of space
        EXPECT_EQ(noDeltaSerializer.GetCapacity(), noDeltaSerializer.GetSize()); // Verify that the serializer filled up
        EXPECT_FALSE(noDeltaSerializer.IsValid()); // and that it is no longer valid due to lack of space
    }

    TEST_F(DeltaSerializerTests, DeltaSerializerApplyUnused)
    {
        // Every function here should return a constant value regardless of inputs
        AzNetworking::SerializerDelta deltaSerializer;
        AzNetworking::DeltaSerializerApply applySerializer(deltaSerializer);

        EXPECT_EQ(applySerializer.GetCapacity(), 0);
        EXPECT_EQ(applySerializer.GetSize(), 0);
        EXPECT_EQ(applySerializer.GetBuffer(), nullptr);
        EXPECT_EQ(applySerializer.GetSerializerMode(), AzNetworking::SerializerMode::WriteToObject);

        applySerializer.ClearTrackedChangesFlag(); //NO-OP
        EXPECT_FALSE(applySerializer.GetTrackedChangesFlag());
        EXPECT_TRUE(applySerializer.BeginObject("CreateSerializer"));
        EXPECT_TRUE(applySerializer.EndObject("CreateSerializer"));
    }
}
