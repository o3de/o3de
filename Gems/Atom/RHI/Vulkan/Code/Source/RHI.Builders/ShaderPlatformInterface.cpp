/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AssetBuilderSDK/AssetBuilderSDK.h>
#include <Atom/RHI.Edit/Utils.h>

#include <Atom/RHI.Reflect/Vulkan/Base.h>
#include <Atom/RHI.Reflect/Vulkan/ShaderStageFunction.h>
#include <Atom/RHI/RHIUtils.h>

#include <AzCore/IO/FileIO.h>
#include <AzCore/IO/Path/Path.h>

#include <RHI.Builders/ShaderPlatformInterface.h>
#include <Vulkan_Traits_Platform.h>

namespace AZ
{
    namespace Vulkan
    {
        [[maybe_unused]] static const char* VulkanShaderPlatformName = "VulkanShaderPlatform";

        RHI::APIType ShaderPlatformInterface::GetAPIType() const
        {
            return Vulkan::RHIType;
        }

        AZ::Name ShaderPlatformInterface::GetAPIName() const
        {
            return m_apiName;
        }

        RHI::Ptr<RHI::ShaderStageFunction> ShaderPlatformInterface::CreateShaderStageFunction(const StageDescriptor& stageDescriptor)
        {
            RHI::Ptr<ShaderStageFunction> newShaderStageFunction = ShaderStageFunction::Create(RHI::ToRHIShaderStage(stageDescriptor.m_stageType));

            const auto& byteCode = stageDescriptor.m_byteCode;
            const AZStd::string& entryFunctionName = stageDescriptor.m_entryFunctionName;
            const int byteCodeIndex = 0;
            newShaderStageFunction->SetByteCode(byteCodeIndex, byteCode, entryFunctionName);

            newShaderStageFunction->Finalize();

            return newShaderStageFunction;
        }

        bool ShaderPlatformInterface::IsShaderStageForRaster(RHI::ShaderHardwareStage shaderStageType) const
        {
            bool hasRasterProgram = false;

            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Vertex;
            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Geometry;
            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Fragment;

            return hasRasterProgram;
        }

        bool ShaderPlatformInterface::IsShaderStageForCompute(RHI::ShaderHardwareStage shaderStageType) const
        {
            return (shaderStageType == RHI::ShaderHardwareStage::Compute);
        }

        bool ShaderPlatformInterface::IsShaderStageForRayTracing(RHI::ShaderHardwareStage shaderStageType) const
        {
            return (shaderStageType == RHI::ShaderHardwareStage::RayTracing);
        }

        RHI::Ptr<RHI::PipelineLayoutDescriptor> ShaderPlatformInterface::CreatePipelineLayoutDescriptor()
        {
            // Return the base RHI class for the PipelineLayoutDescriptor
            return RHI::PipelineLayoutDescriptor::Create();
        }

        bool ShaderPlatformInterface::BuildPipelineLayoutDescriptor(
            RHI::Ptr<RHI::PipelineLayoutDescriptor> pipelineLayoutDescriptor,
            const ShaderResourceGroupInfoList& srgInfoList,
            const RootConstantsInfo& rootConstantsInfo,
            const RHI::ShaderBuildArguments& shaderBuildArguments)
        {
            AZ_UNUSED(srgInfoList);
            AZ_UNUSED(rootConstantsInfo);
            AZ_UNUSED(shaderBuildArguments);

            // Nothing to do, so we just finalize the layout descriptor.
            return pipelineLayoutDescriptor->Finalize() == RHI::ResultCode::Success;
        }

        RHI::ShaderPlatformInterface::HlslHeader ShaderPlatformInterface::GetHlslHeader(const AssetBuilderSDK::PlatformInfo& platform) const
        {
            if (platform.HasTag("mobile"))
            {
                return { AZ_TRAIT_ATOM_MOBILE_AZSL_PLATFORM_HEADER };
            }
            return { AZ_TRAIT_ATOM_AZSL_PLATFORM_HEADER };
        }

        const char* ShaderPlatformInterface::GetAzslHeader([[maybe_unused]] const AssetBuilderSDK::PlatformInfo& platform) const
        {
            if (platform.HasTag("mobile"))
            {
                return AZ_TRAIT_ATOM_MOBILE_AZSL_SHADER_HEADER;
            }
            else
            {
                return AZ_TRAIT_ATOM_AZSL_SHADER_HEADER;
            }
        }

