/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <RHI.Builders/ShaderPlatformInterface.h>
#include <Atom/RHI.Edit/DxcCompiler.h>
#include <Atom/RHI.Edit/Utils.h>
#include <Atom/RHI.Reflect/DX12/PipelineLayoutDescriptor.h>
#include <Atom/RHI.Reflect/DX12/ShaderStageFunction.h>
#include <Atom/RHI/RHIUtils.h>
#include <RHI/ShaderUtils.h>

#include <AzCore/IO/Path/Path.h>
#include <AzCore/PlatformIncl.h>
#include <AzCore/Utils/Utils.h>
#include <AzCore/std/containers/array.h>
#include <AzCore/std/containers/unordered_map.h>

#include <dxc/DxilContainer/DxilContainer.h>
AZ_PUSH_DISABLE_WARNING_MSVC(4702)
#include <llvm/Bitcode/BitstreamReader.h>
AZ_POP_DISABLE_WARNING_MSVC
#include <llvm/Bitcode/LLVMBitCodes.h>
#include <llvm/Bitcode/ReaderWriter.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/raw_ostream.h>

namespace AZ
{
    namespace DX12
    {
        static const char* DX12ApiName = "dx12";
        static const char* DX12ShaderPlatformName = "DX12ShaderPlatform";
        static const char* PlatformShaderHeader = "Builders/ShaderHeaders/Platform/Windows/DX12/PlatformHeader.hlsli";
        static const char* AzslShaderHeader = "Builders/ShaderHeaders/Platform/Windows/DX12/AzslcHeader.azsli";

        ShaderPlatformInterface::ShaderPlatformInterface(uint32_t apiUniqueIndex)
            : RHI::ShaderPlatformInterface(apiUniqueIndex), m_apiName{ DX12ApiName }
        {
        }

        RHI::APIType ShaderPlatformInterface::GetAPIType() const
        {
            return RHI::APIType{ DX12ApiName };
        }

        AZ::Name ShaderPlatformInterface::GetAPIName() const
        {
            return m_apiName;
        }

        RHI::Ptr<RHI::ShaderStageFunction> ShaderPlatformInterface::CreateShaderStageFunction(const StageDescriptor& stageDescriptor)
        {
            RHI::Ptr<ShaderStageFunction> newShaderStageFunction =  ShaderStageFunction::Create(RHI::ToRHIShaderStage(stageDescriptor.m_stageType));

            const auto& byteCode = stageDescriptor.m_byteCode;
            const int byteCodeIndex = 0;
            newShaderStageFunction->SetByteCode(byteCodeIndex, byteCode);

            newShaderStageFunction->SetSpecializationOffsets(byteCodeIndex, stageDescriptor.m_specializationOffsets);
            newShaderStageFunction->Finalize();

            return newShaderStageFunction;
        }

        bool ShaderPlatformInterface::IsShaderStageForRaster(RHI::ShaderHardwareStage shaderStageType) const
        {
            bool hasRasterProgram = false;

            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Vertex;
            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Fragment;
            hasRasterProgram |= shaderStageType == RHI::ShaderHardwareStage::Geometry;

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
            return PipelineLayoutDescriptor::Create();
        }

