/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <GradientSignal/Components/FastNoiseGradientComponentBase.h>

namespace GradientSignal
{
    inline constexpr AZ::TypeId FastNoiseCellularDistanceGradientComponentTypeId{ "{C8215FC4-A046-45EC-AB24-60BFA838E334}" };

    class FastNoiseCellularDistanceGradientConfig
        : public FastNoiseCellularGradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoiseCellularDistanceGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoiseCellularDistanceGradientConfig, "{262BB597-4E8F-497E-A61C-21980C0F54D2}", FastNoiseCellularGradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoiseCellularDistanceGradientConfig& rhs) const;

        AZ::u32 GetDistanceIndex1Visibility() const;

        int m_distanceIndex0 = 0;
        int m_distanceIndex1 = 1;
        FastNoiseCellularDistanceReturnType m_returnType = FastNoiseCellularDistanceReturnType::Index0;
    };

    class FastNoiseCellularDistanceGradientComponent
        : public FastNoiseCellularGradientComponentBase
    {
    public:
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoiseCellularDistanceGradientComponent, FastNoiseCellularDistanceGradientComponentTypeId, FastNoiseCellularGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoiseCellularDistanceGradientComponent(const FastNoiseCellularDistanceGradientConfig& configuration);
        FastNoiseCellularDistanceGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoiseGradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoiseGradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        FastNoiseCellularGradientConfig& GetCellularConfiguration() override { return m_configuration; }
        const FastNoiseCellularGradientConfig& GetCellularConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoiseGenerator& generator) const override;

        FastNoiseCellularDistanceGradientConfig m_configuration;
    };
} // namespace GradientSignal
