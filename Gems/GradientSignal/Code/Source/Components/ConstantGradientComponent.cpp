/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseConstantGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    void FastNoiseConstantGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseConstantGradientConfig, FastNoiseGradientConfig>()
                ->Version(0)
                ->Field("Value", &FastNoiseConstantGradientConfig::m_value)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoiseConstantGradientConfig>("Constant Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseConstantGradientConfig::m_value, QT_TRANSLATE_NOOP("GradientSignal", "Value"), QT_TRANSLATE_NOOP("GradientSignal", "Constant gradient output, in the range 0 to 1"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, 1.0f)
                    ;
            }
        }
    }

    bool FastNoiseConstantGradientConfig::operator==(const FastNoiseConstantGradientConfig& rhs) const
    {
        return FastNoiseGradientConfig::operator==(rhs) && (m_value == rhs.m_value);
    }

    FastNoiseConstantGradientComponent::FastNoiseConstantGradientComponent(const FastNoiseConstantGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseConstantGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        FastNoiseConstantGradientConfig::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseConstantGradientComponent, FastNoiseGradientComponentBase>(context, "FastNoiseConstantGradientComponentTypeId", &FastNoiseConstantGradientComponent::m_configuration);
    }

    bool FastNoiseConstantGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseConstantGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseConstantGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        auto node = FastNoise::New<FastNoise::Constant>();
        // The value is set in the gradient range [0, 1], and FastNoise nodes output [-1, 1].
        node->SetValue((m_configuration.m_value * 2.0f) - 1.0f);
        generator.m_node = node;
    }
} // namespace GradientSignal