        // Takes in HLSL source file path and then compiles the HLSL to bytecode and
        // appends it to the AZ::Vulkan::ShaderStageDescriptor inside the provided outputAsset.
        bool ShaderPlatformInterface::CompilePlatformInternal(
            const AssetBuilderSDK::PlatformInfo&,
            const ShaderCompileContext& compileContext,
            const AZStd::string& entryPoint,
            RHI::ShaderHardwareStage shaderStage,
            const AZ::IO::Path& stageTempFolder,
            StageDescriptor& outputDescriptor,
            const RHI::ShaderBuildArguments& shaderBuildArguments,
            [[maybe_unused]] const bool useSpecializationConstants) const
        {
            AZStd::vector<uint8_t> shaderByteCode;
            AZStd::string entryFunctionName;
            if (shaderStage != RHI::ShaderHardwareStage::RayTracing)
            {
                AZ_Assert(!entryPoint.empty(), "There is no entry function name.");
                entryFunctionName = entryPoint;
            }

            // Compile HLSL shader to SPIRV byte code
            const bool compiledSuccessfully = CompileHLSLShader(
                compileContext,
                stageTempFolder,
                entryFunctionName,
                shaderStage,
                shaderBuildArguments,
                shaderByteCode,
                outputDescriptor.m_byProducts,
                outputDescriptor.m_compiledBinaryPath);

            if (!compiledSuccessfully)
            {
                AZ_Error(VulkanShaderPlatformName, false, "Failed to cross-compile HLSL shader to SPIRV");
                return false;
            }

            if (shaderByteCode.size() > 0)
            {
                outputDescriptor.m_stageType = shaderStage;
                outputDescriptor.m_byteCode = AZStd::move(shaderByteCode);
                outputDescriptor.m_entryFunctionName = AZStd::move(entryFunctionName);
            }
            else
            {
                AZ_Error(VulkanShaderPlatformName, false, "Compiled shader for %s is invalid", compileContext.m_generatedHlslPath.c_str());
                return false;
            }

            return true;
        }

