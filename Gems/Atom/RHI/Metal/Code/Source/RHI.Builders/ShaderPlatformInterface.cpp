/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */


#include <RHI.Builders/ShaderPlatformInterface.h>
#include <AssetBuilderSDK/AssetBuilderSDK.h>
#include <Atom/RHI.Edit/Utils.h>
#include <Atom/RHI.Reflect/Metal/Base.h>
#include <Atom/RHI.Reflect/Metal/PipelineLayoutDescriptor.h>
#include <Atom/RHI.Reflect/Metal/ShaderStageFunction.h>
#include <Atom/RHI.Reflect/Limits.h>
#include <Atom/RHI/RHIUtils.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/std/string/regex.h>
#include <AzFramework/StringFunc/StringFunc.h>

namespace AZ
{
    namespace Metal
    {
        static const char* MetalShaderPlatformName = "MetalShaderPlatform";
        static const char* MacPlatformShaderHeader = "Builders/ShaderHeaders/Platform/Mac/Metal/PlatformHeader.hlsli";
        static const char* IosPlatformShaderHeader = "Builders/ShaderHeaders/Platform/iOS/Metal/PlatformHeader.hlsli";
        static const char* MacAzslShaderHeader = "Builders/ShaderHeaders/Platform/Mac/Metal/AzslcHeader.azsli";
        static const char* IosAzslShaderHeader = "Builders/ShaderHeaders/Platform/iOS/Metal/AzslcHeader.azsli";

        ShaderPlatformInterface::ShaderPlatformInterface(uint32_t apiUniqueIndex)
            : RHI::ShaderPlatformInterface(apiUniqueIndex)
        {
        }

        RHI::APIType ShaderPlatformInterface::GetAPIType() const
        {
            return Metal::RHIType;
        }

        AZ::Name ShaderPlatformInterface::GetAPIName() const
        {
            return m_apiName;
        }

        RHI::Ptr <RHI::PipelineLayoutDescriptor> ShaderPlatformInterface::CreatePipelineLayoutDescriptor()
        {
            return AZ::Metal::PipelineLayoutDescriptor::Create();
        }

        bool ShaderPlatformInterface::BuildPipelineLayoutDescriptor(
            RHI::Ptr<RHI::PipelineLayoutDescriptor> pipelineLayoutDescriptor,
            const ShaderResourceGroupInfoList& srgInfoList,
            const RootConstantsInfo& rootConstantsInfo,
            [[maybe_unused]] const RHI::ShaderBuildArguments& shaderBuildArguments)
        {
            AZ::Metal::PipelineLayoutDescriptor* metalDescriptor = azrtti_cast<AZ::Metal::PipelineLayoutDescriptor*>(pipelineLayoutDescriptor.get());
            AZ_Assert(metalDescriptor, "PipelineLayoutDescriptor should have been created by now");

            const uint32_t groupLayoutCount = static_cast<uint32_t>(srgInfoList.size());
            AZ_Assert(groupLayoutCount <= RHI::Limits::Pipeline::ShaderResourceGroupCountMax, "Exceeded ShaderResourceGroupLayout count limit.");

            // Slot to index mapping
            AZ::Metal::SlotToIndexTable slotToIndexTable;
            AZ::Metal::IndexToSlotTable indexToSlotTable;
            slotToIndexTable.fill(static_cast<uint8_t>(RHI::Limits::Pipeline::ShaderResourceGroupCountMax));
            indexToSlotTable.resize(groupLayoutCount);
            RHI::ShaderPlatformInterface::ShaderResourceGroupInfoList sortedSrgInfos = srgInfoList;
            //Sort the SRGs to ensure the ones with lowest bindingSlot/SpaceId go at the lowest index in order to honor the frequencyId.
            AZStd::sort(sortedSrgInfos.begin(), sortedSrgInfos.end(),
                [](const RHI::ShaderPlatformInterface::ShaderResourceGroupInfo& first, const RHI::ShaderPlatformInterface::ShaderResourceGroupInfo& second) -> bool
            {
                return first.m_layout->GetBindingSlot() < second.m_layout->GetBindingSlot();
            });

            for (uint32_t groupLayoutIndex = 0; groupLayoutIndex < groupLayoutCount; ++groupLayoutIndex)
            {
                const auto& srgInfo = sortedSrgInfos[groupLayoutIndex];
                const RHI::ShaderResourceGroupLayout& groupLayout = *srgInfo.m_layout;
                const uint32_t srgLayoutSlot = groupLayout.GetBindingSlot();

                AZ_Assert(srgLayoutSlot <= RHI::Limits::Pipeline::ShaderResourceGroupCountMax, "Cannot exceed the array limit");
                slotToIndexTable[srgLayoutSlot] = groupLayoutIndex;
                indexToSlotTable[groupLayoutIndex] = srgLayoutSlot;

                ShaderResourceGroupVisibility srgVisibility;
                for (const auto& resourceBindInfo : srgInfo.m_bindingInfo.m_resourcesRegisterMap)
                {
                    srgVisibility.m_resourcesStageMask.insert({ resourceBindInfo.first, resourceBindInfo.second.m_shaderStageMask });
                }
                srgVisibility.m_constantDataStageMask = srgInfo.m_bindingInfo.m_constantDataBindingInfo.m_shaderStageMask;
                metalDescriptor->AddShaderResourceGroupVisibility(srgVisibility);
            }

            if (rootConstantsInfo.m_totalSizeInBytes > 0)
            {
                metalDescriptor->SetRootConstantBinding(RootConstantBinding{ rootConstantsInfo.m_registerId, rootConstantsInfo.m_spaceId });
            }

            metalDescriptor->SetBindingTables(slotToIndexTable, indexToSlotTable);
            return metalDescriptor->Finalize() == RHI::ResultCode::Success;
        }

