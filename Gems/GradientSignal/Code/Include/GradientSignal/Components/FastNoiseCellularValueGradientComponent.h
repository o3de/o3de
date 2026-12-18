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
    inline constexpr AZ::TypeId FastNoiseCellularValueGradientComponentTypeId{ "{6A812E18-DAFF-457A-97AA-AFA822EC2DA8}" };

    class FastNoiseCellularValueGradientConfig
        : public FastNoiseCellularGradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoiseCellularValueGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoiseCellularValueGradientConfig, "{CC049625-3730-42DF-BF54-D9CC1E274131}", FastNoiseCellularGradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoiseCellularValueGradientConfig& rhs) const;

        int m_valueIndex = 0;
    };

    class FastNoiseCellularValueGradientComponent
        : public FastNoiseCellularGradientComponentBase
    {
    public:
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoiseCellularValueGradientComponent, FastNoiseCellularValueGradientComponentTypeId, FastNoiseCellularGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoiseCellularValueGradientComponent(const FastNoiseCellularValueGradientConfig& configuration);
        FastNoiseCellularValueGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoiseGradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoiseGradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        FastNoiseCellularGradientConfig& GetCellularConfiguration() override { return m_configuration; }
        const FastNoiseCellularGradientConfig& GetCellularConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoiseGenerator& generator) const override;

        FastNoiseCellularValueGradientConfig m_configuration;
    };
} // namespace GradientSignal