        bool ShaderPlatformInterface::BuildPipelineLayoutDescriptor(
            RHI::Ptr<RHI::PipelineLayoutDescriptor> pipelineLayoutDescriptorBase,
            const ShaderResourceGroupInfoList& srgInfoList,
            const RootConstantsInfo& rootConstantsInfo,
            const RHI::ShaderBuildArguments& shaderBuildArguments)
        {
            PipelineLayoutDescriptor* pipelineLayoutDescriptor = azrtti_cast<PipelineLayoutDescriptor*>(pipelineLayoutDescriptorBase.get());
            AZ_Assert(pipelineLayoutDescriptor, "PipelineLayoutDescriptor should have been created by now");

            const bool dxcDisableOptimizations = RHI::ShaderBuildArguments::HasArgument(shaderBuildArguments.m_dxcArguments, "-Od");
            for (const ShaderResourceGroupInfo& srgInfo : srgInfoList)
            {
                ShaderResourceGroupVisibility srgVisibility;
                // Copy the resources binding info so we can erase the static samplers 
                // while adding them to the m_staticSamplersShaderStageMask list.
                // Each static sampler has it's own visibility. All other resources share the same visibility mask.
                auto resourcesBindingInfo = srgInfo.m_bindingInfo.m_resourcesRegisterMap;
                for (const RHI::ShaderInputStaticSamplerDescriptor& staticSamplerDescriptor : srgInfo.m_layout->GetStaticSamplers())
                {
                    auto findIt = resourcesBindingInfo.find(staticSamplerDescriptor.m_name);
                    if (findIt != resourcesBindingInfo.end())
                    {
                        // Erase the static sampler from the resource list so we don't use it when calculating
                        // the descriptor table shader stage mask.
                        resourcesBindingInfo.erase(findIt);
                    }
                    else
                    {
                        AZ_Error(DX12ShaderPlatformName, false, "Could not find binding info for static sampler '%s'", staticSamplerDescriptor.m_name.GetCStr());
                        return false;
                    }
                }

                if (dxcDisableOptimizations)
                {
                    // When optimizations are disabled (-Od), all resources declared in the source file are available to all stages
                    // (when enabled only the resources which are referenced in a stage are bound to the stage)
                    srgVisibility.m_descriptorTableShaderStageMask = RHI::ShaderStageMask::All;                    
                }
                else
                {
                    for (const auto& bindInfo : resourcesBindingInfo)
                    {
                        srgVisibility.m_descriptorTableShaderStageMask |= bindInfo.second.m_shaderStageMask;
                    }

                    srgVisibility.m_descriptorTableShaderStageMask |= srgInfo.m_bindingInfo.m_constantDataBindingInfo.m_shaderStageMask;
                }

                pipelineLayoutDescriptor->AddShaderResourceGroupVisibility(srgVisibility);

                if (rootConstantsInfo.m_totalSizeInBytes > 0)
                {
                    AZ_Assert((rootConstantsInfo.m_totalSizeInBytes % 4) == 0, "Inline constant size is not a multiple of 32 bit");
                    pipelineLayoutDescriptor->SetRootConstantBinding(RootConstantBinding{ rootConstantsInfo.m_totalSizeInBytes / 4, rootConstantsInfo.m_registerId, rootConstantsInfo.m_spaceId });
                }           
            }

            return pipelineLayoutDescriptor->Finalize() == RHI::ResultCode::Success;
        }

        RHI::ShaderPlatformInterface::HlslHeader ShaderPlatformInterface::GetHlslHeader(const AssetBuilderSDK::PlatformInfo&) const
        {
            return { PlatformShaderHeader, true };
        }

        const char* ShaderPlatformInterface::GetAzslHeader(const AssetBuilderSDK::PlatformInfo& platform) const
        {
            AZ_UNUSED(platform);
            return AzslShaderHeader;
        }

        using SpecializationMarkers = AZStd::unordered_map<AZ::u32, llvm::ConstantInt*>;
        constexpr AZ::u32 RootBlock = ~0u;

