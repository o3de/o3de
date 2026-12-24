/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Serialization/Json/JsonUtils.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/std/string/string.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>
#include <AzCore/Symbol/Symbol.h>
#include <AzCore/Symbol/SymbolJsonSerializer.h>

#include <Tests/Serialization/Json/BaseJsonSerializerFixture.h>

namespace JsonSerializationTests
{
    class SymbolJsonSerializerTests
        : public BaseJsonSerializerFixture
    {
    public:
        using SymbolMap = AZStd::unordered_map<AZ::Symbol, int>;

        void RegisterAdditional(
            AZStd::unique_ptr<AZ::SerializeContext>& context) override
        {
            AZ::Symbol::Reflect(context.get());
            context->RegisterGenericType<SymbolMap>();
        }

        void RegisterAdditional(
            AZStd::unique_ptr<AZ::JsonRegistrationContext>& context) override
        {
            AZ::Symbol::Reflect(context.get());
        }

        void SetUp() override
        {
            BaseJsonSerializerFixture::SetUp();
            m_serializer = AZStd::make_unique<AZ::SymbolJsonSerializer>();
        }

        void TearDown() override
        {
            m_serializer.reset();
            BaseJsonSerializerFixture::TearDown();
        }

        AZStd::unique_ptr<AZ::SymbolJsonSerializer> m_serializer;
    };

    TEST_F(SymbolJsonSerializerTests, StringRoundTrips)
    {
        const AZ::Symbol input{AZStd::string_view{"JsonSymbol"}};
        rapidjson::Value jsonValue;

        const auto storeResult = m_serializer->Store(jsonValue, &input, nullptr, azrtti_typeid<AZ::Symbol>(), *m_jsonSerializationContext);
        ASSERT_EQ(storeResult.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Success);
        ASSERT_TRUE(jsonValue.IsString());

        AZ::Symbol output;
        const auto loadResult = m_serializer->Load(&output, azrtti_typeid<AZ::Symbol>(), jsonValue, *m_jsonDeserializationContext);
        EXPECT_EQ(loadResult.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Success);
        EXPECT_EQ(output, input);
    }

    TEST_F(SymbolJsonSerializerTests, EmptyStringLoadsEmptySymbol)
    {
        rapidjson::Value jsonValue;
        jsonValue.SetString("", 0);
        AZ::Symbol output{AZStd::string_view{"Existing"}};

        const auto result = m_serializer->Load(&output, azrtti_typeid<AZ::Symbol>(), jsonValue, *m_jsonDeserializationContext);
        EXPECT_EQ(result.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Success);
        EXPECT_TRUE(output.IsEmpty());
    }

    TEST_F(SymbolJsonSerializerTests, ValidValueAbovePolicyIsUnavailableAndPreservesDestination)
    {
        if constexpr (AZ::Internal::SymbolValueSizeLimit != 0)
        {
            const AZStd::string value(AZ::Internal::SymbolValueSizeLimit + 1, 'j');
            rapidjson::Value jsonValue;
            jsonValue.SetString(value.data(), static_cast<rapidjson::SizeType>(value.size()));
            const AZ::Symbol original{"JsonPolicyOriginal"};
            AZ::Symbol output = original;
            const auto result = m_serializer->Load(&output, azrtti_typeid<AZ::Symbol>(), jsonValue, *m_jsonDeserializationContext);
            EXPECT_EQ(result.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Unavailable);
            EXPECT_EQ(output, original);
            EXPECT_FALSE(AZ::Symbol::Find(value));
        }
    }

    TEST_F(SymbolJsonSerializerTests, RawLengthAwareValueBypassesObjectStreamTextCodec)
    {
        AZStd::string rawValue(16384, '%');
        rawValue.push_back('\x01');
        rawValue.append("\xEF\xBF\xBE", 3);
        rawValue.append("\xEF\xBF\xBF", 3);
        const AZ::Symbol input{rawValue};
        rapidjson::Value jsonValue;

        const auto storeResult = m_serializer->Store(jsonValue, &input, nullptr, azrtti_typeid<AZ::Symbol>(), *m_jsonSerializationContext);
        ASSERT_EQ(storeResult.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Success);
        ASSERT_TRUE(jsonValue.IsString());
        const AZStd::string_view storedValue{jsonValue.GetString(), jsonValue.GetStringLength()};
        EXPECT_EQ(storedValue, rawValue);

        AZ::Symbol output;
        const auto loadResult = m_serializer->Load(&output, azrtti_typeid<AZ::Symbol>(), jsonValue, *m_jsonDeserializationContext);
        EXPECT_EQ(loadResult.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Success);
        EXPECT_EQ(output, input);
    }