        bool ShaderPlatformInterface::CompileHLSLShader(
            const ShaderCompileContext& compileContext,
            const AZ::IO::Path& stageTempFolder,
            const AZStd::string& entryPoint,
            const RHI::ShaderHardwareStage shaderStage,
            const RHI::ShaderBuildArguments& shaderBuildArguments,
            AZStd::vector<uint8_t>& compiledShader,
            ByProducts& byProducts,
            AZStd::string& shaderOutputFile) const
        {
            const auto& shaderSourceFile = compileContext.m_generatedHlslPath.Native();
            const auto& dxcInputFile = compileContext.m_compilerInputPath;
            // Shader compiler executable
            const auto dxcRelativePath = RHI::GetDirectXShaderCompilerPath(AZ_TRAIT_ATOM_SHADERBUILDER_DXC);

            const char* profile = RHI::GetDxcTargetProfile(shaderStage);
            if (!profile)
            {
                AZ_Error(VulkanShaderPlatformName, false, "Unsupported shader stage");
                return false;
            }

            // Make a copy of compilation parameters for DXC. We'll need
            // to do per shader stage customization of arguments.
            // NOTE: The current architecture of the ShaderBuildArgumentsManager API
            // would allow to easily customize build arguments per shader stage.
            // At the moment it is an overkill to enable such customization.
            // If, in the future, the need arises across other RHIs and platforms
            // We can revisit these hard coded parameters.
            shaderOutputFile = (stageTempFolder / "shader.spv").Native();
            const AZStd::string objectCodeOutputFile = (stageTempFolder / "shader.txt").Native();

            auto dxcArguments = shaderBuildArguments.m_dxcArguments;

            //Add debug symbols within spirv
            const bool emitDebugByProducts = RHI::IsGraphicsDevModeEnabled() || BuildHasDebugInfo(shaderBuildArguments);
            if (emitDebugByProducts)
            {
                // Remark: Ideally we'd use "-fspv-debug=vulkan-with-source", but
                // - DXC 1.6.2106 crashes with this error when compiling large shaders (small shaders works fine).
                //     dxc failed : unknown SPIR-V debug info control parameter: vulkan-with-source
                // - DXC 1.7.2212.1 crashes with the following error when compiling large shaders:
                //     fatal error: generated SPIR-V is invalid: ID '2123[%2123]' has not been defined
                //        %2122 = OpExtInst %void %2 DebugTypeFunction %uint_3 %void %2123 %1415
                // 
                // There are already several bug reports like this one: https://github.com/microsoft/DirectXShaderCompiler/issues/4767
                RHI::ShaderBuildArguments::AppendArguments(dxcArguments, { "-fspv-debug=line" });
                byProducts.AddFile(dxcInputFile.Native());
            }

            switch (shaderStage)
            {
            case RHI::ShaderHardwareStage::Vertex:
            case RHI::ShaderHardwareStage::Geometry:
                RHI::ShaderBuildArguments::AppendArguments(dxcArguments, { "-fvk-invert-y" });
                break;
            case RHI::ShaderHardwareStage::Fragment:
                RHI::ShaderBuildArguments::AppendArguments(dxcArguments, { "-fvk-use-dx-position-w"});
                break;
            case RHI::ShaderHardwareStage::Compute:
            case RHI::ShaderHardwareStage::RayTracing:
                break;
            default:
                AZ_Assert(false, "Invalid Shader stage.");
            }

            const auto params = RHI::ShaderBuildArguments::ListAsString(dxcArguments);
            AZStd::string dxcEntryPoint;
            if (!entryPoint.empty())
            {
                dxcEntryPoint = AZStd::string::format("-E %s", entryPoint.c_str());
            }
            //                                                1.entry   3.config           5.dxil  6.hlsl-in
            //                                                    |   2.SM  |   4.output       |      |
            //                                                    |     |   |       |          |      |
            const auto dxcCommandOptions = AZStd::string::format("%s -T %s %s -Fo \"%s\" -Fh \"%s\" \"%s\"",
                                                                 dxcEntryPoint.c_str(),                  // 1
                                                                 profile,                                 // 2
                                                                 params.c_str(),                         // 3
                                                                 shaderOutputFile.c_str(),               // 4
                                                                 objectCodeOutputFile.c_str(),           // 5
                                                                 dxcInputFile.c_str());                  // 6
            // note: unlike DX12, the -Fd switch fails with -spirv. waiting for an answer on https://github.com/microsoft/DirectXShaderCompiler/issues/3111
            //       therefore, the debug data is probably embedded in the spirv blob.

            // Run Shader Compiler
            if (!RHI::ExecuteShaderCompiler(dxcRelativePath, dxcCommandOptions, shaderSourceFile, stageTempFolder.Native(), "DXC"))
            {
                return false;
            }

            auto shaderOutputFileLoadResult = AZ::RHI::LoadFileBytes(shaderOutputFile.c_str());
            if (!shaderOutputFileLoadResult)
            {
                AZ_Error(VulkanShaderPlatformName, false, "%s", shaderOutputFileLoadResult.GetError().c_str());
                return false;
            }

            compiledShader = shaderOutputFileLoadResult.TakeValue();

            // Count the dynamic branches by searching dxc.exe's generated header file.
            // There might be a more ideal way to count the number of dynamic branches, perhaps using DXC libs, but doing it this way is quick and easy to set up.
            auto objectCodeLoadResult = AZ::RHI::LoadFileString(objectCodeOutputFile.c_str());
            if (objectCodeLoadResult)
            {
                // The regex here is based on https://www.khronos.org/registry/spir-v/specs/unified1/SPIRV.html#_control_flow, which lists terminating instructions as:
                //    OpBranch
                //    OpBranchConditional
                //    OpSwitch
                //    OpReturn
                //    OpReturnValue
                // If you have to update this regex, also update UtilsTests RegexCount_SPIRV
                byProducts.m_dynamicBranchCount = aznumeric_cast<uint32_t>(AZ::RHI::RegexCount(objectCodeLoadResult.GetValue(), "^ *(OpBranch|OpBranchConditional|OpSwitch) "));
            }
            else
            {
                byProducts.m_dynamicBranchCount = ByProducts::UnknownDynamicBranchCount;
            }

            if (emitDebugByProducts)
            {
                return byProducts.PublishListing(objectCodeOutputFile, compileContext, compileContext.GetStageProductStem(profile, entryPoint) + ".spirv.txt");
            }

            return true;
        }
    }
}
