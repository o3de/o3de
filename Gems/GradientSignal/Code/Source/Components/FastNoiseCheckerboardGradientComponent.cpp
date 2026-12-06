/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseCheckerboardGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    FastNoiseCheckerboardGradientComponent::FastNoiseCheckerboardGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseCheckerboardGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseCheckerboardGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoiseCheckerboardGradientComponentTypeId", &FastNoiseCheckerboardGradientComponent::m_configuration);
    }

    bool FastNoiseCheckerboardGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseCheckerboardGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseCheckerboardGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        generator.m_source = FastNoiseUtils::CreateScaledNode<FastNoise::Checkerboard>(m_configuration);
    }
} // namespace GradientSignal
