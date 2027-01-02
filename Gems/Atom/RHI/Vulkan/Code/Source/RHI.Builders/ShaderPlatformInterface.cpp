/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AssetBuilderSDK/AssetBuilderSDK.h>
#include <Atom/RHI.Edit/DxcCompiler.h>
#include <Atom/RHI.Edit/Utils.h>

#include <Atom/RHI.Reflect/Vulkan/Base.h>
#include <Atom/RHI.Reflect/Vulkan/ShaderStageFunction.h>
#include <Atom/RHI/RHIUtils.h>

#include <AzCore/IO/Path/Path.h>
#include <AzCore/std/string/string_view.h>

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
            const AssetBuilderSDK::PlatformInfo& platform,
            const ShaderCompileContext& compileContext,
            const AZStd::string& entryPoint,
            RHI::ShaderHardwareStage shaderStage,
            [[maybe_unused]] const AZ::IO::Path& stageTempFolder,
            StageDescriptor& outputDescriptor,
            const RHI::ShaderBuildArguments& shaderBuildArguments,
            [[maybe_unused]] const bool useSpecializationConstants) const
        {
            const char* profile = RHI::GetDxcTargetProfile(shaderStage);
            if (!profile)
            {
                AZ_Error(VulkanShaderPlatformName, false, "Unsupported shader stage");
                return false;
            }

            AZStd::string_view entryFunctionName;
            if (shaderStage != RHI::ShaderHardwareStage::RayTracing)
            {
                AZ_Assert(!entryPoint.empty(), "There is no entry function name.");
                entryFunctionName = entryPoint;
            }

            auto dxcArguments = shaderBuildArguments.m_dxcArguments;
            const bool debug = RHI::IsGraphicsDevModeEnabled() || BuildHasDebugInfo(shaderBuildArguments);
            if (debug)
            {
                // Full SPIR-V source debug info can produce invalid modules on large shaders.
                RHI::ShaderBuildArguments::AppendArguments(dxcArguments, { "-fspv-debug=line" });
            }

            switch (shaderStage)
            {
            case RHI::ShaderHardwareStage::Vertex:
            case RHI::ShaderHardwareStage::Geometry:
                RHI::ShaderBuildArguments::AppendArguments(dxcArguments, { "-fvk-invert-y" });
                break;
            case RHI::ShaderHardwareStage::Fragment:
                RHI::ShaderBuildArguments::AppendArguments(dxcArguments, { "-fvk-use-dx-position-w" });
                break;
            case RHI::ShaderHardwareStage::Compute:
            case RHI::ShaderHardwareStage::RayTracing:
                break;
            default:
                AZ_Assert(false, "Invalid Shader stage.");
            }

            const RHI::DxcRequest request = {
                .m_source = compileContext.m_compilerInputPath,
                .m_stage = shaderStage,
                .m_entryPoint = entryFunctionName,
                .m_arguments = dxcArguments,
                .m_target = RHI::DxcTarget::Spirv,
                .m_disassemble = debug,
                .m_fixStorageImageDepth = platform.m_identifier == "android",
            };
            RHI::DxcOutput result;
            if (!RHI::CompileDxc(request, result))
            {
                AZ_Error(VulkanShaderPlatformName, false, "Failed to compile %s to SPIR-V", compileContext.m_generatedHlslPath.c_str());
                return false;
            }

            auto& byProducts = outputDescriptor.m_byProducts;
            if (debug)
            {
                const auto listing = compileContext.GetStageProductStem(profile, entryFunctionName) + ".spirv.txt";
                if (!byProducts.PublishListingText(result.m_listing, compileContext, listing))
                {
                    return false;
                }
                byProducts.AddFile(compileContext.m_compilerInputPath.Native());
            }
            byProducts.m_dynamicBranchCount = result.m_branchCount;
            outputDescriptor.m_stageType = shaderStage;
            outputDescriptor.m_byteCode = AZStd::move(result.m_byteCode);
            outputDescriptor.m_entryFunctionName = entryFunctionName;
            return true;
        }
    }
}
