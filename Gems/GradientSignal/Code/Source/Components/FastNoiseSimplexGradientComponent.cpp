/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseSimplexGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    FastNoiseSimplexGradientComponent::FastNoiseSimplexGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseSimplexGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseSimplexGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoiseSimplexGradientComponentTypeId", &FastNoiseSimplexGradientComponent::m_configuration);
    }

    bool FastNoiseSimplexGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseSimplexGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseSimplexGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        generator.m_source = FastNoiseUtils::CreateScaledNode<FastNoise::Simplex>(m_configuration);
    }
} // namespace GradientSignal
