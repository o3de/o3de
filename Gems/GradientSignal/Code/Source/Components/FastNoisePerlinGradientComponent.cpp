/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoisePerlinGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    FastNoisePerlinGradientComponent::FastNoisePerlinGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoisePerlinGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoisePerlinGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoisePerlinGradientComponentTypeId", &FastNoisePerlinGradientComponent::m_configuration);
    }

    bool FastNoisePerlinGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoisePerlinGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoisePerlinGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        generator.m_source = FastNoiseUtils::CreateScaledNode<FastNoise::Perlin>(m_configuration);
    }
} // namespace GradientSignal
