/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AssetBuilderSDK/AssetBuilderSDK.h>
#include <Atom/RHI.Edit/Utils.h>
#include <AzCore/Utils/Utils.h>
#include <AzFramework/Application/Application.h>
#include <AzTest/AzTest.h>
#include <AzTest/Utils.h>
#include <RHI.Builders/ShaderPlatformInterface.h>
#include <Vulkan_Traits_Platform.h>

namespace AZ::Vulkan
{
    TEST(ShaderPlatformInterfaceTests, AndroidDepthHintOnlyChangesStorageTextures)
    {
        AzFramework::Application application;
        AZ::Test::ScopedAutoTempDirectory temp;
        const IO::Path path = temp.Resolve("images.hlsl");
        ASSERT_TRUE(AZ::Utils::WriteFile(R"(
            [[vk::constant_id(3)]] const int level = 0;
            Texture2D<float> source;
            RWTexture1D<float> one;
            RWTexture2D<float> two;
            RWTexture3D<float> three;
            RWBuffer<float> bufferOut;
            [numthreads(1,1,1)] void Main(uint3 id : SV_DispatchThreadID)
            {
                float x = source.Load(int3(id.xy, level));
                one[id.x] = x;
                two[id.xy] = x;
                three[id] = x;
                bufferOut[id.x] = x;
            }
        )", path.Native()));

        ShaderPlatformInterface builder(0);
        const ShaderPlatformInterface::ShaderCompileContext context = {
            .m_generatedHlslPath = path,
            .m_compilerInputPath = path,
            .m_sourceDigest = {},
        };
        const IO::Path folder(path.ParentPath());
        constexpr auto stage = RHI::ShaderHardwareStage::Compute;
        const auto listingName = context.GetStageProductStem(RHI::GetDxcTargetProfile(stage), "Main") + ".spirv.txt";
        RHI::ShaderBuildArguments arguments;
        arguments.m_generateDebugInfo = true;
        for (const char* optimization : { "-Od", "-O3" })
        {
            arguments.m_dxcArguments = { "-HV", "2018", "-fvk-b-shift", "5", "5", optimization };
            for (const char* target : { "pc", "android" })
            {
                AssetBuilderSDK::PlatformInfo platform;
                platform.m_identifier = target;
                ShaderPlatformInterface::StageDescriptor output;
                ASSERT_TRUE(builder.CompilePlatformInternal(platform, context, "Main", stage, folder, output, arguments, true));
                ASSERT_FALSE(output.m_byteCode.empty());
                const auto file = output.m_byProducts.m_files.find(listingName);
                ASSERT_NE(file, output.m_byProducts.m_files.end());
                auto listing = AZ::Utils::ReadFile(file->second);
                ASSERT_TRUE(listing);
                const auto& text = listing.GetValue();
                EXPECT_NE(AZStd::string::npos, text.find(" SpecId 3"));
                EXPECT_NE(AZStd::string::npos, text.find(" 2D 2 0 0 1 "));
                EXPECT_NE(AZStd::string::npos, text.find(" Buffer 2 0 0 2 "));

                if (platform.m_identifier == "android")
                {
                    EXPECT_NE(AZStd::string::npos, text.find(" 1D 0 0 0 2 "));
                    EXPECT_NE(AZStd::string::npos, text.find(" 2D 0 0 0 2 "));
                    EXPECT_NE(AZStd::string::npos, text.find(" 3D 0 0 0 2 "));
                    continue;
                }

                EXPECT_NE(AZStd::string::npos, text.find(" 1D 2 0 0 2 "));
                EXPECT_NE(AZStd::string::npos, text.find(" 2D 2 0 0 2 "));
                EXPECT_NE(AZStd::string::npos, text.find(" 3D 2 0 0 2 "));
            }
        }
    }
}

AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);
