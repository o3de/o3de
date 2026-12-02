/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */
#pragma once

#include <AzCore/std/string/string.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/Memory/SystemAllocator.h>
#include <Atom/RPI.Edit/Shader/ShaderVariantListSourceData.h>

namespace AZ
{
    class ReflectContext;

    namespace ShaderBuilder
    {
        //! Stable ids in the same batch share a source uuid and its product sub-id space.
        inline constexpr uint32_t HashedVariantBatchSize = 30;

        //! One variant and its content hash, stored in both the full list and its batch.
        struct HashedVariantInfoSourceData
        {
            AZ_TYPE_INFO_WITH_NAME_DECL(HashedVariantInfoSourceData);

            static constexpr const char* Extension = "hashedvariantbatch";

            //! Hash combines all the data in @optionValues.
            static size_t HashCombineShaderOptionValues(size_t startingHash, const AZ::RPI::ShaderOptionValuesSourceData& optionValues);

            //! Hash combines the result of a previous call to HashCombineShaderOptionValues, which is passed to this function
            //! in @optionValuesHash argument, with the rest of the data in @variantInfo.
            static size_t CalculateHash(size_t optionValuesHash, const AZ::RPI::ShaderVariantListSourceData::VariantInfo& variantInfo);

            //! Same as above, but uses this.m_variantInfo and stores the result in this.m_hash.
            void CalculateHash(size_t optionValuesHash);

            AZ::RPI::ShaderVariantListSourceData::VariantInfo m_variantInfo;
            size_t m_hash = 0; // Hash of all the data in m_variantInfo
        };

        //! ShaderVariantListBuilder writes the full list for the variant tree and a batch for each group of stable ids.
        struct HashedVariantListSourceData
        {
            AZ_TYPE_INFO_WITH_NAME_DECL(HashedVariantListSourceData);
            AZ_CLASS_ALLOCATOR(HashedVariantListSourceData, AZ::SystemAllocator);

            static constexpr const char* Extension = "hashedvariantlist";
            static constexpr uint32_t SubId = 0;

            static void Reflect(ReflectContext* context);

            //! Absolute path of the .shader file, preserving case for case-sensitive file systems.
            AZStd::string m_shaderPath;

            AZStd::vector<HashedVariantInfoSourceData> m_hashedVariants;
        };

    } // namespace ShaderBuilder
} // namespace AZ
