/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Atom/RHI.Edit/ShaderPlatformInterface.h>
#include <Atom/RHI.Reflect/Metal/Base.h>
#include <AzCore/IO/FileIO.h>
#include <AzCore/std/containers/map.h>
#include <AzCore/std/containers/vector.h>

namespace AZ
{
    namespace Metal
    {
        class PipelineLayoutDescriptor;

        class ShaderPlatformInterface : 
            public RHI::ShaderPlatformInterface
        {
        public:
            explicit ShaderPlatformInterface(uint32_t apiUniqueIndex);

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
            
            bool VariantCompilationRequiresSrgLayoutData() const override { return true; }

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
            using ArgBufferEntries = AZStd::map<uint32_t, AZStd::string>;

            ShaderPlatformInterface() = delete;

            bool CompileHLSLShader(
                const ShaderCompileContext& compileContext,
                const AZ::IO::Path& stageTempFolder,
                const AZStd::string& entryPoint,
                const RHI::ShaderHardwareStage shaderStage,
                const RHI::ShaderBuildArguments& shaderBuildArguments,
                AZStd::vector<char>& sourceMetalShader,
                AZStd::vector<uint8_t>& compiledByteCode,
                const bool includeDebugInfo,
                ByProducts& byProducts) const;

            bool UpdateCompiledShader(
                AZ::IO::FileIOStream& fileStream,
                const char* platformName,
                const char* fileName,
                AZStd::vector<char>& compiledShader,
                const PipelineLayoutDescriptor& pipelineLayout) const;
            
            bool CreateMetalLib(
                const char* platformName,
                const AZStd::string& outputPrefix,
                const AZStd::string& tempFolder,
                AZStd::vector<uint8_t>& compiledByteCode,
                AZStd::vector<char>& sourceMetalShader,
                const RHI::ShaderBuildArguments& shaderBuildArguments,
                const bool includeDebugInfo,
                RHI::ShaderHardwareStage shaderStageType) const;
            
            // Updates the metal shader for using subpass inputs
            void UpdateMetalSource(AZStd::string& metalSource, RHI::ShaderHardwareStage shaderStageType) const;
            
            /**
             * These set of functions will parse the final metal source code and add unused variables
             * within the declaration of argument buffers so that they match ShaderResourceGroupLayout
             * This is necessary because metal drivers expect the argbuffer layout bound at runtime to match
             * the one declared in the shaders or we get undefined behaviour (hard crashes/weird lags/etc).
             *
             * For example - Given SRG like so
             * ShaderResourceGroup ObjectSrg : SRG_PerObject
             * {
             *     Texture2D<float4> FontImage;
             *
             *     Sampler LinearSampler
             *     {
             *         MinFilter = Linear;
             *         MagFilter = Linear;
             *         MipFilter = Linear;
             *         AddressU = Clamp;
             *         AddressV = Clamp;
             *         AddressW = Clamp;
             *     };
             *
             *     column_major float4x4 m_projectionMatrix;
             * }
             *
             * the imgui vertex shader that only uses m_projectionMatrix will modify the following metal shader
             *
             * struct spvDescriptorSetBuffer0
             * {
             *    constant type_ConstantBuffer_PerObject_SRGConstantsStruct* PerObject_SRGConstantBuffer [[id(2)]];
             * };
             *
             * to
             *
             * struct spvDescriptorSetBuffer0
             * {
             *     texture2d<float> dummyImage0 [[id(0)]];
             *     sampler dummySampler1 [[id(1)]];
             *     constant type_ConstantBuffer_PerObject_SRGConstantsStruct* PerObject_SRGConstantBuffer [[id(2)]];
             * };
             */
            bool AddUnusedResources(AZStd::vector<char>& compiledShader, const PipelineLayoutDescriptor& pipelineLayout) const;
            
            //! Insert all static sampler entries into the set.
            bool AddSamplerEntries(
                ArgBufferEntries& entries,
                const RHI::ShaderResourceGroupLayout& groupLayout,
                AZStd::string& argBufferStr) const;
            
            //! Insert all the image resource string entries into the set. Use ProcessSamplerEntry as a helper method.
            bool AddImageEntries(
                ArgBufferEntries& entries,
                const RHI::ShaderResourceGroupLayout& groupLayout,
                AZStd::string& argBufferStr) const;
            bool ProcessSamplerEntry(
                ArgBufferEntries& entries,
                uint32_t regId,
                AZStd::string& argBufferStr,
                uint32_t samplercount) const;
            
            //! Insert all the constant buffer resource string entries into the set.
            bool AddConstantBufferEntries(
                ArgBufferEntries& entries,
                const RHI::ShaderResourceGroupLayout& groupLayout,
                AZStd::string& constantBufferTempStructs,
                AZStd::string& argBufferStr,
                uint32_t groupLayoutIndex) const;
            
            //! Insert all the buffer resource string entries into the set.
            bool AddBufferEntries(
                ArgBufferEntries& entries,
                const RHI::ShaderResourceGroupLayout& groupLayout,
                AZStd::string& structuredBufferTempStructs,
                AZStd::string& argBufferStr,
                uint32_t groupLayoutIndex) const;
            
            //! Helper function to add already existing resource entry into the set
            bool AddExistingResourceEntry(
                ArgBufferEntries& entries,
                const char* resourceStr,
                size_t resourceStartPos,
                uint32_t regId,
                AZStd::string& argBufferStr) const;
            
            const Name m_apiName{APINameString};
        };
    }
}
