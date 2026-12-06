/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseSuperSimplexGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    FastNoiseSuperSimplexGradientComponent::FastNoiseSuperSimplexGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseSuperSimplexGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseSuperSimplexGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoiseSuperSimplexGradientComponentTypeId", &FastNoiseSuperSimplexGradientComponent::m_configuration);
    }

    bool FastNoiseSuperSimplexGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseSuperSimplexGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseSuperSimplexGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        generator.m_source = FastNoiseUtils::CreateScaledNode<FastNoise::SuperSimplex>(m_configuration);
    }
} // namespace GradientSignal