        RHI::Ptr<RHI::ShaderStageFunction> ShaderPlatformInterface::CreateShaderStageFunction(const StageDescriptor& stageDescriptor)
        {
            RHI::Ptr<ShaderStageFunction> newShaderStageFunction = ShaderStageFunction::Create(RHI::ToRHIShaderStage(stageDescriptor.m_stageType));

            const Metal::ShaderSourceCode& sourceCode = stageDescriptor.m_sourceCode;

            if (!sourceCode.empty())
            {
                newShaderStageFunction->SetSourceCode(sourceCode);
            }
            
            const auto& byteCode = stageDescriptor.m_byteCode;
            const AZStd::string& entryFunctionName = stageDescriptor.m_entryFunctionName;
            newShaderStageFunction->SetByteCode(byteCode);
            newShaderStageFunction->SetEntryFunctionName(entryFunctionName);

            newShaderStageFunction->Finalize();
            return newShaderStageFunction;
        }

        bool ShaderPlatformInterface::IsShaderStageForRaster(RHI::ShaderHardwareStage shaderStageType) const
        {
            bool hasRasterProgram = false;

            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Vertex;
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

        RHI::ShaderPlatformInterface::HlslHeader ShaderPlatformInterface::GetHlslHeader(const AssetBuilderSDK::PlatformInfo& platform) const
        {
            if (platform.HasTag("mobile"))
            {
                return { IosPlatformShaderHeader };
            }
            return { MacPlatformShaderHeader };
        }

        const char* ShaderPlatformInterface::GetAzslHeader(const AssetBuilderSDK::PlatformInfo& platform) const
        {
            if(platform.HasTag("mobile"))
            {
                return IosAzslShaderHeader;
            }
            else
            {
                return MacAzslShaderHeader;
            }
        }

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
            if (!compileContext.m_pipelineLayout)
            {
                AZ_Error(MetalShaderPlatformName, false, "Metal shader compilation requires a pipeline layout.");
                return false;
            }

            AZStd::vector<char> shaderSourceCode;
            AZStd::vector<uint8_t> shaderByteCode;

            const bool includeDebugInfo = RHI::IsGraphicsDevModeEnabled() || BuildHasDebugInfo(shaderBuildArguments);

            const bool compiledSuccessfully = CompileHLSLShader(
                compileContext,
                stageTempFolder,
                entryPoint,
                shaderStage,
                shaderBuildArguments,
                shaderSourceCode,
                shaderByteCode,
                includeDebugInfo,
                outputDescriptor.m_byProducts);

            if (!compiledSuccessfully)
            {
                AZ_Error(MetalShaderPlatformName, false, "Failed to cross-compile HLSL shader to Metal");
                return false;
            }

            if (shaderByteCode.empty() || shaderSourceCode.empty())
            {
                AZ_Error(MetalShaderPlatformName, false, "Compiled shader for %s is invalid", compileContext.m_generatedHlslPath.c_str());
                return false;
            }

            outputDescriptor.m_stageType = shaderStage;
            outputDescriptor.m_byteCode = AZStd::move(shaderByteCode);
            outputDescriptor.m_entryFunctionName = entryPoint;
            if (includeDebugInfo)
            {
                outputDescriptor.m_sourceCode = AZStd::move(shaderSourceCode);
            }
            return true;
        }

