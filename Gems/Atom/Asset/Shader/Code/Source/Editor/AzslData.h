/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Atom/RHI.Reflect/Handle.h>
#include <Atom/RHI.Reflect/ShaderResourceGroupLayoutDescriptor.h>
#include <Atom/RHI.Reflect/ShaderStages.h>
#include <Atom/RPI.Reflect/Shader/ShaderAsset.h>
#include <Atom/RPI.Reflect/Shader/ShaderCommonTypes.h>

#include <AzCore/std/containers/map.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/std/containers/vector.h>
#include <AzCore/std/optional.h>
#include <AzCore/std/string/string.h>

#include <CommonFiles/CommonTypes.h>

namespace AZ
{
    namespace ShaderBuilder
    {
        using ConstantBufferContainer = AZStd::vector<ConstantBufferData>;
        using StructContainer = AZStd::vector<StructData>;
        using SamplerContainer = AZStd::vector<SamplerSrgData>;
        using TextureContainer = AZStd::vector<TextureSrgData>;
        using BufferContainer = AZStd::vector<BufferSrgData>;
        using SrgConstantContainer = AZStd::vector<SrgConstantData>;

        struct SrgData
        {
            //friend bool operator == (const SrgData&, const SrgData&);

            AZStd::string m_name;
            AZStd::string m_containingFileName;

            // One SRG contains the ShaderVariantKey fallback structure
            // A size greater than 0 indicates that this SRG data is designated as fallback
            Name                    m_fallbackName;
            uint32_t                m_fallbackSize = 0;

            RHI::Handle<uint32_t>   m_bindingSlot;

            ConstantBufferContainer m_constantBuffers;
            SamplerContainer        m_samplers;
            StructContainer         m_structs;
            TextureContainer        m_textures;
            BufferContainer         m_buffers;
            SrgConstantContainer    m_srgConstantData;
            uint32_t                m_srgConstantDataRegisterId = RHI::UndefinedRegisterSlot;
            uint32_t                m_srgConstantDataSpaceId = RHI::UndefinedRegisterSlot;
        };

        struct ShaderEntryPoint
        {
            RPI::ShaderStageType m_type{};
            AZStd::optional<RHI::ShaderStageAttributeMap> m_attributes; //!< A reflected layout may have no attributes. Unset means no matching layout.
        };

        typedef AZStd::vector<SrgData> SrgDataContainer;
        using ShaderEntryPoints = AZStd::unordered_map<AZStd::string, ShaderEntryPoint, AZStd::hash<AZStd::string>, AZStd::equal_to<>>;

        struct RootConstantData
        {
            RootConstantBinding     m_bindingInfo;
            SrgConstantContainer    m_constants;
        };

        //! Reflection for one shader API and supervariant, ready to build the root variant.
        struct AzslData
        {
            ShaderEntryPoints m_shaderEntryPoints;
            RPI::ShaderResourceGroupLayoutList m_srgLayoutList;
            RPI::Ptr<RPI::ShaderOptionGroupLayout> m_shaderOptionGroupLayout;
            BindingDependencies m_bindingDependencies;
            RootConstantData m_rootConstantData;
            RPI::ShaderInputContract m_inputContract;
            RPI::ShaderOutputContract m_outputContract;
            bool m_useSpecializationConstants = false;
        };
    } // ShaderBuilder
} // AZ
