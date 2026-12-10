/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzNetworking/Utilities/QuantizedValues.h>
#include <AzNetworking/Serialization/NetworkInputSerializer.h>
#include <AzNetworking/Serialization/NetworkOutputSerializer.h>
#include <AzCore/std/limits.h>
#include <AzCore/UnitTest/TestTypes.h>

namespace UnitTest
{
    template <uint32_t NUM_ELEMENTS>
    struct ValueFromFloat {};

    template <>
    struct ValueFromFloat<1>
    {
        using ValueType = float;
        static float Construct(float value)
        {
            return value;
        }

        static void CheckEqual(ValueType a, ValueType b)
        {
            EXPECT_FLOAT_EQ(a, b);
        }
    };

    template <>
    struct ValueFromFloat<2>
    {
        using ValueType = AZ::Vector2;
        static AZ::Vector2 Construct(float value)
        {
            return AZ::Vector2(value, value);
        }

        static void CheckEqual(ValueType a, ValueType b)
        {
            EXPECT_TRUE(a.IsClose(b, 0.01f));
        }
    };

    template <>
    struct ValueFromFloat<3>
    {
        using ValueType = AZ::Vector3;
        static AZ::Vector3 Construct(float value)
        {
            return AZ::Vector3(value, value, value);
        }

        static void CheckEqual(ValueType a, ValueType b)
        {
            EXPECT_TRUE(a.IsClose(b, 0.01f));
        }
    };

    template <>
    struct ValueFromFloat<4>
    {
        using ValueType = AZ::Quaternion;
        static AZ::Quaternion Construct(float value)
        {
            return AZ::Quaternion(value, value, value, value);
        }

        static void CheckEqual(ValueType a, ValueType b)
        {
            EXPECT_TRUE(a.IsClose(b, 0.01f));
        }
    };

    template <uint32_t NUM_ELEMENTS, uint32_t NUM_BYTES>
    void TestQuantizedValuesHelper01()
    {
        AzNetworking::QuantizedValues<NUM_ELEMENTS, NUM_BYTES, 0, 1> testIn(ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f)), testOut; // Transmits float values between 0 and 1 using NUM_BYTES

