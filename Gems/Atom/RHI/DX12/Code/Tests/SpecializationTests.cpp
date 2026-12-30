/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>
#include <AzTest/Utils.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/Utils/Utils.h>
#include <AzCore/std/ranges/ranges_algorithm.h>
#include <AzFramework/Application/Application.h>
#include <Atom/RHI.Edit/DxcCompiler.h>
#include <AssetBuilderSDK/AssetBuilderSDK.h>
#include <RHI.Builders/ShaderPlatformInterface.h>
#include <RHI/RayTracingPipelineState.h>
#include <RHI/ShaderUtils.h>
AZ_PUSH_DISABLE_WARNING_MSVC(4702)
#include <llvm/Bitcode/BitstreamReader.h>
AZ_POP_DISABLE_WARNING_MSVC
#include <dxc/DxilContainer/DxilContainer.h>
#include <llvm/Bitcode/ReaderWriter.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/MemoryBuffer.h>

namespace AZ::DX12
{
    class SpecializationTests
        : public ::testing::Test
    {
    protected:
        bool Compile(
            AZStd::string_view source,
            AZStd::vector<AZStd::string> arguments,
            bool specialize = true,
            RHI::ShaderHardwareStage stage = RHI::ShaderHardwareStage::Compute)
        {
            const IO::Path path = m_temp.Resolve("options.hlsl");
            if (!AZ::Utils::WriteFile(source, path.Native()))
            {
                return false;
            }

            ShaderPlatformInterface builder(0);
            ShaderPlatformInterface::ShaderCompileContext context{ path, path, {} };
            if (RHI::ShaderBuildArguments::HasArgument(arguments, "-Zi"))
            {
                context.m_sourceDigest = "source";
            }
            RHI::ShaderBuildArguments buildArguments;
            buildArguments.m_dxcArguments = AZStd::move(arguments);
            m_output = {};
            return builder.CompilePlatformInternal({}, context, "Main", stage, {}, m_output, buildArguments, specialize);
        }

        static std::unique_ptr<llvm::Module> ReadModule(
            ShaderByteCodeView bytes,
            llvm::LLVMContext& context)
        {
            const auto* header = hlsl::IsDxilContainerLike(bytes.data(), bytes.size());
            if (!header)
            {
                return {};
            }
            const auto* program = hlsl::GetDxilProgramHeader(header, hlsl::DFCC_DXIL);
            if (!program)
            {
                return {};
            }
            const char* data = nullptr;
            AZ::u32 size = 0;
            hlsl::GetDxilProgramBitcode(program, &data, &size);
            auto module = llvm::parseBitcodeFile(llvm::MemoryBufferRef(llvm::StringRef(data, size), "shader"), context);
            if (!module)
            {
                return {};
            }
            return std::move(module.get());
        }

        static constexpr AZStd::string_view Shader = R"(
            RWStructuredBuffer<int> result;
            [noinline] int __azsl$option(int value) { return value; }
            static const int option = __azsl$option(4) - __azsl$option(0);
            [numthreads(1,1,1)] void Main() { result[0] = option; }
        )";

