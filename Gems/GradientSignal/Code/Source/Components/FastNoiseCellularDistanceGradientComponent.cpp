/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/FastNoiseCellularDistanceGradientComponent.h>
#include "FastNoiseComponentUtils.h"

namespace GradientSignal
{
    namespace
    {
        static_assert(static_cast<int>(FastNoiseCellularDistanceReturnType::Index0) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0));
        static_assert(static_cast<int>(FastNoiseCellularDistanceReturnType::Index0Add1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Add1));
        static_assert(static_cast<int>(FastNoiseCellularDistanceReturnType::Index0Sub1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Sub1));
        static_assert(static_cast<int>(FastNoiseCellularDistanceReturnType::Index0Mul1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Mul1));
        static_assert(static_cast<int>(FastNoiseCellularDistanceReturnType::Index0Div1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Div1));
    } // namespace

    void FastNoiseCellularDistanceGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseCellularDistanceGradientConfig, FastNoiseCellularGradientConfig>()
                ->Version(0)
                ->Field("DistanceIndex0", &FastNoiseCellularDistanceGradientConfig::m_distanceIndex0)
                ->Field("DistanceIndex1", &FastNoiseCellularDistanceGradientConfig::m_distanceIndex1)
                ->Field("ReturnType", &FastNoiseCellularDistanceGradientConfig::m_returnType)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoiseCellularDistanceGradientConfig>("FastNoise Cellular Distance Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseCellularDistanceGradientConfig::m_distanceIndex0, QT_TRANSLATE_NOOP("GradientSignal", "Distance Index 0"), QT_TRANSLATE_NOOP("GradientSignal", "Distance to the Nth closest cell"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, FastNoiseUtils::MaxCellularIndex)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseCellularDistanceGradientConfig::m_distanceIndex1, QT_TRANSLATE_NOOP("GradientSignal", "Distance Index 1"), QT_TRANSLATE_NOOP("GradientSignal", "Distance to the Nth closest cell"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseCellularDistanceGradientConfig::GetDistanceIndex1Visibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, FastNoiseUtils::MaxCellularIndex)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseCellularDistanceGradientConfig::m_returnType, QT_TRANSLATE_NOOP("GradientSignal", "Return Type"), QT_TRANSLATE_NOOP("GradientSignal", "How to combine Distance Index 0 and Distance Index 1"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::EntireTree)
                    ->EnumAttribute(FastNoiseCellularDistanceReturnType::Index0, QT_TRANSLATE_NOOP("GradientSignal", "Index 0"))
                    ->EnumAttribute(FastNoiseCellularDistanceReturnType::Index0Add1, QT_TRANSLATE_NOOP("GradientSignal", "Index 0 + Index 1"))
                    ->EnumAttribute(FastNoiseCellularDistanceReturnType::Index0Sub1, QT_TRANSLATE_NOOP("GradientSignal", "|Index 0 - Index 1|"))
                    ->EnumAttribute(FastNoiseCellularDistanceReturnType::Index0Mul1, QT_TRANSLATE_NOOP("GradientSignal", "Index 0 * Index 1"))
                    ->EnumAttribute(FastNoiseCellularDistanceReturnType::Index0Div1, QT_TRANSLATE_NOOP("GradientSignal", "Index 0 / Index 1"))
                    ;
            }
        }
    }

    bool FastNoiseCellularDistanceGradientConfig::operator==(const FastNoiseCellularDistanceGradientConfig& rhs) const
    {
        return FastNoiseCellularGradientConfig::operator==(rhs)
            && (m_distanceIndex0 == rhs.m_distanceIndex0)
            && (m_distanceIndex1 == rhs.m_distanceIndex1)
            && (m_returnType == rhs.m_returnType);
    }

    AZ::u32 FastNoiseCellularDistanceGradientConfig::GetDistanceIndex1Visibility() const
    {
        return m_returnType != FastNoiseCellularDistanceReturnType::Index0 ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }

    FastNoiseCellularDistanceGradientComponent::FastNoiseCellularDistanceGradientComponent(const FastNoiseCellularDistanceGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseCellularDistanceGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseCellularGradientComponentBase::Reflect(context);
        FastNoiseCellularDistanceGradientConfig::Reflect(context);
        FastNoiseUtils::ReflectComponent<FastNoiseCellularDistanceGradientComponent, FastNoiseCellularGradientComponentBase>(context, "FastNoiseCellularDistanceGradientComponentTypeId", &FastNoiseCellularDistanceGradientComponent::m_configuration);
    }

    bool FastNoiseCellularDistanceGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return FastNoiseUtils::ReadInConfig(m_configuration, baseConfig);
    }

    bool FastNoiseCellularDistanceGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return FastNoiseUtils::WriteOutConfig(m_configuration, outBaseConfig);
    }

    void FastNoiseCellularDistanceGradientComponent::CreateSourceNode(FastNoiseGenerator& generator) const
    {
        auto node = FastNoiseUtils::CreateCellularNode<FastNoise::CellularDistance>(m_configuration);
        const int index0 = AZ::GetClamp(m_configuration.m_distanceIndex0, 0, FastNoiseUtils::MaxCellularIndex);
        const int index1 = AZ::GetClamp(m_configuration.m_distanceIndex1, 0, FastNoiseUtils::MaxCellularIndex);
        node->SetDistanceIndex0(index0);
        if (m_configuration.m_returnType == FastNoiseCellularDistanceReturnType::Index0)
        {
            // The second index is unused in Index0 mode, but FastNoise still includes it in the Euclidean distance
            // computation, so keep it out of the way of the first index.
            node->SetDistanceIndex1(index0 != 0 ? 0 : 1);
        }
        else
        {
            node->SetDistanceIndex1(index1);
        }
        node->SetReturnType(static_cast<FastNoise::CellularDistance::ReturnType>(m_configuration.m_returnType));
        generator.m_source = node;
    }
} // namespace GradientSignal
