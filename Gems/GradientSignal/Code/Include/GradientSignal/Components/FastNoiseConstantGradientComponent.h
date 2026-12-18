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
    inline constexpr AZ::TypeId FastNoiseConstantGradientComponentTypeId{ "{70C17F9B-CD0A-404E-A5EC-A8E3D507DC6C}" };

    class FastNoiseConstantGradientConfig
        : public FastNoiseGradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoiseConstantGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoiseConstantGradientConfig, "{A9E89B3A-803C-4376-AE0F-4231D4B18C95}", FastNoiseGradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoiseConstantGradientConfig& rhs) const;

        float m_value = 1.0f;
    };

    class FastNoiseConstantGradientComponent
        : public FastNoiseGradientComponentBase
    {
    public:
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoiseConstantGradientComponent, FastNoiseConstantGradientComponentTypeId, FastNoiseGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoiseConstantGradientComponent(const FastNoiseConstantGradientConfig& configuration);
        FastNoiseConstantGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoiseGradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoiseGradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoiseGenerator& generator) const override;

        FastNoiseConstantGradientConfig m_configuration;
    };
} // namespace GradientSignal