        AzFramework::Application m_application;
        AZ::Test::ScopedAutoTempDirectory m_temp;
        ShaderPlatformInterface::StageDescriptor m_output;
    };

    TEST_F(SpecializationTests, RayTracingPipelineCanBeReleasedBeforeDeviceInitialization)
    {
        auto pipeline = RayTracingPipelineState::Create();
        EXPECT_FALSE(pipeline->IsInitialized());
        pipeline.reset();
    }

    TEST_F(SpecializationTests, DefinitionWithSpacesReachesTheCompilerAsOneArgument)
    {
        const IO::Path path = m_temp.Resolve("definition with spaces.hlsl");
        ASSERT_TRUE(AZ::Utils::WriteFile(R"(
            #if VALUE != 3
            #error Expected the full macro expression
            #endif
            RWStructuredBuffer<float> result;
            [numthreads(1,1,1)] void Main(uint id : SV_DispatchThreadID) { result[id] = sin(float(id)); }
        )", path.Native()));
        ShaderPlatformInterface builder(0);
        const ShaderPlatformInterface::ShaderCompileContext context{ path, path, "source" };
        RHI::ShaderBuildArguments arguments;
        arguments.m_generateDebugInfo = true;
        arguments.m_dxcArguments = { "-DVALUE=1 + 2", "-Dsin=cos" };
        ShaderPlatformInterface::StageDescriptor output;
        ASSERT_TRUE(builder.CompilePlatformInternal(
            {}, context, "Main", RHI::ShaderHardwareStage::Compute, IO::Path(path.ParentPath()), output, arguments, false));
        const auto& files = output.m_byProducts.m_files;
        const auto listing = files.find(context.GetStageProductStem("cs_6_2", "Main") + ".dxil.txt");
        ASSERT_NE(listing, files.end());
        auto text = AZ::Utils::ReadFile(listing->second);
        ASSERT_TRUE(text);
        EXPECT_NE(AZStd::string::npos, text.GetValue().find("; Cos("));
        EXPECT_EQ(AZStd::string::npos, text.GetValue().find("; Sin("));
    }

    TEST_F(SpecializationTests, DifferentPipelineValuesProduceValidBytecodeWithoutChangingTheAsset)
    {
        for (const char* flag : { "-Od", "-O3" })
        {
            ASSERT_TRUE(Compile(Shader, { flag, "-Zi" }));
            EXPECT_TRUE(AZStd::ranges::any_of(m_output.m_byProducts.m_files, [](const auto& file)
            {
                return file.first.ends_with(".pdb") && IO::SystemFile::Length(file.second.c_str()) > 0;
            }));
            ASSERT_EQ(1, m_output.m_specializationOffsets.size());
            ASSERT_TRUE(m_output.m_specializationOffsets.contains(3));
            auto function = ShaderStageFunction::Create(RHI::ShaderStage::Compute);
            function->SetByteCode(0, m_output.m_byteCode);
            function->SetSpecializationOffsets(0, m_output.m_specializationOffsets);

            RHI::PipelineStateDescriptorForDispatch descriptor;
            RHI::SpecializationConstant& constant = descriptor.m_specializationData.emplace_back();
            constant.m_id = 3;
            constant.m_type = RHI::SpecializationType::Integer;
            AZStd::vector<ShaderByteCode> cache;
            for (AZ::u32 value : { 0u, 1u, 127u, 65536u, 0x7fffffffu })
            {
                constant.m_value = RHI::SpecializationValue(value);
                const auto patched = ShaderUtils::PatchShaderFunction(*function, descriptor, cache);
                ASSERT_EQ(patched.size(), m_output.m_byteCode.size());
                llvm::BitstreamReader reader(patched.data(), patched.data() + patched.size());
                llvm::BitstreamCursor cursor(reader);
                cursor.JumpToBit(m_output.m_specializationOffsets.at(3));
                EXPECT_EQ(static_cast<AZ::u64>(value) << 1, cursor.ReadVBR64(8));
                EXPECT_EQ(m_output.m_specializationOffsets.at(3) + SpecializationEncodedBits, cursor.GetCurrentBitNo());

                AZStd::vector<AZ::u8> validated(patched.begin(), patched.end());
                ASSERT_TRUE(RHI::ValidateDxilWithDxc(validated));
                EXPECT_TRUE(AZStd::equal(validated.begin(), validated.end(), patched.begin(), patched.end()));
            }
            ASSERT_EQ(5, cache.size());
            EXPECT_NE(cache.front(), cache.back());
            const auto original = function->GetByteCode();
            EXPECT_TRUE(AZStd::equal(m_output.m_byteCode.begin(), m_output.m_byteCode.end(), original.begin(), original.end()));
        }
    }

    TEST_F(SpecializationTests, CombiningOptionsKeepsBothIdsAndIgnoresUnrelatedMarkerLiterals)
    {
        for (const char* expression : { "a - b", "int(a == b)", "int(a < b)" })
        {
            const AZStd::string source = AZStd::string::format(R"(
                RWStructuredBuffer<int> result;
                [noinline] int __azsl$option(int value) { return value; }
                static const int a = __azsl$option(1) - __azsl$option(0);
                static const int b = __azsl$option(256) - __azsl$option(0);
                [numthreads(1,1,1)] void Main() { result[0] = %s; result[1] = 0x456789fe; }
            )", expression);
            for (const char* flag : { "-Od", "-O3" })
            {
                ASSERT_TRUE(Compile(source, { flag })) << expression << " " << flag;
                ASSERT_EQ(2, m_output.m_specializationOffsets.size());
                ASSERT_TRUE(m_output.m_specializationOffsets.contains(0));
                ASSERT_TRUE(m_output.m_specializationOffsets.contains(255));
                EXPECT_NE(m_output.m_specializationOffsets.at(0), m_output.m_specializationOffsets.at(255));
            }
        }
    }

    TEST_F(SpecializationTests, RayTracingExportsShareOnePatchLocationPerOption)
    {
        constexpr AZStd::string_view source = R"(
            RWByteAddressBuffer result : register(u0);
            [noinline] int __azsl$option(int value) { return value; }
            static const int option = __azsl$option(4) - __azsl$option(0);
            [shader("raygeneration")] void First() { result.Store(0, option); }
            [shader("raygeneration")] void Second() { result.Store(4, option); }
        )";
        for (const char* flag : { "-Od", "-O3" })
        {
            ASSERT_TRUE(Compile(source, { flag }, true, RHI::ShaderHardwareStage::RayTracing));
            ASSERT_EQ(1, m_output.m_specializationOffsets.size());
            ASSERT_TRUE(m_output.m_specializationOffsets.contains(3));
            auto function = ShaderStageFunction::Create(RHI::ShaderStage::RayTracing);
            function->SetByteCode(0, m_output.m_byteCode);
            function->SetSpecializationOffsets(0, m_output.m_specializationOffsets);

            RHI::PipelineStateDescriptorForRayTracing descriptor;
            RHI::SpecializationConstant& constant = descriptor.m_specializationData.emplace_back();
            constant.m_id = 3;
            constant.m_type = RHI::SpecializationType::Integer;
            constant.m_value = RHI::SpecializationValue(37u);
            AZStd::vector<ShaderByteCode> cache;
            const auto patched = ShaderUtils::PatchShaderFunction(*function, descriptor, cache);
            ASSERT_EQ(patched.size(), m_output.m_byteCode.size());
            AZStd::vector<AZ::u8> validated(patched.begin(), patched.end());
            EXPECT_TRUE(RHI::ValidateDxilWithDxc(validated));
        }
    }

    TEST_F(SpecializationTests, InvalidMetadataAndMissingValuesFailWithoutPublishingBytecode)
    {
        ASSERT_TRUE(Compile(Shader, { "-O3" }));
        ASSERT_TRUE(m_output.m_specializationOffsets.contains(3));
        const AZ::u32 bit = m_output.m_specializationOffsets.at(3);
        auto function = ShaderStageFunction::Create(RHI::ShaderStage::Compute);
        function->SetByteCode(0, m_output.m_byteCode);
        AZStd::vector<ShaderByteCode> cache;
        function->SetSpecializationOffsets(0, m_output.m_specializationOffsets);
        RHI::PipelineStateDescriptorForDispatch descriptor;
        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_TRUE(ShaderUtils::PatchShaderFunction(*function, descriptor, cache).empty());
        RHI::SpecializationConstant& value = descriptor.m_specializationData.emplace_back();
        value.m_id = 3;
        value.m_type = RHI::SpecializationType::Integer;
        value.m_value = RHI::SpecializationValue(1);
        for (AZ::u32 offset : { 0u, bit + 1, UINT32_MAX })
        {
            function->SetSpecializationOffsets(0, { { 3, offset } });
            EXPECT_TRUE(ShaderUtils::PatchShaderFunction(*function, descriptor, cache).empty());
        }
        function->SetSpecializationOffsets(0, m_output.m_specializationOffsets);
        value.m_value = RHI::SpecializationValue(0x80000000u);
        EXPECT_TRUE(ShaderUtils::PatchShaderFunction(*function, descriptor, cache).empty());
        value.m_type = RHI::SpecializationType::Bool;
        value.m_value = RHI::SpecializationValue(2);
        EXPECT_TRUE(ShaderUtils::PatchShaderFunction(*function, descriptor, cache).empty());
        value.m_type = RHI::SpecializationType::Invalid;
        EXPECT_TRUE(ShaderUtils::PatchShaderFunction(*function, descriptor, cache).empty());
        AZ_TEST_STOP_TRACE_SUPPRESSION(7);
        EXPECT_TRUE(cache.empty());
    }

    TEST_F(SpecializationTests, PatchingAnOptionPreservesCollidingLiteralsAndVolatileValues)
    {
        constexpr AZStd::string_view source = R"(
            RWByteAddressBuffer result;
            [noinline] int __azsl$option(int value) { return value; }
            static const int option = __azsl$option(1) - __azsl$option(0);
            [numthreads(1,1,1)] void Main(uint3 index : SV_DispatchThreadID)
            {
                uint64_t product = (uint64_t)index.x * (uint64_t)0x45678900;
                result.Store(0, option);
                result.Store(4, uint(product >> 32));
                result.Store(8, 0x45678900);
                volatile int authored = 0x45678a00;
                result.Store(12, authored);
            }
        )";
        for (const char* flag : { "-Od", "-O3" })
        {
            ASSERT_TRUE(Compile(source, { flag }));
            ASSERT_EQ(1, m_output.m_specializationOffsets.size());
            ASSERT_TRUE(m_output.m_specializationOffsets.contains(0));
            auto function = ShaderStageFunction::Create(RHI::ShaderStage::Compute);
            function->SetByteCode(0, m_output.m_byteCode);
            function->SetSpecializationOffsets(0, m_output.m_specializationOffsets);
            RHI::PipelineStateDescriptorForDispatch descriptor;
            RHI::SpecializationConstant& constant = descriptor.m_specializationData.emplace_back();
            constant.m_id = 0;
            constant.m_type = RHI::SpecializationType::Integer;
            constant.m_value = RHI::SpecializationValue(37u);
            AZStd::vector<ShaderByteCode> cache;
            const auto patched = ShaderUtils::PatchShaderFunction(*function, descriptor, cache);
            ASSERT_EQ(m_output.m_byteCode.size(), patched.size());
            llvm::LLVMContext context;
            auto module = ReadModule(patched, context);
            ASSERT_NE(nullptr, module);
            EXPECT_FALSE(llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), SCSentinelValue)->use_empty());
            EXPECT_FALSE(llvm::ConstantInt::get(llvm::Type::getInt32Ty(context), 0x45678a00)->use_empty());

            // Validation alone cannot tell if we patched the literal instead of the option.
            const auto* store = module->getFunction("dx.op.rawBufferStore.i32");
            ASSERT_NE(nullptr, store);
            AZ::u32 checked = 0;
            for (const auto* user : store->users())
            {
                const auto* call = llvm::cast<llvm::CallInst>(user);
                const auto offset = llvm::cast<llvm::ConstantInt>(call->getArgOperand(2))->getZExtValue();
                const auto* value = call->getArgOperand(4);
                if (offset == 0)
                {
                    const auto* sub = llvm::dyn_cast<llvm::BinaryOperator>(value);
                    ASSERT_NE(nullptr, sub);
                    EXPECT_EQ(llvm::Instruction::Sub, sub->getOpcode());
                    EXPECT_EQ(llvm::ConstantInt::get(value->getType(), 37), sub->getOperand(0));
                    EXPECT_EQ(llvm::ConstantInt::get(value->getType(), 0), sub->getOperand(1));
                    ++checked;
                }
                if (offset == 8)
                {
                    EXPECT_EQ(llvm::ConstantInt::get(value->getType(), SCSentinelValue), value);
                    ++checked;
                }
            }
            EXPECT_EQ(2, checked);
        }
    }

    TEST_F(SpecializationTests, UnsupportedIdsFailWithoutPublishingOffsets)
    {
        constexpr AZStd::string_view source = R"(
            RWStructuredBuffer<int> result;
            [noinline] int __azsl$option(int value) { return value; }
            [numthreads(1,1,1)] void Main() { result[0] = __azsl$option(257) - __azsl$option(0); }
        )";
        ASSERT_TRUE(Compile(source, { "-O3" }, false));
        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(Compile(source, { "-O3" }));
        AZ_TEST_STOP_TRACE_SUPPRESSION(2);
        EXPECT_TRUE(m_output.m_byteCode.empty());
        EXPECT_TRUE(m_output.m_specializationOffsets.empty());
    }

    TEST_F(SpecializationTests, UnoptimizedUnusedInitializersDoNotLeaveHelperCalls)
    {
        ASSERT_TRUE(Compile(R"(
            RWStructuredBuffer<int> result;
            [noinline] int __azsl$option(int value) { return value; }
            static const int unused = __azsl$option(1) - __azsl$option(0);
            [numthreads(1,1,1)] void Main() { result[0] = 42; }
        )", { "-Od" }));
        EXPECT_TRUE(m_output.m_specializationOffsets.empty());
        llvm::LLVMContext context;
        auto module = ReadModule(m_output.m_byteCode, context);
        ASSERT_NE(nullptr, module);
        EXPECT_EQ(nullptr, module->getFunction("\1?__azsl$option@@YAHH@Z"));
    }

    TEST_F(SpecializationTests, OptionIndexDoesNotBecomeAnOutOfBoundsLiteralDuringValidation)
    {
        for (const char* flag : { "-Od", "-O3" })
        {
            ASSERT_TRUE(Compile(R"(
                RWStructuredBuffer<float> result;
                float4 values;
                [noinline] int __azsl$option(int value) { return value; }
                static const int index = __azsl$option(1) - __azsl$option(0);
                [numthreads(1,1,1)] void Main() { result[0] = values[index]; }
            )", { flag }));
            EXPECT_TRUE(m_output.m_specializationOffsets.contains(0));
        }
    }

    TEST_F(SpecializationTests, NoLiveOptionsLeavesBytecodeUnchanged)
    {
        constexpr AZStd::string_view source = R"(
            RWStructuredBuffer<int> result;
            [noinline] int __azsl$option(int value) { return value; }
            static const int unused = __azsl$option(1) - __azsl$option(0);
            [noinline] int __azsl_option(int value) { return value + 1; }
            [noinline] int Test__azsl_optionValue(int value) { return value + 2; }
            [numthreads(1,1,1)] void Main(uint id : SV_DispatchThreadID) { result[id] = Test__azsl_optionValue(__azsl_option(id)); }
        )";
        ASSERT_TRUE(Compile(source, { "-O3" }, false));
        const auto original = m_output.m_byteCode;
        ASSERT_TRUE(Compile(source, { "-O3" }));
        EXPECT_EQ(original, m_output.m_byteCode);
        EXPECT_TRUE(m_output.m_specializationOffsets.empty());
        auto function = ShaderStageFunction::Create(RHI::ShaderStage::Compute);
        function->SetByteCode(0, m_output.m_byteCode);
        AZStd::vector<ShaderByteCode> cache;
        RHI::PipelineStateDescriptorForDispatch descriptor;
        EXPECT_EQ(function->GetByteCode().data(), ShaderUtils::PatchShaderFunction(*function, descriptor, cache).data());
        EXPECT_TRUE(cache.empty());
    }
}

AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);
