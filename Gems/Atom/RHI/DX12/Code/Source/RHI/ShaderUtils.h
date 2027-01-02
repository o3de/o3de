/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */
#pragma once

#include <AzCore/std/containers/span.h>
#include <Atom/RHI/PipelineStateDescriptor.h>
#include <Atom/RHI.Reflect/DX12/ShaderStageFunction.h>

namespace AZ::DX12
{
    // The builder reserves one five-group VBR8 integer per live specialization id.
    constexpr AZ::u32 SpecializationOptionCount = static_cast<AZ::u32>(~SCSentinelMask) + 1;
    constexpr AZ::u32 SpecializationEncodedBits = 40;

    namespace ShaderUtils
    {
        // DXC's writer sign-rotates i32 and writes seven payload bits per VBR8 group.
        constexpr AZ::u64 EncodeSpecializationValue(AZ::u32 value)
        {
            AZ::u64 bits = static_cast<AZ::u64>(value) << 1;
            AZ::u64 encoded = 0x80808080;
            for (AZ::u32 group = 0; group < SpecializationEncodedBits / 8; ++group)
            {
                encoded |= (bits & 0x7f) << (8 * group);
                bits >>= 7;
            }
            return encoded;
        }

        inline bool ReplaceSpecializationValue(AZStd::span<AZ::u8> bytes, AZ::u32 bit, AZ::u32 expected, AZ::u32 value)
        {
            AZ::u8* location = bytes.data() + bit / 8;
            const AZ::u32 shift = bit % 8;
            const size_t count = SpecializationEncodedBits / 8 + (shift != 0);
            AZ::u64 word = 0;
            memcpy(&word, location, count);
            constexpr AZ::u64 mask = (1ull << SpecializationEncodedBits) - 1;
            if (((word >> shift) & mask) != EncodeSpecializationValue(expected))
            {
                return false;
            }
            word = (word & ~(mask << shift)) | (EncodeSpecializationValue(value) << shift);
            memcpy(location, &word, count);
            return true;
        }

        //! Returns the original bytecode or stores a specialized copy in patchedShaderContainer.
        //! An empty view indicates invalid specialization data.
        ShaderByteCodeView PatchShaderFunction(
            const ShaderStageFunction& shaderFunction,
            const RHI::PipelineStateDescriptor& descriptor,
            AZStd::vector<ShaderByteCode>& patchedShaderContainer);
    }
} // namespace AZ::DX12