        /* We cross compile to metal SL by going through following transformations
         *  DXC(HLSL)-->SPIR-V Cross(SPIR-V)-->MSL
         */
        bool ShaderPlatformInterface::CompileHLSLShader(
            const ShaderCompileContext& compileContext,
            const AZ::IO::Path& stageTempFolder,
            const AZStd::string& entryPoint,
            const RHI::ShaderHardwareStage shaderStage,
            const RHI::ShaderBuildArguments& shaderBuildArguments,
            AZStd::vector<char>& sourceMetalShader,
            AZStd::vector<uint8_t>& compiledByteCode,
            const bool includeDebugInfo,
            ByProducts& byProducts) const
        {
            const auto& shaderSourceFile = compileContext.m_generatedHlslPath.Native();
            const auto& dxcInputFile = compileContext.m_compilerInputPath;
            // Shader compiler executable
            const auto dxcRelativePath = RHI::GetDirectXShaderCompilerPath("Builders/DirectXShaderCompiler/bin/dxc");

            const char* profile = RHI::GetDxcTargetProfile(shaderStage);
            if (!IsShaderStageForRaster(shaderStage) && !IsShaderStageForCompute(shaderStage))
            {
                AZ_Error(MetalShaderPlatformName, false, "Unsupported shader stage");
                return false;
            }

            // For this approach we will be doing hlsl->spirv(through dxc) and spirv->metalSL(through spirv cross)
            // Output spirv file
            AZ::IO::Path outputPath(stageTempFolder);
            outputPath /= compileContext.GetStageProductStem(profile, entryPoint);
            const AZStd::string& outputPrefix = outputPath.Native();
            AZStd::string shaderMSLOutputFile = outputPrefix + ".metal";
            AZStd::string shaderSpirvOutputFile = outputPrefix + ".spirv";

            if (BuildHasDebugInfo(shaderBuildArguments))
            {
                // dump intermediate "true final HLSL" file (shadername.metal.shadersource.prepend)
                byProducts.AddFile(dxcInputFile.Native());
            }
            const auto params = RHI::ShaderBuildArguments::ListAsString(shaderBuildArguments.m_dxcArguments);
            //                                                      1.entry   3.config       5.hlsl-in
            //                                                          |   2.SM  |   4.output   |
            //                                                          |     |   |       |      |
            AZStd::string dxcCommandOptions = AZStd::string::format("-E %s -T %s %s -Fo \"%s\" \"%s\"",
                                                                    entryPoint.c_str(),            // 1
                                                                    profile,     // 2
                                                                    params.c_str(),                // 3
                                                                    shaderSpirvOutputFile.c_str(), // 4
                                                                    dxcInputFile.c_str());         // 5

            // Run dxc Compiler
            if (!RHI::ExecuteShaderCompiler(dxcRelativePath, dxcCommandOptions, shaderSourceFile, stageTempFolder.Native(), "DXC"))
            {
                AZ_Error(MetalShaderPlatformName, false, "DXC failed to create the spirv file");
                return false;
            }
            if (BuildHasDebugInfo(shaderBuildArguments))
            {
                byProducts.AddFile(shaderSpirvOutputFile);   // the spirv spit by DXC
            }

            // spirv cross compiler executable
            static const char* spirvCrossRelativePath = "Builders/SPIRVCross/spirv-cross";

            const auto userDefinedSpirvCrossAgs = RHI::ShaderBuildArguments::ListAsString(shaderBuildArguments.m_spirvCrossArguments);
            AZStd::string spirvCrossCommandOptions = AZStd::string::format("%s --output \"%s\" \"%s\"", userDefinedSpirvCrossAgs.c_str(), shaderMSLOutputFile.c_str(), shaderSpirvOutputFile.c_str());

            // Run spirv cross
            if (!RHI::ExecuteShaderCompiler(spirvCrossRelativePath, spirvCrossCommandOptions, shaderSpirvOutputFile, stageTempFolder.Native(), "SpirvCross"))
            {
                AZ_Error(MetalShaderPlatformName, false, "SPIRV-Cross failed to cross compile to metal source.");
                return false;
            }

            IO::FileIOStream outFileStream(shaderMSLOutputFile.data(), IO::OpenMode::ModeRead);
            if (!UpdateCompiledShader(
                    outFileStream, MetalShaderPlatformName, shaderMSLOutputFile.c_str(), sourceMetalShader,
                    static_cast<const PipelineLayoutDescriptor&>(*compileContext.m_pipelineLayout)))
            {
                return false;
            }

            if (BuildHasDebugInfo(shaderBuildArguments))
            {
                byProducts.AddFile(AZStd::move(shaderMSLOutputFile));   // .msl metal out of sv-cross
            }

            if (!CreateMetalLib(
                    MetalShaderPlatformName, outputPrefix, stageTempFolder.Native(), compiledByteCode, sourceMetalShader,
                    shaderBuildArguments, includeDebugInfo, shaderStage))
            {
                AZ_Error(MetalShaderPlatformName, false, "Failed to create bytecode");
                return false;
            }

            return true;
        }

        bool ShaderPlatformInterface::UpdateCompiledShader(
            AZ::IO::FileIOStream& fileStream,
            const char* platformName,
            const char* fileName,
            AZStd::vector<char>& compiledShader,
            const PipelineLayoutDescriptor& pipelineLayout) const
        {
            if (!fileStream.IsOpen())
            {
                AZ_Error(platformName, false, "Failed because the shader file \"%s\" could not be opened", fileName);
                return false;
            }
            if (!fileStream.CanRead())
            {
                AZ_Error(platformName, false, "Failed because the shader file \"%s\" could not be read", fileName);
                fileStream.Close();
                return false;
            }

            compiledShader.resize(fileStream.GetLength() + 1); // +1 to add end of string
            memset(compiledShader.data(), 0, fileStream.GetLength() + 1);
            fileStream.Read(fileStream.GetLength(), compiledShader.data());
            fileStream.Close();

            //Ensure that the argument buffer declaration in the shader matches the srg layout
            return AddUnusedResources(compiledShader, pipelineLayout);
        }

