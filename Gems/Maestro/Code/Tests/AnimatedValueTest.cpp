/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>
#include <Maestro/Bus/SequenceComponentBus.h>

namespace Maestro
{
    using AnimatedStringValue = SequenceComponentRequests::AnimatedStringValue;

    namespace
    {
        constexpr const char* FirstAssetIdString = "{6C8A6E4E-6A54-4F4B-9A5B-2E0C4A0D2C11}:1";
        constexpr const char* SecondAssetIdString = "{0F1E2D3C-4B5A-4978-8695-A4B3C2D1E0F1}:2";
    } // namespace

    // Each AnimatedStringValue converts its own string to an asset id.
    TEST(AnimatedStringValueTest, GetAssetIdValue_TwoValues_EachReturnsItsOwnAssetId)
    {
        const AnimatedStringValue first(FirstAssetIdString);
        const AnimatedStringValue second(SecondAssetIdString);

        EXPECT_EQ(first.GetAssetIdValue(), AZ::Data::AssetId::CreateString(FirstAssetIdString));
        EXPECT_EQ(second.GetAssetIdValue(), AZ::Data::AssetId::CreateString(SecondAssetIdString));
        EXPECT_NE(first.GetAssetIdValue(), second.GetAssetIdValue());
    }

    // The asset id follows the string when the value changes.
    TEST(AnimatedStringValueTest, GetAssetIdValue_AfterSetValue_ReturnsTheNewAssetId)
    {
        AnimatedStringValue value(FirstAssetIdString);
        EXPECT_EQ(value.GetAssetIdValue(), AZ::Data::AssetId::CreateString(FirstAssetIdString));

        value.SetValue(AZStd::string(SecondAssetIdString));
        EXPECT_EQ(value.GetAssetIdValue(), AZ::Data::AssetId::CreateString(SecondAssetIdString));
    }

    // A string that is not an asset id gives the invalid asset id, as AssetId::CreateString does.
    TEST(AnimatedStringValueTest, GetAssetIdValue_NotAnAssetId_ReturnsInvalidAssetId)
    {
        const AnimatedStringValue value(AZStd::string("not an asset id"));
        EXPECT_FALSE(value.GetAssetIdValue().IsValid());
    }

    // An asset id stored through SetValue reads back as the same asset id.
    TEST(AnimatedStringValueTest, GetAssetIdValue_AfterSetAssetId_ReturnsTheSameAssetId)
    {
        const AZ::Data::AssetId assetId(AZ::Uuid::CreateString("{6C8A6E4E-6A54-4F4B-9A5B-2E0C4A0D2C11}"), 26);
        AnimatedStringValue value;
        value.SetValue(assetId);
        EXPECT_EQ(value.GetAssetIdValue(), assetId);
    }
} // namespace Maestro