        // The second call, with zero, prevents DXC from propagating a single argument through noinline.
        // Replace calls only to the exact identity function emitted by AZSLc.
        static bool LowerOptions(llvm::Function& helper, bool isLibrary, SpecializationMarkers& markers)
        {
            llvm::Module& module = *helper.getParent();
            if (helper.arg_size() != 1 || !helper.getReturnType()->isIntegerTy(32) || helper.size() != 1)
            {
                return false;
            }
            const auto* ret = llvm::dyn_cast<llvm::ReturnInst>(helper.front().getTerminator());
            if (!ret || ret->getReturnValue() != &*helper.arg_begin())
            {
                return false;
            }

            AZStd::array<llvm::GlobalVariable*, SpecializationOptionCount> globals{};
            bool anchor = false;
            while (!helper.use_empty())
            {
                auto* call = llvm::dyn_cast<llvm::CallInst>(*helper.user_begin());
                if (!call || call->getCalledFunction() != &helper)
                {
                    return false;
                }
                auto* arg = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(0));
                if (!arg)
                {
                    return false;
                }

                // -Od keeps calls for unused global initializers. They have no operand to patch.
                if (call->use_empty())
                {
                    call->eraseFromParent();
                    continue;
                }

                llvm::Value* replacement = arg;
                const AZ::u64 value = arg->getZExtValue();
                if (!value)
                {
                    // Keep the subtraction. A literal sentinel used as an array index fails DXIL bounds validation.
                    anchor = true;
                }
                else if (value <= SpecializationOptionCount)
                {
                    const AZ::u32 id = static_cast<AZ::u32>(value - 1);
                    auto*& marker = markers[id];
                    if (!marker)
                    {
                        // LLVM shares equal integers. Keep the ID in the low byte and skip any authored value.
                        AZ::u32 tag = SCSentinelValue + id;
                        do
                        {
                            if (tag > INT32_MAX)
                            {
                                return false;
                            }
                            marker = llvm::ConstantInt::get(llvm::Type::getInt32Ty(module.getContext()), tag);
                            tag += SpecializationOptionCount;
                        } while (!marker->use_empty() || marker->isUsedByMetadata());
                    }
                    replacement = marker;
                    if (isLibrary)
                    {
                        // LLVM writes function-local constants once per export. Share one patch location across all exports.
                        if (!globals[id])
                        {
                            globals[id] = new llvm::GlobalVariable(module, marker->getType(), true, llvm::GlobalValue::InternalLinkage, marker);
                        }
                        replacement = new llvm::LoadInst(globals[id], "", call);
                    }
                }
                else
                {
                    return false;
                }
                call->replaceAllUsesWith(replacement);
                call->eraseFromParent();
            }

            // The library's RDAT function table still describes the helper, even after its calls have been lowered.
            if (!isLibrary)
            {
                helper.eraseFromParent();
            }

            // DXC can cancel the common zero call when comparing or subtracting two options.
            return anchor || markers.size() != 1;
        }

        // A literal record code consumes no bits, so the VBR8 operand starts at the record's first bit.
        static bool HasSingleVbr8Operand(const llvm::BitCodeAbbrev& format)
        {
            if (format.getNumOperandInfos() != 2 || !format.getOperandInfo(0).isLiteral())
            {
                return false;
            }
            const llvm::BitCodeAbbrevOp& operand = format.getOperandInfo(1);
            if (operand.isLiteral() || operand.getEncoding() != llvm::BitCodeAbbrevOp::VBR)
            {
                return false;
            }
            return operand.getEncodingData() == 8;
        }

        static bool ReadConstant(
            llvm::BitstreamCursor& cursor,
            AZ::u32 abbreviation,
            AZ::u32 int32Type,
            bool& isInt32,
            AZ::u64 base,
            const SpecializationMarkers& markers,
            ShaderStageFunction::SpecializationOffsets& offsets)
        {
            const AZ::u64 start = cursor.GetCurrentBitNo();
            llvm::SmallVector<AZ::u64, 4> values;
            const AZ::u32 code = cursor.readRecord(abbreviation, values);
            if (code == llvm::bitc::CST_CODE_SETTYPE)
            {
                if (values.size() != 1)
                {
                    return false;
                }
                isInt32 = values[0] == int32Type;
                return true;
            }
            if (!isInt32 || code != llvm::bitc::CST_CODE_INTEGER)
            {
                return true;
            }

            // Markers are positive integers. DXC stores the sign in the low bit.
            if (values.size() != 1 || (values[0] & 1))
            {
                return true;
            }

            const AZ::u64 tag = values[0] >> 1;
            const AZ::u32 id = static_cast<AZ::u32>(tag & ~SCSentinelMask);
            const auto marker = markers.find(id);
            if (marker == markers.end() || marker->second->getZExtValue() != tag)
            {
                return true;
            }
            if (start + base > UINT32_MAX
                || abbreviation < llvm::bitc::FIRST_APPLICATION_ABBREV
                || !HasSingleVbr8Operand(*cursor.getAbbrev(abbreviation)))
            {
                return false;
            }
            if (cursor.GetCurrentBitNo() - start != SpecializationEncodedBits)
            {
                return false;
            }
            return offsets.emplace(id, static_cast<AZ::u32>(base + start)).second;
        }