        bool ShaderPlatformInterface::CreateMetalLib(
            const char* platformName,
            const AZStd::string& outputPrefix,
            const AZStd::string& tempFolder,
            AZStd::vector<uint8_t>& compiledByteCode,
            AZStd::vector<char>& sourceMetalShader,
            const RHI::ShaderBuildArguments& shaderBuildArguments,
            const bool includeDebugInfo,
            RHI::ShaderHardwareStage shaderStageType) const
        {
            AZStd::string inputMetalFile = outputPrefix + ".metal";

            AZ::IO::FileIOStream sourceMtlfileStream(inputMetalFile.c_str(), AZ::IO::OpenMode::ModeWrite | AZ::IO::OpenMode::ModeBinary);
            if (!sourceMtlfileStream.IsOpen())
            {
                AZ_Error(platformName, false, "Failed because the shader file \"%s\" could not be opened", inputMetalFile.c_str());
                return false;
            }

            AZStd::string mtlSource = AZStd::string(sourceMetalShader.begin(), sourceMetalShader.end());
            UpdateMetalSource(mtlSource, shaderStageType);
            sourceMtlfileStream.Write(mtlSource.size(), mtlSource.data());
            sourceMtlfileStream.Close();

            AZStd::string outputAirFile = outputPrefix + ".air";
            AZStd::string outMetalLibFile = outputPrefix + ".metallib";

            //Convert to air file
            auto metalAirArguments = shaderBuildArguments.m_metalAirArguments;
            if (includeDebugInfo)
            {
                //Embed debug symbols into the bytecode
                RHI::ShaderBuildArguments::AppendArguments(metalAirArguments, { "-gline-tables-only", "-MO" });
            }
            
            const auto metalAirArgumentsStr = RHI::ShaderBuildArguments::ListAsString(metalAirArguments);
            const auto mslToAirCommandOptions = AZStd::string::format("%s \"%s\" -o \"%s\"", metalAirArgumentsStr.c_str(), inputMetalFile.c_str(), outputAirFile.c_str());
            if (!RHI::ExecuteShaderCompiler("/usr/bin/xcrun", mslToAirCommandOptions, inputMetalFile, tempFolder, "MslToAir"))
            {
                AZ_Error(MetalShaderPlatformName, false, "Failed to convert to AIR file %s", inputMetalFile.c_str());
                return false;
            }

            //convert to metallib
            const auto metalLibArgumentsStr = RHI::ShaderBuildArguments::ListAsString(shaderBuildArguments.m_metalLibArguments);
            const auto airToMetalLibCommandOptions = AZStd::string::format("%s \"%s\" -o \"%s\"", metalLibArgumentsStr.c_str(), outputAirFile.c_str(), outMetalLibFile.c_str());
            if (!RHI::ExecuteShaderCompiler("/usr/bin/xcrun", airToMetalLibCommandOptions, outputAirFile, tempFolder, "AirToMetallib"))
            {
                AZ_Error(MetalShaderPlatformName, false, "Failed to convert to metallib file");
                return false;
            }

            auto byteCode = RHI::LoadFileBytes(outMetalLibFile.c_str());
            if (!byteCode)
            {
                AZ_Error(MetalShaderPlatformName, false, "%s", byteCode.GetError().c_str());
                return false;
            }
            compiledByteCode = byteCode.TakeValue();

            return true;
        }
    
