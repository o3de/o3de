/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseWhiteGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    FastNoiseWhiteGradientComponent::FastNoiseWhiteGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseWhiteGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseWhiteGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoiseWhiteGradientComponentTypeId", &FastNoiseWhiteGradientComponent::m_configuration);
    }

    bool FastNoiseWhiteGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseWhiteGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseWhiteGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        // FastNoise White noise has no feature scale, so apply the frequency through a DomainScale node.
        generator.m_source = FastNoiseUtils::CreateDomainScaledNode(m_configuration, FastNoise::New<FastNoise::White>());
    }
} // namespace GradientSignal
