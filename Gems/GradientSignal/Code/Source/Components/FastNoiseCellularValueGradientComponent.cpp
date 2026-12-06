/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseCellularValueGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    void FastNoiseCellularValueGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseCellularValueGradientConfig, FastNoiseCellularGradientConfig>()
                ->Version(0)
                ->Field("ValueIndex", &FastNoiseCellularValueGradientConfig::m_valueIndex)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoiseCellularValueGradientConfig>("FastNoise Cellular Value Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseCellularValueGradientConfig::m_valueIndex, QT_TRANSLATE_NOOP("GradientSignal", "Value Index"), QT_TRANSLATE_NOOP("GradientSignal", "Use the value of the Nth closest cell"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, FastNoiseUtils::MaxCellularIndex)
                    ;
            }
        }
    }

    bool FastNoiseCellularValueGradientConfig::operator==(const FastNoiseCellularValueGradientConfig& rhs) const
    {
        return FastNoiseCellularGradientConfig::operator==(rhs) && (m_valueIndex == rhs.m_valueIndex);
    }

    FastNoiseCellularValueGradientComponent::FastNoiseCellularValueGradientComponent(const FastNoiseCellularValueGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseCellularValueGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseCellularGradientComponentBase::Reflect(context);
        FastNoiseCellularValueGradientConfig::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseCellularValueGradientComponent, FastNoiseCellularGradientComponentBase>(context, "FastNoiseCellularValueGradientComponentTypeId", &FastNoiseCellularValueGradientComponent::m_configuration);
    }

    bool FastNoiseCellularValueGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseCellularValueGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseCellularValueGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        auto node = FastNoiseUtils::CreateCellularNode<FastNoise::CellularValue>(m_configuration);
        node->SetValueIndex(AZ::GetClamp(m_configuration.m_valueIndex, 0, FastNoiseUtils::MaxCellularIndex));
        generator.m_source = node;
    }
} // namespace GradientSignal