        void ShaderPlatformInterface::UpdateMetalSource(AZStd::string& metalSource, RHI::ShaderHardwareStage shaderStageType) const
        {
            // In order to support subpasses on Metal we need to be able to change the index for a color output in the fragment shader.
            // For example, you have 1 pass that is rendering to color0 and color1, and another pass rendering to also color0 and color1 (but
            // not to the same textures). If we merge the two passes, and both are sharing one color attachment, then we would have 3 color
            // attachments for both passes. Because of the rearrangement of the color attachments, the shaders of the second pass would need to
            // output to color1 and color2 for example, hence we would need to change the indices for the outputs that were specified in the shader.
            // Luckily Metal supports using function specialization for specifying the color index of an output at runtime.
            //
            // constant int colorAttachment0 [[function_constant(0)]];  <-------- This can be any index. Decided at runtime
            // constant int colorAttachment0_tmp = is_function_constant_defined(colorAttachment0) ? colorAttachment0 : 0;
            // constant int colorAttachment1 [[function_constant(1)]];  <-------- This can be any index. Decided at runtime
            // constant int colorAttachment1_tmp = is_function_constant_defined(colorAttachment1) ? colorAttachment1 : 1;
            // struct PSOut
            // {
            //     float4 m_color0 [[color(colorAttachment0_tmp)]];
            //     float4 m_color1 [[color(colorAttachment1_tmp)]];
            // };
            if(shaderStageType != RHI::ShaderHardwareStage::Fragment)
            {
                return;
            }
            
            // Base function constant id so it doesn't clash with function constant id's for shader options
            // We don't really care about the id because at runtime we use the name for updating the constant.
            constexpr int BaseFunctionConstantId = 1000;
            // We need a way to identify an input attachment from a normal color output (to transform it to a function specialization).
            // After SPIR-V cross they both look the same. We use an offset for input attachments to differentiate them.
            constexpr int BaseInputAttachmentId = 100;
            int functionConstantId = BaseFunctionConstantId;
            AZStd::bitset<RHI::Limits::Pipeline::AttachmentColorCountMax> foundColorAttachments;
            AZStd::bitset<RHI::Limits::Pipeline::AttachmentColorCountMax> foundInputAttachments;
            AZStd::string functionConstants = "\n";
            const char* colorFindString = "[[color(";
            const char* endFindString = ")";
            for(auto findPos = metalSource.find(colorFindString);
                findPos != AZStd::string::npos;
                findPos = metalSource.find(colorFindString, findPos + 1))
            {
                int colorIndex = -1;
                auto endColorPos = metalSource.find(endFindString, findPos);
                AZ_Assert(endColorPos != AZStd::string::npos, "Could not find end of [[color(X)]]");
                endColorPos += ::strlen(endFindString);
                size_t len = endColorPos - findPos;
                azsscanf(metalSource.substr(findPos, len).c_str(), "[[color(%d)", &colorIndex);
                AZ_Assert(colorIndex >= 0, "Invalid index for color attachment %d", colorIndex);
                AZStd::string constantString;
                int inputAttachmentIndex = colorIndex - BaseInputAttachmentId;
                if (colorIndex < BaseInputAttachmentId)
                {
                    constantString = AZStd::string::format("[[color(colorAttachment%d_tmp)", colorIndex);
                }
                else
                {
                    constantString = AZStd::string::format("[[color(inputAttachment%d_tmp)", inputAttachmentIndex);
                }
                metalSource.replace(findPos, len, constantString);
                // We use 2 constants. One is the function specialization, and the other is a normal constant that has a default value
                // since Metal doesn't support default values for function specialization.
                if (inputAttachmentIndex >= 0)
                {
                    if(!foundInputAttachments.test(inputAttachmentIndex))
                    {
                        functionConstants.append(AZStd::string::format("constant int inputAttachment%d [[function_constant(%d)]];\n", inputAttachmentIndex, functionConstantId));
                        functionConstants.append(AZStd::string::format("constant int inputAttachment%d_tmp = is_function_constant_defined(inputAttachment%d) ? inputAttachment%d : %d;\n", inputAttachmentIndex, inputAttachmentIndex, inputAttachmentIndex, inputAttachmentIndex));
                        functionConstantId++;
                        foundInputAttachments.set(inputAttachmentIndex);
                    }
                }
                else if (!foundColorAttachments.test(colorIndex))
                {
                    functionConstants.append(AZStd::string::format("constant int colorAttachment%d [[function_constant(%d)]];\n", colorIndex, functionConstantId));
                    functionConstants.append(AZStd::string::format("constant int colorAttachment%d_tmp = is_function_constant_defined(colorAttachment%d) ? colorAttachment%d : %d;\n", colorIndex, colorIndex, colorIndex, colorIndex));
                    functionConstantId++;
                    foundColorAttachments.set(colorIndex);
                }
                
            }
            
            if(foundColorAttachments.any())
            {
                // Insert the function specialization at the top of the shader
                AZStd::string startOfShaderTag = "using namespace metal;";
                const size_t startOfShaderPos = metalSource.find(startOfShaderTag);
                if (startOfShaderPos != AZStd::string::npos)
                {
                    metalSource.insert(startOfShaderPos + startOfShaderTag.length() + 1, functionConstants);
                }
            }
        }

        bool ShaderPlatformInterface::AddUnusedResources(AZStd::vector<char>& compiledShader, const PipelineLayoutDescriptor& pipelineLayout) const
        {
            AZStd::string finalMetalSLStr = AZStd::string(compiledShader.begin(), compiledShader.end());

            const uint32_t groupLayoutCount = static_cast<uint32_t>(pipelineLayout.GetShaderResourceGroupLayoutCount());
            AZStd::string constantBufferTempStructs = "\n";
            AZStd::string structuredBufferTempStructs = "\n";

            for (uint32_t groupLayoutIndex = 0; groupLayoutIndex < groupLayoutCount; ++groupLayoutIndex)
            {
                const auto slot = pipelineLayout.GetIndexToSlotTable()[groupLayoutIndex];
                const auto layoutIndex = pipelineLayout.GetShaderResourceGroupIndexFromBindingSlot(slot);
                const auto& groupLayout = *pipelineLayout.GetShaderResourceGroupLayout(layoutIndex);
                ArgBufferEntries entries;

                //Check if an argument buffer declaration exists for this srg layout.
                AZStd::string srgBuffer = AZStd::string::format("spvDescriptorSetBuffer%i", groupLayoutIndex);
                size_t startOfArgBufferPos = finalMetalSLStr.find(srgBuffer);
                if (startOfArgBufferPos == AZStd::string::npos)
                {
                    continue;
                }

                size_t endOfArgBufferPos = finalMetalSLStr.find("}", startOfArgBufferPos);
                AZStd::string fullArgBufferDeclarationStr = finalMetalSLStr.substr(startOfArgBufferPos,endOfArgBufferPos - startOfArgBufferPos + 1);

                // Keep one entry per register in binding order.
                if (!AddConstantBufferEntries(entries, groupLayout, constantBufferTempStructs, fullArgBufferDeclarationStr, groupLayoutIndex))
                {
                    AZ_Error(MetalShaderPlatformName, false, "Failed because adding constant buffer entries within AddUnusedResources failed");
                    return false;
                }

                if (!AddImageEntries(entries, groupLayout, fullArgBufferDeclarationStr))
                {
                    AZ_Error(MetalShaderPlatformName, false, "Failed because adding image entries within AddUnusedResources failed");
                    return false;
                }

                if (!AddSamplerEntries(entries, groupLayout, fullArgBufferDeclarationStr))
                {
                    AZ_Error(MetalShaderPlatformName, false, "Failed because adding static sampler entries within AddUnusedResources failed");
                    return false;
                }

                if (!AddBufferEntries(entries, groupLayout, structuredBufferTempStructs, fullArgBufferDeclarationStr, groupLayoutIndex))
                {
                    AZ_Error(MetalShaderPlatformName, false, "Failed because adding buffer entries within AddUnusedResources failed");
                    return false;
                }

                //Create a new spvDescriptorSetBuffer which matches the layout.
                AZStd::string newArgBufferLayoutStr = "\n";
                for (const auto& [registerId, declaration] : entries)
                {
                    newArgBufferLayoutStr.append("    ").append(declaration).push_back('\n');
                }

                //Replace the existing declaration with the new one just generated.
                //We look for '{' and '}' to find out boundaries of the argument buffer declaration to replace
                size_t startOfArgBufferBracketPos = finalMetalSLStr.find("{", startOfArgBufferPos) + 1;
                size_t endOfArgBufferBracketPos = finalMetalSLStr.find("}", startOfArgBufferBracketPos) - 1;
                finalMetalSLStr.replace(startOfArgBufferBracketPos, endOfArgBufferBracketPos - startOfArgBufferBracketPos, newArgBufferLayoutStr);
            }

            //Add dummy definitions of constant buffer and structured buffer types to the top of the file
            AZStd::string startOfShaderTag = "using namespace metal;";
            const size_t startOfShaderPos = finalMetalSLStr.find(startOfShaderTag);
            if (startOfShaderPos != AZStd::string::npos)
            {
                finalMetalSLStr.insert(startOfShaderPos + startOfShaderTag.length() + 1, constantBufferTempStructs);
                finalMetalSLStr.insert(startOfShaderPos + startOfShaderTag.length() + 1, structuredBufferTempStructs);
            }

            //spirv-cross introduced the keyword [[clang::optnone]] across shader functions which cancels all optimizations
            //for the tagged method. This is suppose to be tied to the keyword 'precise' but is contaminating areas outside its usage.
            //Removing this manually until a better solution is established.
            //GHI for ref - https://github.com/KhronosGroup/SPIRV-Cross/issues/1999
            finalMetalSLStr = AZStd::regex_replace(finalMetalSLStr, AZStd::regex("\\[\\[clang::optnone\\]\\]"), "");

            compiledShader = AZStd::vector<char>(finalMetalSLStr.begin(), finalMetalSLStr.end());
            return true;
        }

