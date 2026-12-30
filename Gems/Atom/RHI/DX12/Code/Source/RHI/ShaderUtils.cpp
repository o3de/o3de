/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <RHI/ShaderUtils.h>
#include <AzCore/std/ranges/ranges_algorithm.h>
#include <RHI/DX12.h>
#include <dxc/DxilContainer/DxilContainer.h>
#include <dxc/DxilHash/DxilHash.h>

namespace AZ::DX12
{
    // Only executable DXIL can be patched. Reflection and debug parts can contain the same constants.
    static bool GetProgramRange(ShaderByteCodeView bytes, size_t& firstBit, size_t& endBit)
    {
        if (bytes.size() < sizeof(hlsl::DxilContainerHeader) || bytes.size() > hlsl::DxilContainerMaxSize)
        {
            return false;
        }
        const auto* header = reinterpret_cast<const hlsl::DxilContainerHeader*>(bytes.data());
        if (header->HeaderFourCC != hlsl::DFCC_Container
            || header->Version.Major != hlsl::DxilContainerVersionMajor
            || header->ContainerSizeInBytes != bytes.size())
        {
            return false;
        }
        if (!header->PartCount || header->PartCount > (bytes.size() - sizeof(*header)) / sizeof(AZ::u32))
        {
            return false;
        }

        const auto* table = reinterpret_cast<const AZ::u32*>(header + 1);
        // The builder accepts only containers whose last part is the executable program.
        const AZ::u32 index = header->PartCount - 1;
        const size_t offset = table[index];
        if (offset < sizeof(*header) + header->PartCount * sizeof(AZ::u32) || offset % alignof(AZ::u32) != 0)
        {
            return false;
        }
        if (offset + sizeof(hlsl::DxilPartHeader) + sizeof(hlsl::DxilProgramHeader) > bytes.size())
        {
            return false;
        }

        const auto* part = hlsl::GetDxilContainerPart(header, index);
        if (part->PartFourCC != hlsl::DFCC_DXIL || offset + sizeof(*part) + part->PartSize != bytes.size())
        {
            return false;
        }

        const auto* program = reinterpret_cast<const hlsl::DxilProgramHeader*>(hlsl::GetDxilPartData(part));
        if (!hlsl::IsValidDxilProgramHeader(program, part->PartSize) || program->SizeInUint32 * sizeof(AZ::u32) != part->PartSize)
        {
            return false;
        }

        const size_t start = offset + sizeof(*part) + offsetof(hlsl::DxilProgramHeader, BitcodeHeader) + program->BitcodeHeader.BitcodeOffset;
        firstBit = start * 8;
        endBit = (start + program->BitcodeHeader.BitcodeSize) * 8;
        return start >= offset + sizeof(*part) + sizeof(*program) && endBit <= bytes.size() * 8;
    }

    ShaderByteCodeView ShaderUtils::PatchShaderFunction(
        const ShaderStageFunction& shaderFunction,
        const RHI::PipelineStateDescriptor& descriptor,
        AZStd::vector<ShaderByteCode>& patchedShaderContainer)
    {
        const ShaderByteCodeView original = shaderFunction.GetByteCode();
        if (!shaderFunction.UseSpecializationConstants())
        {
            return original;
        }

        size_t firstBit = 0;
        size_t endBit = 0;
        if (!GetProgramRange(original, firstBit, endBit))
        {
            AZ_Error("ShaderUtils", false, "Invalid DXIL program");
            return {};
        }

        ShaderByteCode patched(original.begin(), original.end());
        for (const auto& [id, bit] : shaderFunction.GetSpecializationOffsets())
        {
            const size_t patchEndBit = static_cast<size_t>(bit) + SpecializationEncodedBits;
            if (id >= SpecializationOptionCount || bit < firstBit || patchEndBit > endBit)
            {
                AZ_Error("ShaderUtils", false, "Invalid specialization constant ID %u or bit offset %u", id, bit);
                return {};
            }

            const auto constant = AZStd::ranges::find(descriptor.m_specializationData, id, &RHI::SpecializationConstant::m_id);
            if (constant == descriptor.m_specializationData.end())
            {
                AZ_Error("ShaderUtils", false, "Missing specialization constant %u", id);
                return {};
            }

            const AZ::u32 value = constant->m_value.GetIndex();
            const bool validInteger = constant->m_type == RHI::SpecializationType::Integer && value <= INT32_MAX;
            const bool validBool = constant->m_type == RHI::SpecializationType::Bool && value <= 1;
            if (!validInteger && !validBool)
            {
                AZ_Error("ShaderUtils", false, "Invalid type or value %u for specialization constant %u", value, id);
                return {};
            }

            if (!ReplaceSpecializationValue(patched, bit, SCSentinelValue + id, value))
            {
                AZ_Error("ShaderUtils", false, "Expected sentinel for specialization constant %u at bit %u", id, bit);
                return {};
            }
        }

        auto* header = reinterpret_cast<hlsl::DxilContainerHeader*>(patched.data());
        constexpr size_t start = offsetof(hlsl::DxilContainerHeader, Version);
        ComputeHashRetail(patched.data() + start, static_cast<AZ::u32>(patched.size() - start), header->Hash.Digest);
        return patchedShaderContainer.emplace_back(AZStd::move(patched));
    }
} // namespace AZ::DX12
