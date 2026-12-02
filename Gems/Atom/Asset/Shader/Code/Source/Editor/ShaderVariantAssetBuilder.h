/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>
#include <AssetBuilderSDK/AssetBuilderBusses.h>
#include <AssetBuilderSDK/AssetBuilderSDK.h>

#include <Atom/RHI.Reflect/Base.h>
#include <Atom/RHI.Edit/ShaderPlatformInterface.h>
#include <Atom/RPI.Reflect/Shader/ShaderAsset.h>
#include <Atom/RPI.Edit/Shader/ShaderSourceData.h>
#include <Atom/RPI.Edit/Shader/ShaderVariantListSourceData.h>

#include "ShaderBuilderUtility.h"

namespace AZ
{
    namespace ShaderBuilder
    {
        struct AzslData;

        //! Inputs shared while building shader variants for one backend and supervariant.
        struct ShaderVariantCreationContext
        {
            RHI::ShaderPlatformInterface& m_shaderPlatformInterface;
            const AssetBuilderSDK::PlatformInfo& m_platformInfo;
            const RHI::ShaderBuildArguments& m_shaderBuildArguments;
            //! Used to write temporary files during shader compilation, like *.hlsl, or *.air, or *.metallib, etc.
            const AZStd::string& m_tempDirPath;
            const RPI::ShaderOptionGroupLayout& m_shaderOptionGroupLayout;
            const MapOfStringToStageType& m_shaderEntryPoints;
            const Data::AssetId m_shaderVariantAssetId;
            const AZStd::string& m_shaderStemNamePrefix; //<shaderName>-<supervariantName>
            const AZStd::string& m_hlslSourcePath;
            const AZStd::string& m_hlslSourceContent;
            const bool m_useSpecializationConstants = false;
            const RHI::PipelineLayoutDescriptor* m_pipelineLayout = nullptr;
            uint32_t m_supervariantIndex = 0;
        };

        //! Builds the variant tree from a .hashedvariantlist and the backend-specific variants from each .hashedvariantbatch.
        class ShaderVariantAssetBuilder
            : public AssetBuilderSDK::AssetBuilderCommandBus::Handler
        {
        public:
            AZ_TYPE_INFO(ShaderVariantAssetBuilder, "{C959AEC2-2083-4488-AD88-F61B1144535B}");

            ShaderVariantAssetBuilder() = default;
            ~ShaderVariantAssetBuilder() = default;

            void CreateJobs(const AssetBuilderSDK::CreateJobsRequest& request, AssetBuilderSDK::CreateJobsResponse& response) const;
            void ProcessJob(const AssetBuilderSDK::ProcessJobRequest& request, AssetBuilderSDK::ProcessJobResponse& response) const;

            //! The ShaderVariantAsset returned by this function won't be written to the filesystem.
            //! You should call SerializeOutShaderVariantAsset to write it to the temp folder assigned
            //! by the asset processor.
            static AZ::Outcome<Data::Asset<RPI::ShaderVariantAsset>, AZStd::string> CreateShaderVariantAsset(
                const RPI::ShaderVariantListSourceData::VariantInfo& shaderVariantInfo,
                const ShaderVariantCreationContext& creationContext,
                RHI::ShaderPlatformInterface::ByProducts::Files& debugFiles);

            static bool SerializeOutShaderVariantAsset(
                const Data::Asset<RPI::ShaderVariantAsset> shaderVariantAsset,
                const AZStd::string& shaderStemNamePrefix, const AZStd::string& tempDirPath,
                const RHI::ShaderPlatformInterface& shaderPlatformInterface, const uint32_t productSubID, AssetBuilderSDK::JobProduct& assetProduct);

            // AssetBuilderSDK::AssetBuilderCommandBus
            void ShutDown() override {}

        private:
            AZ_DISABLE_COPY_MOVE(ShaderVariantAssetBuilder);

            void CreateShaderVariantTreeJobs(
                const AssetBuilderSDK::CreateJobsRequest& request,
                AssetBuilderSDK::CreateJobsResponse& response) const;

            void CreateShaderVariantJobs(
                const AssetBuilderSDK::CreateJobsRequest& request,
                AssetBuilderSDK::CreateJobsResponse& response) const;

            //! Called from ProcessJob when the job is supposed to create a ShaderVariantTreeAsset.
            void ProcessShaderVariantTreeJob(const AssetBuilderSDK::ProcessJobRequest& request, AssetBuilderSDK::ProcessJobResponse& response) const;

            //! Called from ProcessJob when the job is supposed to create ShaderVariantAssets. One ShaderVariantAsset will be produced per RHI::APIType
            //! supported by the platform.
            void ProcessShaderVariantJob(const AssetBuilderSDK::ProcessJobRequest& request, AssetBuilderSDK::ProcessJobResponse& response) const;

            static bool LaunchRadeonGPUAnalyzer(
                AZStd::string command,
                const AZStd::string& workingDirectory,
                AZStd::string& errorMessage);

            static AZStd::string GetShaderVariantTreeAssetJobKey();
            static AZStd::string GetShaderVariantAssetJobKey();

        public:
            static constexpr Data::AssetType DebugByProductAssetType = Uuid::CreateName("DebugInfoByProduct-PdbOrDxilTxt");
            static constexpr char ShaderVariantAssetBuilderJobKeyPrefix[] = "Shader Variant Asset";

        private:
            static constexpr uint32_t ShaderVariantBatchJobParam = 0;
            static constexpr uint32_t ShaderSourceFilePathJobParam = 1;
        };

    } // ShaderBuilder
} // AZ