        bool ShaderPlatformInterface::AddConstantBufferEntries(
            ArgBufferEntries& entries,
            const RHI::ShaderResourceGroupLayout& groupLayout,
            AZStd::string& constantBufferTempStructs,
            AZStd::string& argBufferStr,
            uint32_t groupLayoutIndex) const
        {
            AZStd::span<const RHI::ShaderInputConstantDescriptor> shaderInputConstantList = groupLayout.GetShaderInputListForConstants();
            if (shaderInputConstantList.empty())
            {
                return true;
            }

            //Only need the information from the first element of the constant buffer.
            const RHI::ShaderInputConstantDescriptor& shaderInputConstant = shaderInputConstantList[0];

            uint32_t regId = shaderInputConstant.m_registerId;
            AZStd::string srgResource = AZStd::string::format("id(%i)", regId);

            size_t resourceStartPos = argBufferStr.find(srgResource);
            //Check if we need to create a dummy entry
            if (resourceStartPos == AZStd::string::npos)
            {
                uint32_t numElements = groupLayout.GetConstantDataSize()/sizeof(float);
                AZ_Assert(numElements > 0, "There needs to be atleast one element");
                /*
                 * Add dummy declaration of the type. It looks like this
                 *
                 * struct type_DummyStruct"regId"_DescSet"groupLayoutIndex"
                 * {
                 *     float dummyArray["numElements"];
                 * };
                 *
                 */
                constantBufferTempStructs += AZStd::string::format("struct type_DummyStruct%i_DescSet%i\n{\n    float dummyArray[%i];\n};\n", regId, groupLayoutIndex, numElements);

                 //Create the final resource entry to be added to the set
                AZStd::string dummyResource = AZStd::string::format("constant type_DummyStruct%i_DescSet%i* dummyConstantBuffer%i [[id(%i)]];", regId, groupLayoutIndex, regId, regId);
                entries.try_emplace(regId, AZStd::move(dummyResource));
                return true;
            }
            else
            {
                //Constant buffer should always be in the constant address space
                return AddExistingResourceEntry(entries, "constant type_ConstantBuffer", resourceStartPos, regId, argBufferStr);
            }
        }

