/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Atom/RHI.Edit/ShaderPlatformInterface.h>
#include <Atom/RHI.Reflect/Vulkan/Base.h>

namespace AZ
{
    namespace Vulkan
    {
        class ShaderPlatformInterface : 
            public RHI::ShaderPlatformInterface
        {
        public:
            explicit ShaderPlatformInterface(uint32_t apiUniqueIndex)
                : RHI::ShaderPlatformInterface(apiUniqueIndex)
            {
            }

            RHI::APIType GetAPIType() const override;
            AZ::Name GetAPIName() const override;

            RHI::Ptr<RHI::ShaderStageFunction> CreateShaderStageFunction(
                const StageDescriptor& stageDescriptor) override;

            bool IsShaderStageForRaster(RHI::ShaderHardwareStage shaderStageType) const override;
            bool IsShaderStageForCompute(RHI::ShaderHardwareStage shaderStageType) const override;
            bool IsShaderStageForRayTracing(RHI::ShaderHardwareStage shaderStageType) const override;

            RHI::Ptr<RHI::PipelineLayoutDescriptor> CreatePipelineLayoutDescriptor() override;

            bool BuildPipelineLayoutDescriptor(
                RHI::Ptr<RHI::PipelineLayoutDescriptor> pipelineLayoutDescriptor,
                const ShaderResourceGroupInfoList& srgInfoList,
                const RootConstantsInfo& rootConstantsInfo,
                const RHI::ShaderBuildArguments& shaderBuildArguments) override;

            bool CompilePlatformInternal(
                const AssetBuilderSDK::PlatformInfo& platform,
                const ShaderCompileContext& compileContext,
                const AZStd::string& entryPoint,
                RHI::ShaderHardwareStage shaderStage,
                const AZ::IO::Path& stageTempFolder,
                StageDescriptor& outputDescriptor,
                const RHI::ShaderBuildArguments& shaderBuildArguments,
                const bool useSpecializationConstants) const override;

            HlslHeader GetHlslHeader(const AssetBuilderSDK::PlatformInfo& platform) const override;
            const char* GetAzslHeader(const AssetBuilderSDK::PlatformInfo& platform) const override;

        private:
            ShaderPlatformInterface() = delete;

            bool CompileHLSLShader(
                const ShaderCompileContext& compileContext,
                const AZ::IO::Path& stageTempFolder,
                const AZStd::string& entryPoint,
                const RHI::ShaderHardwareStage shaderStage,
                const RHI::ShaderBuildArguments& shaderBuildArguments,
                AZStd::vector<uint8_t>& compiledShader,
                ByProducts& byProducts,
                AZStd::string& shaderOutputFile) const;

            const Name m_apiName{APINameString};
        };
    }
}