        AZStd::array<uint8_t, 1024> buffer;
        AzNetworking::NetworkInputSerializer  inputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));
        AzNetworking::NetworkOutputSerializer outputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));

        EXPECT_EQ(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f));
        testIn.Serialize(inputSerializer);
        EXPECT_EQ(inputSerializer.GetSize(), NUM_BYTES * NUM_ELEMENTS);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(1.0f);
        EXPECT_EQ(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(1.0f));
        testIn.Serialize(inputSerializer);
        EXPECT_NE(testIn, testOut);
        EXPECT_NE(testIn.GetQuantizedIntegralValues()[0], testOut.GetQuantizedIntegralValues()[0]);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(0.5f);
        EXPECT_EQ(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(0.5f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-1.0f);
        EXPECT_NE(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-1.0f));
        EXPECT_EQ(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(2.0f);
        EXPECT_NE(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(2.0f));
        EXPECT_EQ(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(1.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);
    }

    template <uint32_t NUM_ELEMENTS, uint32_t NUM_BYTES>
    void TestQuantizedValuesHelper11()
    {
        AzNetworking::QuantizedValues<NUM_ELEMENTS, NUM_BYTES, -1, 1> testIn, testOut; // Transmits float values between -1.0 and 1.0 using NUM_BYTES

        AZStd::array<uint8_t, 1024> buffer;
        AzNetworking::NetworkInputSerializer  inputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));
        AzNetworking::NetworkOutputSerializer outputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-1.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-1.0f));
        testIn.Serialize(inputSerializer);
        EXPECT_EQ(inputSerializer.GetSize(), NUM_BYTES * NUM_ELEMENTS);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(1.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(1.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-2.0f);
        EXPECT_NE(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-2.0f));
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-1.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(2.0f);
        EXPECT_NE(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(2.0f));
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(1.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);
    }

    template <uint32_t NUM_ELEMENTS, uint32_t NUM_BYTES>
    void TestQuantizedValuesHelper16k()
    {
        AzNetworking::QuantizedValues<NUM_ELEMENTS, NUM_BYTES, -16384, 16384> testIn, testOut; // Transmits float values between -1.0 and 1.0 using NUM_BYTES

        AZStd::array<uint8_t, 1024> buffer;
        AzNetworking::NetworkInputSerializer  inputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));
        AzNetworking::NetworkOutputSerializer outputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-2000.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-2000.0f));
        testIn.Serialize(inputSerializer);
        EXPECT_EQ(inputSerializer.GetSize(), NUM_BYTES * NUM_ELEMENTS);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(2000.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(2000.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-16385.0f);
        EXPECT_NE(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-16385.0f));
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-16384.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(16385.0f);
        EXPECT_NE(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(16385.0f));
        EXPECT_EQ(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(16384.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);
    }

    template <uint32_t NUM_ELEMENTS, uint32_t NUM_BYTES>
    void TestQuantizedValuesHelper24bitRange()
    {
        // This gives us a hash sensitivity of around 1/128th of a unit, and will detect errors within a range of -16,777,216 to +16,777,216
        static constexpr int32_t FloatHashMinValue = (AZStd::numeric_limits<int>::min() >> 7);
        static constexpr int32_t FloatHashMaxValue = (AZStd::numeric_limits<int>::max() >> 7);

        AzNetworking::QuantizedValues<NUM_ELEMENTS, NUM_BYTES, FloatHashMinValue, FloatHashMaxValue> testIn, testOut;

        AZStd::array<uint8_t, 1024> buffer;
        AzNetworking::NetworkInputSerializer  inputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));
        AzNetworking::NetworkOutputSerializer outputSerializer(buffer.data(), static_cast<uint32_t>(buffer.size()));

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-20000.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-20000.0f));
        testIn.Serialize(inputSerializer);
        EXPECT_EQ(inputSerializer.GetSize(), NUM_BYTES * NUM_ELEMENTS);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(20000.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(20000.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(0.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(-163850.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(-163850.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);

        testIn = ValueFromFloat<NUM_ELEMENTS>::Construct(163850.0f);
        ValueFromFloat<NUM_ELEMENTS>::CheckEqual(static_cast<typename ValueFromFloat<NUM_ELEMENTS>::ValueType>(testIn), ValueFromFloat<NUM_ELEMENTS>::Construct(163850.0f));
        testIn.Serialize(inputSerializer);
        testOut.Serialize(outputSerializer);
        EXPECT_EQ(testIn, testOut);
    }

    // Re-quantization must be stable: a value decoded from the wire and encoded again must give the same integer,
    // otherwise a value that is received and sent on (or corrected and re-sent) moves a step each time. Checked for
    // every integer of the 1- and 2-byte encodings, plus the ends of the range: MIN_VALUE encodes to 0, MAX_VALUE to the
    // maximum, and the maximum decodes to exactly MAX_VALUE. (3 and 4 bytes have more steps than a float resolves
    // across the range, so not every step can be decoded to a distinct float.)
    template <AZStd::size_t NUM_BYTES, int32_t MIN_VALUE, int32_t MAX_VALUE>
    void CheckRequantizationIsStable()
    {
        using Quantized = AzNetworking::QuantizedValues<1, NUM_BYTES, MIN_VALUE, MAX_VALUE>;
        using WireType = typename AZ::SizeType<NUM_BYTES, false>::Type;
        constexpr uint32_t maximum = static_cast<uint32_t>(AzNetworking::MaxSerializeValue<NUM_BYTES>::Value);

        uint32_t unstable = 0;
        uint32_t firstUnstable = 0;
        for (uint32_t k = 0; k <= maximum; ++k)
        {
            AZStd::array<uint8_t, 8> buffer;
            AzNetworking::NetworkInputSerializer writer(buffer.data(), static_cast<uint32_t>(buffer.size()));
            WireType wire = static_cast<WireType>(k);
            // through ISerializer, which declares the default range arguments (as QuantizedValues::Serialize does)
            static_cast<AzNetworking::ISerializer&>(writer).Serialize(wire, "k");

            AzNetworking::NetworkOutputSerializer reader(buffer.data(), static_cast<uint32_t>(buffer.size()));
            Quantized received;
            received.Serialize(reader);
            ASSERT_EQ(k, received.GetQuantizedIntegralValues()[0]);

            const Quantized reencoded(static_cast<float>(received));
            if (reencoded.GetQuantizedIntegralValues()[0] != k && unstable++ == 0)
            {
                firstUnstable = k;
            }
        }
        EXPECT_EQ(0u, unstable) << "first unstable step: " << firstUnstable;

        EXPECT_EQ(0u, Quantized(static_cast<float>(MIN_VALUE)).GetQuantizedIntegralValues()[0]);
        EXPECT_EQ(maximum, Quantized(static_cast<float>(MAX_VALUE)).GetQuantizedIntegralValues()[0]);
        EXPECT_EQ(static_cast<float>(MAX_VALUE), static_cast<float>(Quantized(static_cast<float>(MAX_VALUE))));
    }

    TEST(QuantizedValues, Requantization1Byte_EveryValueIsStable)
    {
        CheckRequantizationIsStable<1, 0, 1>();
        CheckRequantizationIsStable<1, -1, 1>();
        CheckRequantizationIsStable<1, 0, 1000>();
        CheckRequantizationIsStable<1, -1000, 1000>();
        CheckRequantizationIsStable<1, -4096, 4096>();
    }

    TEST(QuantizedValues, Requantization2Bytes_EveryValueIsStable)
    {
        CheckRequantizationIsStable<2, 0, 1>();
        CheckRequantizationIsStable<2, -1, 1>();
        CheckRequantizationIsStable<2, 0, 1000>();
        CheckRequantizationIsStable<2, -1000, 1000>();
        CheckRequantizationIsStable<2, -4096, 4096>();
    }

    TEST(QuantizedValues, Test1Elements1Bytes)
    {
        TestQuantizedValuesHelper01<1, 1>();
        TestQuantizedValuesHelper11<1, 1>();
    }

    TEST(QuantizedValues, Test2Elements1Bytes)
    {
        TestQuantizedValuesHelper01<2, 1>();
        TestQuantizedValuesHelper11<2, 1>();
    }

    TEST(QuantizedValues, Test3Elements1Bytes)
    {
        TestQuantizedValuesHelper01<3, 1>();
        TestQuantizedValuesHelper11<3, 1>();
    }

    TEST(QuantizedValues, Test4Elements1Bytes)
    {
        TestQuantizedValuesHelper01<4, 1>();
        TestQuantizedValuesHelper11<4, 1>();
    }

    TEST(QuantizedValues, Test1Elements2Bytes)
    {
        TestQuantizedValuesHelper01<1, 2>();
        TestQuantizedValuesHelper11<1, 2>();
    }

    TEST(QuantizedValues, Test2Elements2Bytes)
    {
        TestQuantizedValuesHelper01<2, 2>();
        TestQuantizedValuesHelper11<2, 2>();
    }

    TEST(QuantizedValues, Test3Elements2Bytes)
    {
        TestQuantizedValuesHelper01<3, 2>();
        TestQuantizedValuesHelper11<3, 2>();
    }

    TEST(QuantizedValues, Test4Elements2Bytes)
    {
        TestQuantizedValuesHelper01<4, 2>();
        TestQuantizedValuesHelper11<4, 2>();
    }

    TEST(QuantizedValues, Test1Elements3Bytes)
    {
        TestQuantizedValuesHelper01 <1, 3>();
        TestQuantizedValuesHelper11 <1, 3>();
        TestQuantizedValuesHelper16k<1, 3>();
    }

    TEST(QuantizedValues, Test2Elements3Bytes)
    {
        TestQuantizedValuesHelper01 <2, 3>();
        TestQuantizedValuesHelper11 <2, 3>();
        TestQuantizedValuesHelper16k<2, 3>();
    }

    TEST(QuantizedValues, Test3Elements3Bytes)
    {
        TestQuantizedValuesHelper01 <3, 3>();
        TestQuantizedValuesHelper11 <3, 3>();
        TestQuantizedValuesHelper16k<3, 3>();
    }

    TEST(QuantizedValues, Test4Elements3Bytes)
    {
        TestQuantizedValuesHelper01 <4, 3>();
        TestQuantizedValuesHelper11 <4, 3>();
        TestQuantizedValuesHelper16k<4, 3>();
    }

    TEST(QuantizedValues, Test1Elements4Bytes)
    {
        TestQuantizedValuesHelper01 <1, 4>();
        TestQuantizedValuesHelper11 <1, 4>();
        TestQuantizedValuesHelper16k<1, 4>();
    }

    TEST(QuantizedValues, Test2Elements4Bytes)
    {
        TestQuantizedValuesHelper01 <2, 4>();
        TestQuantizedValuesHelper11 <2, 4>();
        TestQuantizedValuesHelper16k<2, 4>();
        TestQuantizedValuesHelper24bitRange<2, 4>();
    }

    TEST(QuantizedValues, Test3Elements4Bytes)
    {
        TestQuantizedValuesHelper01 <3, 4>();
        TestQuantizedValuesHelper11 <3, 4>();
        TestQuantizedValuesHelper16k<3, 4>();
        TestQuantizedValuesHelper24bitRange<3, 4>();
    }

    TEST(QuantizedValues, Test4Elements4Bytes)
    {
        TestQuantizedValuesHelper01 <4, 4>();
        TestQuantizedValuesHelper11 <4, 4>();
        TestQuantizedValuesHelper16k<4, 4>();
        TestQuantizedValuesHelper24bitRange<4, 4>();
    }
}