        bool ShaderPlatformInterface::AddImageEntries(
            ArgBufferEntries& entries,
            const RHI::ShaderResourceGroupLayout& groupLayout,
            AZStd::string& argBufferStr) const
        {
            bool result = true;
            for (const RHI::ShaderInputImageDescriptor& shaderInputImage : groupLayout.GetShaderInputListForImages())
            {
                uint32_t regId = shaderInputImage.m_registerId;
                AZStd::string srgResource = AZStd::string::format("id(%i)", regId);

                const size_t resourceStartPos = argBufferStr.find(srgResource);
                //Check if we need to create a dummy entry
                if (resourceStartPos == AZStd::string::npos)
                {
                    AZStd::string textureType;
                    switch(shaderInputImage.m_type)
                    {
                        case RHI::ShaderInputImageType::Image1D:
                        {
                            textureType = "texture1d";
                            break;
                        }
                        case RHI::ShaderInputImageType::Image1DArray:
                        {
                            textureType = "texture1d_array";
                            break;
                        }
                        case RHI::ShaderInputImageType::Image2D:
                        {
                            textureType = "texture2d";
                            break;
                        }
                        case RHI::ShaderInputImageType::Image2DArray:
                        {
                            textureType = "texture2d_array";
                            break;
                        }
                        case RHI::ShaderInputImageType::Image2DMultisample:
                        {
                            textureType = "texture2d_ms";
                            break;
                        }
                        case RHI::ShaderInputImageType::Image3D:
                        {
                            textureType = "texture3d";
                            break;
                        }
                        case RHI::ShaderInputImageType::ImageCube:
                        {
                            textureType = "texturecube";
                            break;
                        }
                        case RHI::ShaderInputImageType::ImageCubeArray:
                        {
                            textureType = "texturecube_array";
                            break;
                        }
                        case RHI::ShaderInputImageType::SubpassInput:
                            // SubpassInputs do not use a texture. The value is read from the framebuffer directly.
                            continue;
                        default:
                        {
                            AZ_Assert(false, "Invalid texture type.");
                        }
                    }

                    //Create the resource entry to be added to the set. Handle arrays by checking the shaderInputImage.m_count
                    AZStd::string dummyResource;
                    if(shaderInputImage.m_count > 1)
                    {
                        dummyResource = AZStd::string::format("const array<%s<float>, %i> dummyImage%i [[id(%i)]];", textureType.c_str(), shaderInputImage.m_count, regId, regId);
                    }
                    else
                    {
                        dummyResource = AZStd::string::format("%s<float> dummyImage%i [[id(%i)]];", textureType.c_str(), regId, regId);
                    }
                    entries.try_emplace(regId, AZStd::move(dummyResource));
                }
                else
                {
                    bool isAdditionSuccessfull = AddExistingResourceEntry(entries, "texture", resourceStartPos, regId, argBufferStr);
                    if(!isAdditionSuccessfull)
                    {
                        //In metal depth textures use keyword depth2d/depth2d_array/depthcube/depthcube_array/depth2d_ms/depth2d_ms_array
                        isAdditionSuccessfull |= AddExistingResourceEntry(entries, "depth", resourceStartPos, regId, argBufferStr);
                    }
                    result &= isAdditionSuccessfull;
                }
            }
            return result;
        }

        bool ShaderPlatformInterface::ProcessSamplerEntry(
            ArgBufferEntries& entries,
            uint32_t regId,
            AZStd::string& argBufferStr,
            uint32_t samplercount) const
        {
            AZStd::string srgResource = AZStd::string::format("id(%i)", regId);

            const size_t resourceStartPos = argBufferStr.find(srgResource);
            //Check if we need to create a dummy entry
            if (resourceStartPos == AZStd::string::npos)
            {
                //Create the resource entry to be added to the set. Handle arrays by checking the samplercount
                AZStd::string dummyResource;
                if(samplercount > 1)
                {
                    dummyResource = AZStd::string::format("const array<sampler, %i> dummySampler%i [[id(%i)]];", samplercount, regId, regId);
                }
                else
                {
                    dummyResource = AZStd::string::format("sampler dummySampler%i [[id(%i)]];", regId, regId);
                }
                entries.try_emplace(regId, AZStd::move(dummyResource));
                return true;
            }
            else
            {
                return AddExistingResourceEntry(entries, "sampler", resourceStartPos, regId, argBufferStr);
            }
        }

        bool ShaderPlatformInterface::AddSamplerEntries(
            ArgBufferEntries& entries,
            const RHI::ShaderResourceGroupLayout& groupLayout,
            AZStd::string& argBufferStr) const
        {
            bool result = true;
            for (const RHI::ShaderInputStaticSamplerDescriptor& staticSampler : groupLayout.GetStaticSamplers())
            {
                result &= ProcessSamplerEntry(entries, staticSampler.m_registerId, argBufferStr, 0);
            }

            for (const RHI::ShaderInputSamplerDescriptor& dynamicSampler : groupLayout.GetShaderInputListForSamplers())
            {
                result &= ProcessSamplerEntry(entries, dynamicSampler.m_registerId, argBufferStr, dynamicSampler.m_count);
            }

            return result;
        }

