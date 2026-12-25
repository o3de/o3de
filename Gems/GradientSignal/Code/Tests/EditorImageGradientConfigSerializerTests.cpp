/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/JSON/document.h>
#include <AzCore/Serialization/Json/JsonSerialization.h>
#include <AzCore/Serialization/Json/RegistrationContext.h>

#include <AzTest/AzTest.h>

#include <Editor/EditorImageGradientComponent.h>

#include <GradientSignal/Components/ImageGradientComponent.h>

#include <Tests/GradientSignalTestFixtures.h>

namespace UnitTest
{
    struct EditorImageGradientConfigSerializerTests
        : public GradientSignalTest
    {
    protected:
        void SetUp() override
        {
            GradientSignalTest::SetUp();

            AZ::ComponentApplicationBus::BroadcastResult(m_jsonContext, &AZ::ComponentApplicationRequests::GetJsonRegistrationContext);
            ASSERT_NE(m_jsonContext, nullptr);
            GradientSignal::EditorImageGradientComponent::Reflect(m_jsonContext);
        }

        void TearDown() override
        {
            if (m_jsonContext)
            {
                m_jsonContext->EnableRemoveReflection();
                GradientSignal::EditorImageGradientComponent::Reflect(m_jsonContext);
                m_jsonContext->DisableRemoveReflection();
            }

            GradientSignalTest::TearDown();
        }

        void LoadConfig(GradientSignal::ImageGradientConfig& config, const char* json)
        {
            rapidjson::Document document;
            document.Parse(json);
            ASSERT_FALSE(document.HasParseError());

            AZ::JsonDeserializerSettings settings;
            settings.m_registrationContext = m_jsonContext;
            AZ::ComponentApplicationBus::BroadcastResult(
                settings.m_serializeContext, &AZ::ComponentApplicationRequests::GetSerializeContext);

            const auto result = AZ::JsonSerialization::Load(config, document, settings);
            EXPECT_NE(result.GetProcessing(), AZ::JsonSerializationResult::Processing::Halted);
        }

        AZ::JsonRegistrationContext* m_jsonContext = nullptr;
    };

    // Version 1 data referred to a ".gradimage" product. The streaming image comes from the same source file, so the
    // upgraded asset keeps the source's guid and only changes the sub id. It must not depend on the asset hint or catalog.
    TEST_F(EditorImageGradientConfigSerializerTests, Version1ImageAsset_IsUpgradedToStreamingImageFromSameSource)
    {
        // Upgrading also starts loading the image, which reports an error because this test has no asset catalog.
        GradientSignal::ImageGradientConfig config;
        AZ_TEST_START_TRACE_SUPPRESSION;
        LoadConfig(config, R"({
            "ImageAsset": {
                "assetId": { "guid": "{2C8BF1AC-2BD5-5A5E-9A4A-6E3C6E0B1F11}", "subId": 2 },
                "assetHint": "gradients/my_test_image.gradimage"
            },
            "TilingX": 2.0,
            "TilingY": 3.0
        })");
        AZ_TEST_STOP_TRACE_SUPPRESSION_NO_COUNT;

        const AZ::Data::AssetId expectedId(
            AZ::Uuid("{2C8BF1AC-2BD5-5A5E-9A4A-6E3C6E0B1F11}"), AZ::RPI::StreamingImageAsset::GetImageAssetSubId());
        EXPECT_EQ(config.m_imageAsset.GetId(), expectedId);
        EXPECT_EQ(config.m_tiling, AZ::Vector2(2.0f, 3.0f));
    }

    TEST_F(EditorImageGradientConfigSerializerTests, Version1WithoutAnImage_LeavesImageEmpty)
    {
        GradientSignal::ImageGradientConfig config;
        LoadConfig(config, R"({
            "ImageAsset": {
                "assetId": { "guid": "{00000000-0000-0000-0000-000000000000}" }
            }
        })");

        EXPECT_FALSE(config.m_imageAsset.GetId().IsValid());
    }

    TEST_F(EditorImageGradientConfigSerializerTests, CurrentVersion_IsLoadedUnchanged)
    {
        GradientSignal::ImageGradientConfig config;
        LoadConfig(config, R"({
            "StreamingImageAsset": {
                "assetId": { "guid": "{2C8BF1AC-2BD5-5A5E-9A4A-6E3C6E0B1F11}", "subId": 1234 }
            },
            "Tiling": [ 4.0, 5.0 ]
        })");

        EXPECT_EQ(config.m_imageAsset.GetId(), AZ::Data::AssetId(AZ::Uuid("{2C8BF1AC-2BD5-5A5E-9A4A-6E3C6E0B1F11}"), 1234));
        EXPECT_EQ(config.m_tiling, AZ::Vector2(4.0f, 5.0f));
    }
} // namespace UnitTest
