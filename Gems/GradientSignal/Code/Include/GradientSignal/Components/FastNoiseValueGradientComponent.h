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
    inline constexpr AZ::TypeId FastNoiseValueGradientComponentTypeId{ "{2A3C572B-AC08-4DF7-BE2F-AA7AD5489F04}" };

    class FastNoiseValueGradientComponent
        : public FastNoiseGradientComponentBase
    {
    public:
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoiseValueGradientComponent, FastNoiseValueGradientComponentTypeId, FastNoiseGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoiseValueGradientComponent(const FastNoiseGradientConfig& configuration);
        FastNoiseValueGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoiseGradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoiseGradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoiseGenerator& generator) const override;

        FastNoiseGradientConfig m_configuration;
    };
} // namespace GradientSignal