    TEST_F(SymbolJsonSerializerTests, InvalidInputsPreserveDestination)
    {
        const AZ::Symbol existing{AZStd::string_view{"Existing"}};
        rapidjson::Document document;
        rapidjson::Value objectValue{rapidjson::kObjectType};
        rapidjson::Value embeddedNull;
        constexpr char embedded[] = {'a', '\0', 'b'};
        embeddedNull.SetString(embedded, sizeof(embedded), document.GetAllocator());
        rapidjson::Value malformed;
        constexpr char invalidUtf8[] = {static_cast<char>(0xC0), static_cast<char>(0xAF)};
        malformed.SetString(invalidUtf8, sizeof(invalidUtf8), document.GetAllocator());
        AZStd::string longInvalidValue(65536, 'x');
        longInvalidValue.back() = '\0';
        rapidjson::Value longInvalid;
        longInvalid.SetString(longInvalidValue.data(), static_cast<rapidjson::SizeType>(longInvalidValue.size()), document.GetAllocator());

        rapidjson::Value* invalidValues[] = {&objectValue, &embeddedNull, &malformed, &longInvalid};
        for (rapidjson::Value* invalidValue : invalidValues)
        {
            AZ::Symbol output = existing;
            const auto result = m_serializer->Load(&output, azrtti_typeid<AZ::Symbol>(), *invalidValue, *m_jsonDeserializationContext);
            EXPECT_EQ(result.GetResultCode().GetOutcome(), AZ::JsonSerializationResult::Outcomes::Invalid);
            EXPECT_EQ(output, existing);
        }
    }

    TEST_F(SymbolJsonSerializerTests, ReflectedSymbolRoundTripsThroughJsonStream)
    {
        const AZ::Symbol input{"Render/Pass%25"};
        char buffer[256]{};
        AZ::IO::MemoryStream stream(buffer, sizeof(buffer), 0);
        ASSERT_TRUE(
            AZ::JsonSerializationUtils::SaveObjectToStream<AZ::Symbol>(&input, stream, nullptr, m_serializationSettings.get()).IsSuccess());
        stream.Seek(0, AZ::IO::GenericStream::ST_SEEK_BEGIN);
        AZ::Symbol output;
        ASSERT_TRUE(AZ::JsonSerializationUtils::LoadObjectFromStream(output, stream, m_deserializationSettings.get()).IsSuccess());
        EXPECT_EQ(output, input);
    }

    TEST_F(SymbolJsonSerializerTests, ExplicitDefaultPreservesInitializedDestination)
    {
        const AZ::Symbol initial{"preset"};
        AZ::Symbol output = initial;
        const auto result = AZ::JsonSerialization::Load(output, CreateExplicitDefault(), *m_deserializationSettings);
        EXPECT_EQ(result.GetOutcome(), AZ::JsonSerializationResult::Outcomes::DefaultsUsed);
        EXPECT_EQ(output, initial);
    }

    TEST_F(SymbolJsonSerializerTests, OverLimitMapKeyPreservesEarlierEmptySymbolEntry)
    {
        if constexpr (AZ::Internal::SymbolValueSizeLimit != 0)
        {
            const AZStd::string key(AZ::Internal::SymbolValueSizeLimit + 1, 'k');
            rapidjson::Document document(rapidjson::kObjectType);
            document.AddMember("", 7, document.GetAllocator());
            document.AddMember(rapidjson::StringRef(key.c_str()), 9, document.GetAllocator());

            SymbolMap output;
            const AZ::JsonSerializationResult::ResultCode result =
                AZ::JsonSerialization::Load(output, document, *m_deserializationSettings);
            EXPECT_EQ(result.GetProcessing(), AZ::JsonSerializationResult::Processing::PartialAlter);
            EXPECT_EQ(result.GetOutcome(), AZ::JsonSerializationResult::Outcomes::Unavailable);
            ASSERT_EQ(output.size(), 1);
            EXPECT_TRUE(output.begin()->first.IsEmpty());
            EXPECT_EQ(output.begin()->second, 7);
        }
    }

    TEST_F(SymbolJsonSerializerTests, PublicJsonRoundTripPreservesDistinctSymbolKeys)
    {
        const SymbolMap input{{AZ::Symbol{}, 7}, {AZ::Symbol{"{}"}, 8}, {AZ::Symbol{"value%25"}, 9}};
        for (const bool keepDefaults : {false, true})
        {
            m_serializationSettings->m_keepDefaults = keepDefaults;
            rapidjson::Document document;
            const auto stored = AZ::JsonSerialization::Store(document, document.GetAllocator(), input, *m_serializationSettings);
            ASSERT_EQ(stored.GetProcessing(), AZ::JsonSerializationResult::Processing::Completed);
            AZStd::string text;
            ASSERT_TRUE(AZ::JsonSerializationUtils::WriteJsonString(document, text).IsSuccess());
            rapidjson::Document parsed;
            parsed.Parse(text.c_str());
            ASSERT_FALSE(parsed.HasParseError());
            SymbolMap output;
            const auto loaded = AZ::JsonSerialization::Load(output, parsed, *m_deserializationSettings);
            ASSERT_EQ(loaded.GetProcessing(), AZ::JsonSerializationResult::Processing::Completed);
            ASSERT_EQ(output.size(), input.size());
            for (const auto& [key, expectedValue] : input)
            {
                const auto found = output.find(key);
                ASSERT_NE(found, output.end());
                EXPECT_EQ(found->second, expectedValue);
            }
        }
    }
} // namespace JsonSerializationTests