        static bool ReadBlock(
            llvm::BitstreamCursor& cursor,
            AZ::u32 block,
            AZ::u32& int32Type,
            AZ::u64 base,
            const SpecializationMarkers& markers,
            ShaderStageFunction::SpecializationOffsets& offsets)
        {
            AZ::u32 nextType = 0;
            bool isInt32 = true; // LLVM starts each constants block with i32 until SETTYPE changes it.
            while (!cursor.AtEndOfStream())
            {
                const llvm::BitstreamEntry entry = cursor.advance();
                if (entry.Kind == llvm::BitstreamEntry::EndBlock)
                {
                    return true;
                }
                if (entry.Kind == llvm::BitstreamEntry::SubBlock)
                {
                    if (entry.ID == llvm::bitc::BLOCKINFO_BLOCK_ID)
                    {
                        if (cursor.ReadBlockInfoBlock())
                        {
                            return false;
                        }
                    }
                    else if (entry.ID == llvm::bitc::MODULE_BLOCK_ID
                        || entry.ID == llvm::bitc::TYPE_BLOCK_ID_NEW
                        || entry.ID == llvm::bitc::FUNCTION_BLOCK_ID
                        || entry.ID == llvm::bitc::CONSTANTS_BLOCK_ID)
                    {
                        if (cursor.EnterSubBlock(entry.ID))
                        {
                            return false;
                        }
                        if (!ReadBlock(cursor, entry.ID, int32Type, base, markers, offsets))
                        {
                            return false;
                        }
                    }
                    else if (cursor.SkipBlock())
                    {
                        return false;
                    }
                    continue;
                }
                if (entry.Kind != llvm::BitstreamEntry::Record)
                {
                    return false;
                }
                if (block == llvm::bitc::TYPE_BLOCK_ID_NEW)
                {
                    llvm::SmallVector<AZ::u64, 4> values;
                    const AZ::u32 code = cursor.readRecord(entry.ID, values);
                    if (code == llvm::bitc::TYPE_CODE_INTEGER && values.size() == 1 && values[0] == 32)
                    {
                        int32Type = nextType;
                    }
                    if (code != llvm::bitc::TYPE_CODE_NUMENTRY && code != llvm::bitc::TYPE_CODE_STRUCT_NAME)
                    {
                        ++nextType;
                    }
                    continue;
                }
                if (block != llvm::bitc::CONSTANTS_BLOCK_ID)
                {
                    cursor.skipRecord(entry.ID);
                    continue;
                }
                if (!ReadConstant(cursor, entry.ID, int32Type, isInt32, base, markers, offsets))
                {
                    return false;
                }
            }
            return block == RootBlock;
        }