        bool ShaderPlatformInterface::AddBufferEntries(
            ArgBufferEntries& entries,
            const RHI::ShaderResourceGroupLayout& groupLayout,
            AZStd::string& structuredBufferTempStructs,
            AZStd::string& argBufferStr,
            uint32_t groupLayoutIndex) const
        {
            bool result = true;
            for (const RHI::ShaderInputBufferDescriptor& shaderInputBuffer : groupLayout.GetShaderInputListForBuffers())
            {
                uint32_t regId = shaderInputBuffer.m_registerId;
                AZStd::string srgResource = AZStd::string::format("id(%i)", regId);

                size_t resourceStartPos = argBufferStr.find(srgResource);
                //Check if we need to create a dummy entry
                if (resourceStartPos == AZStd::string::npos)
                {
                    uint32_t numElements = shaderInputBuffer.m_strideSize/sizeof(float);
                    AZ_Assert(numElements > 0, "There needs to be atleast one element");
                    /*
                    * Add dummy declaration of the type. It looks like this
                    *
                    * struct DummySRG_"Name"_DescSet"groupLayoutIndex"
                    * {
                    *     float dummyArray["numElements"];
                    * };
                    *
                    * struct type_RWStructuredDummyBuffer"regId"_DescSet"groupLayoutIndex"
                    * {
                    *     DummySRG_"Name"_DescSet"groupLayoutIndex" _m0["shaderInputBuffer.m_count"];
                    * };
                    */
                    structuredBufferTempStructs += AZStd::string::format("struct DummySRG_%s_DescSet%i\n{\n    float dummyArray[%i];\n};\n", shaderInputBuffer.m_name.GetCStr(), groupLayoutIndex, numElements);
                    structuredBufferTempStructs += AZStd::string::format("struct type_RWStructuredDummyBuffer%i_DescSet%i\n{\n    DummySRG_%s_DescSet%i _m0[%i];\n};\n", regId, groupLayoutIndex, shaderInputBuffer.m_name.GetCStr(), groupLayoutIndex, shaderInputBuffer.m_count);

                    //Create the final resource entry to be added to the set
                    AZStd::string dummyResource;
                    switch(shaderInputBuffer.m_type)
                    {
                        case RHI::ShaderInputBufferType::Typed:
                        {
                            dummyResource = AZStd::string::format("texture_buffer<float> TypedDummyBuffer%i [[id(%i)]];", regId, regId);
                            break;
                        }
                        default:
                        {
                            dummyResource = AZStd::string::format("device type_RWStructuredDummyBuffer%i_DescSet%i* dummyStructuredBuffer%i [[id(%i)]];", regId, groupLayoutIndex, regId, regId);
                            break;
                        }
                    }
                    entries.try_emplace(regId, AZStd::move(dummyResource));
                }
                else
                {
                    bool entryAddedSuccessfully = false;
                    switch(shaderInputBuffer.m_type)
                    {
                        case RHI::ShaderInputBufferType::Structured:
                        {
                            switch(shaderInputBuffer.m_access)
                            {
                                case  RHI::ShaderInputBufferAccess::Read:
                                {
                                    entryAddedSuccessfully = AddExistingResourceEntry(entries, "device type_StructuredBuffer", resourceStartPos, regId, argBufferStr);
                                    break;
                                }
                                case RHI::ShaderInputBufferAccess::ReadWrite:
                                {
                                    entryAddedSuccessfully = AddExistingResourceEntry(entries, "device type_RWStructuredBuffer", resourceStartPos, regId, argBufferStr);
                                    break;
                                }
                            }
                            break;
                        }
                        case RHI::ShaderInputBufferType::Typed:
                        {
                            switch(shaderInputBuffer.m_access)
                            {
                                case RHI::ShaderInputBufferAccess::Read:
                                case RHI::ShaderInputBufferAccess::ReadWrite:
                                {
                                    entryAddedSuccessfully = AddExistingResourceEntry(entries, "texture_buffer", resourceStartPos, regId, argBufferStr);
                                    break;
                                }
                            }
                            break;
                        }
                        case RHI::ShaderInputBufferType::Raw:
                        {
                            switch(shaderInputBuffer.m_access)
                            {
                                case  RHI::ShaderInputBufferAccess::Read:
                                {
                                    entryAddedSuccessfully = AddExistingResourceEntry(entries, "device type_ByteAddressBuffer", resourceStartPos, regId, argBufferStr);
                                    break;
                                }
                                case RHI::ShaderInputBufferAccess::ReadWrite:
                                {
                                    entryAddedSuccessfully = AddExistingResourceEntry(entries, "device type_RWByteAddressBuffer", resourceStartPos, regId, argBufferStr);
                                    break;
                                }
                            }
                            break;
                        }
                        case RHI::ShaderInputBufferType::Constant:
                        {
                            entryAddedSuccessfully = AddExistingResourceEntry(entries, "constant type_ConstantBuffer", resourceStartPos, regId, argBufferStr);
                            break;
                        }
                    }
                    result = result && entryAddedSuccessfully;
                }
            }
            return result;
        }

        bool ShaderPlatformInterface::AddExistingResourceEntry(
            ArgBufferEntries& entries,
            const char* resourceStr,
            size_t resourceStartPos,
            uint32_t regId,
            AZStd::string& argBufferStr) const
        {
            size_t prevEndOfLine = argBufferStr.rfind("\n", resourceStartPos);
            size_t nextEndOfLine = argBufferStr.find("\n", resourceStartPos);
            size_t startOfEntryPos = argBufferStr.find(resourceStr, prevEndOfLine);

            //Check to see if a valid entry is found.
            if(startOfEntryPos == AZStd::string::npos || startOfEntryPos > nextEndOfLine)
            {
                AZ_Error(MetalShaderPlatformName, startOfEntryPos != AZStd::string::npos, "Entry-> %s not found within Descriptor set %s", resourceStr, argBufferStr.c_str());
                return false;
            }
            else
            {
                size_t endOfEntryPos = argBufferStr.find("\n", startOfEntryPos);
                AZ_Assert(endOfEntryPos != AZStd::string::npos, "Resource entry missing");

                entries.try_emplace(regId, argBufferStr, prevEndOfLine, endOfEntryPos - prevEndOfLine);
                return true;
            }
        }
    }
}
