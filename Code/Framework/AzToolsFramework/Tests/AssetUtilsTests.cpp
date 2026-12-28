/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Settings/SettingsRegistryImpl.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzToolsFramework/Asset/AssetUtils.h>

namespace UnitTest
{
    using namespace AzToolsFramework;

    // Boilerplate leak detecting fixture setup + a settings registry.
    class AssetUtilsSourceImageTest : public LeakDetectionFixture
    {
    protected:
        void SetUp() override
        {
            LeakDetectionFixture::SetUp();

            m_previousRegistry = AZ::SettingsRegistry::Get();
            if (m_previousRegistry)
            {
                AZ::SettingsRegistry::Unregister(m_previousRegistry);
            }
            m_registry = AZStd::make_unique<AZ::SettingsRegistryImpl>();
            AZ::SettingsRegistry::Register(m_registry.get());
        }

        void TearDown() override
        {
            AZ::SettingsRegistry::Unregister(m_registry.get());
            m_registry.reset();
            if (m_previousRegistry)
            {
                AZ::SettingsRegistry::Register(m_previousRegistry);
            }

            LeakDetectionFixture::TearDown();
        }

        void MergeExtensions(AZStd::string_view json)
        {
            ASSERT_TRUE(m_registry->MergeSettings(
                json, AZ::SettingsRegistryInterface::Format::JsonMergePatch, AssetUtils::SupportedSourceImageExtensionsKey));
        }

        AZStd::unique_ptr<AZ::SettingsRegistryImpl> m_registry;
        AZ::SettingsRegistryInterface* m_previousRegistry = nullptr;
    };

    TEST_F(AssetUtilsSourceImageTest, GetSupportedSourceImageExtensions_CombinesMergedLists)
    {
        MergeExtensions(R"({ "png": "Portable Network Graphics", "tif": "Tagged Image File Format" })");
        MergeExtensions(R"({ "PSD": "Photoshop Document" })");

        EXPECT_THAT(AssetUtils::GetSupportedSourceImageExtensions(), ::testing::UnorderedElementsAre("png", "tif", "psd"));
    }

    TEST_F(AssetUtilsSourceImageTest, IsSupportedSourceImageExtension_IgnoresCaseAndLeadingDot)
    {
        MergeExtensions(R"({ "png": "Portable Network Graphics", "tif": "Tagged Image File Format" })");

        EXPECT_TRUE(AssetUtils::IsSupportedSourceImageExtension("png"));
        EXPECT_TRUE(AssetUtils::IsSupportedSourceImageExtension("TIF"));
        EXPECT_TRUE(AssetUtils::IsSupportedSourceImageExtension(".png"));
        EXPECT_FALSE(AssetUtils::IsSupportedSourceImageExtension("tiff"));
        EXPECT_FALSE(AssetUtils::IsSupportedSourceImageExtension(""));
        EXPECT_FALSE(AssetUtils::IsSupportedSourceImageExtension("."));
    }

    TEST_F(AssetUtilsSourceImageTest, EmptyRegistry_NothingSupported)
    {
        EXPECT_TRUE(AssetUtils::GetSupportedSourceImageExtensions().empty());
        EXPECT_FALSE(AssetUtils::IsSupportedSourceImageExtension("png"));
    }
} // namespace UnitTest