        // Lower AZSLc option calls and record the bit offset of each live DXIL integer operand.
        static bool PrepareSpecialization(
            AZStd::vector<AZ::u8>& bytes,
            ShaderStageFunction::SpecializationOffsets& offsets)
        {
            auto* header = hlsl::IsDxilContainerLike(bytes.data(), bytes.size());
            if (!header
                || !hlsl::IsValidDxilContainer(header, bytes.size())
                || header->ContainerSizeInBytes != bytes.size())
            {
                return false;
            }
            const auto* part = hlsl::GetDxilPartByType(header, hlsl::DFCC_DXIL);
            if (!part || hlsl::GetDxilContainerPart(header, header->PartCount - 1) != part)
            {
                return false;
            }
            const auto* program = reinterpret_cast<const hlsl::DxilProgramHeader*>(hlsl::GetDxilPartData(part));
            if (!hlsl::IsValidDxilProgramHeader(program, part->PartSize)
                || program->SizeInUint32 * sizeof(AZ::u32) != part->PartSize
                || program->BitcodeHeader.BitcodeOffset < sizeof(hlsl::DxilBitcodeHeader))
            {
                return false;
            }

            const char* data = nullptr;
            AZ::u32 length = 0;
            hlsl::GetDxilProgramBitcode(program, &data, &length);

            llvm::LLVMContext context;
            auto parsed = llvm::parseBitcodeFile(llvm::MemoryBufferRef(llvm::StringRef(data, length), "shader"), context);
            if (!parsed)
            {
                AZ_Error("DXIL", false, "Could not read the DXIL module");
                return false;
            }

            auto* helper = (*parsed)->getFunction("\1?__azsl$option@@YAHH@Z");
            if (!helper)
            {
                for (const llvm::Function& function : **parsed)
                {
                    if (function.getName().find("__azsl$option") != llvm::StringRef::npos)
                    {
                        AZ_Error("DXIL", false, "Unexpected AZSLc specialization helper signature");
                        return false;
                    }
                }
                return true;
            }

            // Even without live options, -Od may have emitted calls for unused initializers.
            SpecializationMarkers markers;
            const bool isLibrary = hlsl::GetVersionShaderType(program->ProgramVersion) == hlsl::DXIL::ShaderKind::Library;
            if (!LowerOptions(*helper, isLibrary, markers))
            {
                AZ_Error("DXIL", false, "Could not lower the AZSLc specialization helper");
                return false;
            }

            llvm::SmallVector<char, 0> binary;
            llvm::raw_svector_ostream output(binary);
            llvm::WriteBitcodeToFile(parsed->get(), output);
            output.flush();
            const auto* start = reinterpret_cast<const AZ::u8*>(binary.data());
            llvm::BitstreamReader reader(start, start + binary.size());
            llvm::BitstreamCursor cursor(reader);
            if (!llvm::isRawBitcode(start, start + binary.size()))
            {
                return false;
            }
            cursor.JumpToBit(32); // Skip the raw LLVM bitcode signature checked above.
            const size_t prefix = reinterpret_cast<const AZ::u8*>(program) - bytes.data();
            const size_t bitcodeOffset = prefix + sizeof(hlsl::DxilProgramHeader);
            if (binary.size() % 4 || bitcodeOffset + binary.size() > hlsl::DxilContainerMaxSize)
            {
                AZ_Error("DXIL", false, "Invalid size for the rewritten DXIL program");
                return false;
            }
            AZ::u32 int32Type = ~0u;
            if (!ReadBlock(cursor, RootBlock, int32Type, bitcodeOffset * 8, markers, offsets) || offsets.size() != markers.size())
            {
                AZ_Error("DXIL", false, "Expected one distinct VBR8 operand for each live specialization constant");
                return false;
            }

            // Retain reflection, debug identity, root signature, signatures and pipeline state validation.
            // Only the final DXIL program changes. Reacquire pointers after resizing.
            const AZ::u32 version = program->ProgramVersion;
            const AZ::u32 dxilVersion = program->BitcodeHeader.DxilVersion;
            bytes.resize(bitcodeOffset + binary.size());
            header = reinterpret_cast<hlsl::DxilContainerHeader*>(bytes.data());
            header->ContainerSizeInBytes = static_cast<AZ::u32>(bytes.size());
            header->Hash = {};
            auto* updated = hlsl::GetDxilContainerPart(header, header->PartCount - 1);
            updated->PartSize = static_cast<AZ::u32>(sizeof(hlsl::DxilProgramHeader) + binary.size());
            hlsl::InitProgramHeader(
                *reinterpret_cast<hlsl::DxilProgramHeader*>(hlsl::GetDxilPartData(updated)),
                version, dxilVersion, static_cast<AZ::u32>(binary.size()));
            memcpy(bytes.data() + bitcodeOffset, binary.data(), binary.size());

            // Restore the runtime sentinel only at the verified operand, leaving colliding literals untouched.
            for (const auto& [id, marker] : markers)
            {
                const AZ::u32 tag = static_cast<AZ::u32>(marker->getZExtValue());
                if (tag != SCSentinelValue + id && !ShaderUtils::ReplaceSpecializationValue(bytes, offsets.at(id), tag, SCSentinelValue + id))
                {
                    return false;
                }
            }
            if (!hlsl::IsValidDxilContainer(header, bytes.size()))
            {
                return false;
            }
            return RHI::ValidateDxilWithDxc(bytes);
        }

