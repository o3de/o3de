/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>
#include <AzTest/Utils.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/Utils/Utils.h>
#include <AzCore/std/containers/array.h>
#include <AzFramework/Application/Application.h>
#include <Atom/RHI.Edit/DxcCompiler.h>

namespace AZ::RHI
{
    TEST(DxcCompilerTests, MergedSettingsPreserveArgumentBoundariesAndRepeatedOperands)
    {
        ShaderBuildArguments settings;
        settings.m_dxcArguments = { "-HV 2018", "-DVALUE=1 + 2" };
        ShaderBuildArguments overrides;
        overrides.m_dxcArguments = { "-fvk-b-shift", "5", "5", "-I", R"(C:\shader files\)", R"(-DNAME="a")" };
        settings += overrides;

        const AZStd::vector<AZStd::string> expected = {
            "-HV 2018",
            "-DVALUE=1 + 2",
            "-fvk-b-shift",
            "5",
            "5",
            "-I",
            R"(C:\shader files\)",
            R"(-DNAME="a")",
        };
        EXPECT_EQ(expected, settings.m_dxcArguments);
    }

    TEST(DxcCompilerTests, OnlyPositionOutputIsInvariantEvenWithoutOptimization)
    {
        AzFramework::Application application;
        AZ::Test::ScopedAutoTempDirectory temp;
        const IO::Path path = temp.Resolve("position.hlsl");
        constexpr AZStd::string_view source = R"(
            struct Vertex
            {
                [[vk::ext_decorate_string(5635, "__azsl$precise")]] precise float4 position : SV_Position;
                [[vk::ext_decorate_string(5635, "__azsl$precise")]] precise float4 color : COLOR0;
            };
            Vertex Main(float4 p : POSITION)
            {
                Vertex v;
                v.position = p;
                v.color = p;
                return v;
            }
        )";

        ASSERT_TRUE(AZ::Utils::WriteFile(source, path.Native()));
        for (const char* flag : { "-Od", "-O3" })
        {
            const AZStd::array<AZStd::string, 2> args{ flag, "-fspv-extension=SPV_KHR_16bit_storage" };
            const DxcRequest request = {
                .m_source = path,
                .m_stage = ShaderHardwareStage::Vertex,
                .m_entryPoint = "Main",
                .m_arguments = args,
                .m_target = DxcTarget::Spirv,
                .m_disassemble = true,
            };
            DxcOutput output;
            ASSERT_TRUE(CompileDxc(request, output));
            EXPECT_EQ(AZStd::string::npos, output.m_listing.find("__azsl$precise"));
            EXPECT_EQ(AZStd::string::npos, output.m_listing.find("SPV_GOOGLE_hlsl_functionality1"));
            const size_t position = output.m_listing.find(" Invariant");
            ASSERT_NE(AZStd::string::npos, position);
            EXPECT_EQ(AZStd::string::npos, output.m_listing.find(" Invariant", position + 1));
            const size_t start = output.m_listing.rfind("OpDecorate ", position);
            ASSERT_NE(AZStd::string::npos, start);
            const AZStd::string target = output.m_listing.substr(start, position - start);
            EXPECT_NE(AZStd::string::npos, output.m_listing.find(target + " BuiltIn Position"));
        }
    }

    TEST(DxcCompilerTests, CompilesNonAsciiSourcePathsForBothTargets)
    {
        AzFramework::Application application;
        AZ::Test::ScopedAutoTempDirectory temp;
        const IO::Path path = temp.Resolve("entr\xc3\xa9" "e \xe5\x85\xa5\xe5\x8f\xa3.hlsl");
        ASSERT_TRUE(AZ::Utils::WriteFile("[numthreads(1,1,1)] void Main() {}", path.Native()));
        for (const auto target : { DxcTarget::Dxil, DxcTarget::Spirv })
        {
            const DxcRequest request = {
                .m_source = path,
                .m_stage = ShaderHardwareStage::Compute,
                .m_entryPoint = "Main",
                .m_arguments = {},
                .m_target = target,
            };
            DxcOutput output;
            ASSERT_TRUE(CompileDxc(request, output));
            EXPECT_FALSE(output.m_byteCode.empty());
        }
    }

    TEST(DxcCompilerTests, RejectsSpirvOutputForDxil)
    {
        AzFramework::Application application;
        AZ::Test::ScopedAutoTempDirectory temp;
        const IO::Path path = temp.Resolve("compute.hlsl");
        ASSERT_TRUE(AZ::Utils::WriteFile("[numthreads(1,1,1)] void Main() {}", path.Native()));
        const AZStd::array<AZStd::string, 1> args{ "-spirv" };
        const DxcRequest request = {
            .m_source = path,
            .m_stage = ShaderHardwareStage::Compute,
            .m_entryPoint = "Main",
            .m_arguments = args,
            .m_target = DxcTarget::Dxil,
        };
        DxcOutput output;
        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(CompileDxc(request, output));
        AZ_TEST_STOP_TRACE_SUPPRESSION(1);
        EXPECT_TRUE(output.m_byteCode.empty());
    }

    TEST(DxcCompilerTests, ValidatesStructuredBufferWithDirectXLayout)
    {
        AzFramework::Application application;
        AZ::Test::ScopedAutoTempDirectory temp;
        const IO::Path path = temp.Resolve("stride.hlsl");
        constexpr AZStd::string_view source = R"(
            RWStructuredBuffer<float3> Output : register(u0);
            [numthreads(1,1,1)] void Main(uint id : SV_DispatchThreadID) { Output[id] = id; }
        )";
        ASSERT_TRUE(AZ::Utils::WriteFile(source, path.Native()));
        const AZStd::array<AZStd::string, 2> args{ "-fvk-use-dx-layout", "-fspv-target-env=vulkan1.2" };
        const DxcRequest request = {
            .m_source = path,
            .m_stage = ShaderHardwareStage::Compute,
            .m_entryPoint = "Main",
            .m_arguments = args,
            .m_target = DxcTarget::Spirv,
            .m_disassemble = true,
        };
        DxcOutput output;
        ASSERT_TRUE(CompileDxc(request, output));
        EXPECT_NE(AZStd::string::npos, output.m_listing.find("ArrayStride 12"));
    }
}
