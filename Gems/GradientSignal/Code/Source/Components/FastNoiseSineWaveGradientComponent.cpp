/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseSineWaveGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    FastNoiseSineWaveGradientComponent::FastNoiseSineWaveGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseSineWaveGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseSineWaveGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoiseSineWaveGradientComponentTypeId", &FastNoiseSineWaveGradientComponent::m_configuration);
    }

    bool FastNoiseSineWaveGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseSineWaveGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseSineWaveGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        generator.m_source = FastNoiseUtils::CreateScaledNode<FastNoise::SineWave>(m_configuration);
    }
} // namespace GradientSignal