        bool ShaderPlatformInterface::CompilePlatformInternal(
            [[maybe_unused]] const AssetBuilderSDK::PlatformInfo& platform,
            const ShaderCompileContext& compileContext,
            const AZStd::string& entryPoint,
            RHI::ShaderHardwareStage shaderStage,
            [[maybe_unused]] const AZ::IO::Path& stageTempFolder,
            StageDescriptor& outputDescriptor,
            const RHI::ShaderBuildArguments& shaderBuildArguments,
            const bool useSpecializationConstants) const
        {
            const char* profile = RHI::GetDxcTargetProfile(shaderStage);
            if (!profile)
            {
                return false;
            }
            AZStd::string_view selectedEntry;
            if (shaderStage != RHI::ShaderHardwareStage::RayTracing)
            {
                selectedEntry = entryPoint;
            }
            const bool debug = !compileContext.m_sourceDigest.empty();
            auto args = shaderBuildArguments.m_dxcArguments;
            if (RHI::IsGraphicsDevModeEnabled() || BuildHasDebugInfo(shaderBuildArguments))
            {
                RHI::ShaderBuildArguments::AppendArguments(args, { "-Zi", "-Zss", "-Od" });
            }
            AZStd::string stem;
            IO::Path pdbPath;
            if (debug)
            {
                stem = compileContext.GetStageProductStem(profile, selectedEntry);
                const auto identity = Uuid::CreateName(compileContext.m_sourceDigest + stem).ToFixedString(false, false);
                pdbPath = compileContext.m_compilerInputPath.ParentPath();
                pdbPath /= identity;
                pdbPath.ReplaceExtension("pdb");
                args.emplace_back("-Fd");
                args.push_back(pdbPath.Native());
            }

            RHI::DxcOutput output;
            const RHI::DxcRequest request = {
                .m_source = compileContext.m_compilerInputPath,
                .m_stage = shaderStage,
                .m_entryPoint = selectedEntry,
                .m_arguments = args,
                .m_target = RHI::DxcTarget::Dxil,
                .m_disassemble = debug,
            };
            if (!RHI::CompileDxc(request, output))
            {
                return false;
            }

            ShaderStageFunction::SpecializationOffsets offsets;
            if (useSpecializationConstants && !PrepareSpecialization(output.m_byteCode, offsets))
            {
                AZ_Error(DX12ShaderPlatformName, false, "DXIL specialization failed for %s (%s)", compileContext.m_generatedHlslPath.c_str(), profile);
                return false;
            }

            if (debug)
            {
                if (output.m_symbols.empty())
                {
                    return false;
                }
                if (!AZ::Utils::WriteFile(output.m_symbols, pdbPath.Native()))
                {
                    return false;
                }

                if (!outputDescriptor.m_byProducts.PublishListingText(output.m_listing, compileContext, stem + ".dxil.txt"))
                {
                    return false;
                }
                outputDescriptor.m_byProducts.AddFile(pdbPath.Native(), stem + ".pdb");
                outputDescriptor.m_byProducts.m_dynamicBranchCount = aznumeric_cast<AZ::u32>(RHI::RegexCount(output.m_listing, "^ *(br|indirectbr|switch) "));
            }
            outputDescriptor.m_stageType = shaderStage;
            outputDescriptor.m_byteCode = AZStd::move(output.m_byteCode);
            outputDescriptor.m_specializationOffsets = AZStd::move(offsets);
            return true;
        }
    }
}
