/*
 * Copyright (c) Contributors to the Open 3D Engine Project. For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <CommonNetworkEntitySetup.h>
#include <MockInterfaces.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/UnitTest/UnitTest.h>
#include <AzNetworking/Serialization/NetworkInputSerializer.h>
#include <AzNetworking/Serialization/NetworkOutputSerializer.h>
#include <AzNetworking/Serialization/StringifySerializer.h>
#include <AzTest/AzTest.h>
#include <Multiplayer/Components/MultiplayerComponent.h>

namespace Multiplayer
{
    using MultiplayerComponentTests = NetworkEntityTests;

    TEST_F(MultiplayerComponentTests, SerializeNetworkPropertyHelperArrayCreatesUniqueEntriesForEachValue)
    {
        constexpr size_t NumTestEntries = 5;

        AzNetworking::StringifySerializer serializer;
        AzNetworking::FixedSizeVectorBitset<NumTestEntries> bitset;
        AZStd::array<int32_t, NumTestEntries> testValues = { 5, 10, 15, 20, 25 };
        NetComponentId componentId = aznumeric_cast<NetComponentId>(0);
        PropertyIndex propertyIndex = aznumeric_cast<PropertyIndex>(0);
        MultiplayerStats stats;

        // Mark all the values as changed so that they get serialized.
        bitset.AddBits(NumTestEntries);
        for (uint32_t index = 0; index < NumTestEntries; index++)
        {
            bitset.SetBit(index, true);
        }

        AzNetworking::FixedSizeBitsetView bitsetView(bitset, 0, NumTestEntries);
        SerializeNetworkPropertyHelperArray(serializer, bitsetView, testValues, componentId, propertyIndex, stats);

        // Each entry in the array should have been serialized to a unique key/value pair.
        auto valueMap = serializer.GetValueMap();
        EXPECT_EQ(valueMap.size(), NumTestEntries);
    }

    TEST_F(MultiplayerComponentTests, SerializeNetworkPropertyHelperVectorCreatesUniqueEntriesForEachValue)
    {
        constexpr size_t NumTestEntries = 5;
        constexpr size_t NumTestEntriesPlusSize = NumTestEntries + 1;

        AzNetworking::StringifySerializer serializer;
        // We need an extra bit for tracking the currently-used size of the fixed_vector.
        AzNetworking::FixedSizeVectorBitset<NumTestEntriesPlusSize> bitset;
        AZStd::fixed_vector<int32_t, NumTestEntries> testValues = { 5, 10, 15, 20, 25 };
        NetComponentId componentId = aznumeric_cast<NetComponentId>(0);
        PropertyIndex propertyIndex = aznumeric_cast<PropertyIndex>(0);
        MultiplayerStats stats;

        // Mark all the values as changed (including "size") so that they get serialized.
        bitset.AddBits(NumTestEntriesPlusSize);
        for (uint32_t index = 0; index < NumTestEntriesPlusSize; index++)
        {
            bitset.SetBit(index, true);
        }

        AzNetworking::FixedSizeBitsetView bitsetView(bitset, 0, NumTestEntriesPlusSize);
        SerializeNetworkPropertyHelperVector(serializer, bitsetView, testValues, componentId, propertyIndex, stats);

        // Each entry in the fixed_vector should have been serialized to a unique key/value pair, along with an extra entry for "Size".
        auto valueMap = serializer.GetValueMap();
        EXPECT_EQ(valueMap.size(), NumTestEntriesPlusSize);
    }

    TEST_F(MultiplayerComponentTests, SerializeNetworkPropertyHelperVectorRejectsSizeAboveCapacity)
    {
        constexpr size_t NumTestEntries = 5;
        constexpr size_t NumTestEntriesPlusSize = NumTestEntries + 1;
        constexpr uint32_t BufferCapacity = 64;

        // Write a size one larger than the fixed_vector can hold, as a hostile peer could
        using SizeType = AZ::SizeType<AZ::RequiredBytesForValue<NumTestEntries>(), false>::Type;
        SizeType hostileSize = aznumeric_cast<SizeType>(NumTestEntries + 1);
        AZStd::vector<uint8_t> buffer(BufferCapacity);
        AzNetworking::NetworkInputSerializer writer(buffer.data(), BufferCapacity);
        AzNetworking::ISerializer& writerSerializer = writer;
        EXPECT_TRUE(writerSerializer.Serialize(hostileSize, "Size"));

        // Only the size bit is dirty, so the size is the only value read
        AzNetworking::FixedSizeVectorBitset<NumTestEntriesPlusSize> bitset;
        bitset.AddBits(NumTestEntriesPlusSize);
        bitset.SetBit(NumTestEntries, true);
        AzNetworking::FixedSizeBitsetView bitsetView(bitset, 0, NumTestEntriesPlusSize);

        AZStd::fixed_vector<int32_t, NumTestEntries> testValues = { 5, 10 };
        NetComponentId componentId = aznumeric_cast<NetComponentId>(0);
        PropertyIndex propertyIndex = aznumeric_cast<PropertyIndex>(0);
        MultiplayerStats stats;
        stats.ReserveComponentStats(componentId, 1, 0);

        AzNetworking::NetworkOutputSerializer reader(buffer.data(), writer.GetSize());
        SerializeNetworkPropertyHelperVector(reader, bitsetView, testValues, componentId, propertyIndex, stats);

        // The oversized count fails the stream instead of resizing the vector
        EXPECT_FALSE(reader.IsValid());
        EXPECT_EQ(testValues.size(), 2u);
    }

    TEST_F(MultiplayerComponentTests, SerializeNetworkPropertyHelperVectorInvalidatesOnElementFailure)
    {
        struct RejectOnRead
        {
            int32_t m_value = 10;

            bool Serialize(AzNetworking::ISerializer& serializer)
            {
                if (serializer.GetSerializerMode() == AzNetworking::SerializerMode::WriteToObject)
                {
                    m_value = -1;
                    return false;
                }
                return true;
            }
        };

        constexpr size_t Capacity = 1;
        AzNetworking::FixedSizeVectorBitset<Capacity + 1> bitset;
        ASSERT_TRUE(bitset.Resize(Capacity + 1));
        bitset.SetBit(0, true);
        AzNetworking::FixedSizeBitsetView bitsetView(bitset, 0, Capacity + 1);

        AZStd::fixed_vector<RejectOnRead, Capacity> values = { RejectOnRead{} };
        NetComponentId componentId = aznumeric_cast<NetComponentId>(0);
        PropertyIndex propertyIndex = aznumeric_cast<PropertyIndex>(0);
        MultiplayerStats stats;

        uint8_t buffer = 0;
        AzNetworking::NetworkOutputSerializer reader(&buffer, 0);
        SerializeNetworkPropertyHelperVector(reader, bitsetView, values, componentId, propertyIndex, stats);

        EXPECT_FALSE(reader.IsValid());
        EXPECT_EQ(values[0].m_value, 10);
    }

    TEST_F(MultiplayerComponentTests, SerializeNetworkPropertyHelperVectorReadsNewElement)
    {
        constexpr size_t Capacity = 5;
        AzNetworking::FixedSizeVectorBitset<Capacity + 1> bitset;
        ASSERT_TRUE(bitset.Resize(Capacity + 1));
        bitset.SetBit(Capacity, true);
        bitset.SetBit(2, true);
        AzNetworking::FixedSizeBitsetView bitsetView(bitset, 0, Capacity + 1);

        uint8_t buffer[16] = {};
        AzNetworking::NetworkInputSerializer writer(buffer, sizeof(buffer));
        AzNetworking::ISerializer& output = writer;
        using SizeType = AZ::SizeType<AZ::RequiredBytesForValue<Capacity>(), false>::Type;
        SizeType newSize = 3;
        int32_t newElement = 42;
        ASSERT_TRUE(output.Serialize(newSize, "Size"));
        ASSERT_TRUE(output.Serialize(newElement, "Element"));

        AZStd::fixed_vector<int32_t, Capacity> values = { 5, 10 };
        NetComponentId componentId = aznumeric_cast<NetComponentId>(0);
        PropertyIndex propertyIndex = aznumeric_cast<PropertyIndex>(0);
        MultiplayerStats stats;
        stats.ReserveComponentStats(componentId, 1, 0);

        AzNetworking::NetworkOutputSerializer reader(buffer, writer.GetSize());
        SerializeNetworkPropertyHelperVector(reader, bitsetView, values, componentId, propertyIndex, stats);

        const AZStd::fixed_vector<int32_t, Capacity> expectedValues = { 5, 10, 42 };
        EXPECT_TRUE(reader.IsValid());
        EXPECT_EQ(values, expectedValues);
    }
} // namespace Multiplayer
