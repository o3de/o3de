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
    inline constexpr AZ::TypeId FastNoiseWhiteGradientComponentTypeId{ "{F87F72C7-B982-490D-9D2A-424E52E10140}" };

    class FastNoiseWhiteGradientComponent
        : public FastNoiseGradientComponentBase
    {
    public:
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoiseWhiteGradientComponent, FastNoiseWhiteGradientComponentTypeId, FastNoiseGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoiseWhiteGradientComponent(const FastNoiseGradientConfig& configuration);
        FastNoiseWhiteGradientComponent() = default;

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
