/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

// Internal helpers for the FastNoise component implementations. This includes the FastNoise headers, so it must not be
// included alongside the legacy FastNoise library header.

#include <GradientSignal/Components/FastNoiseGradientComponentBase.h>
#include <AzCore/Math/MathUtils.h>
#include <AzCore/RTTI/BehaviorContext.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzFramework/Translation/TranslationDef.h>

#include <FastNoise/FastNoise.h>

namespace GradientSignal
{
    struct FastNoiseGenerator
    {
        FastNoise::SmartNode<> m_source;
        FastNoise::SmartNode<> m_root;
    };

    namespace FastNoiseUtils
    {
        inline constexpr float MinFrequency = 0.0001f;
        inline constexpr float MinMinkowskiP = 0.1f;
        inline constexpr float MinTileSize = 0.0001f;
        inline constexpr int MaxCellularIndex = FastNoise::CellularDistance::kMaxDistanceCount - 1;

        //! Creates a node that has a feature scale, and applies the configured frequency to it.
        template<typename TNode>
        FastNoise::SmartNode<TNode> CreateScaledNode(const FastNoiseGradientConfig& config)
        {
            auto node = FastNoise::New<TNode>();
            node->SetScale(1.0f / AZ::GetMax(config.m_frequency, MinFrequency));
            return node;
        }

        //! Wraps a node without a feature scale in a DomainScale node that applies the configured frequency.
        inline FastNoise::SmartNode<> CreateDomainScaledNode(const FastNoiseGradientConfig& config, const FastNoise::SmartNode<>& source)
        {
            auto domainScale = FastNoise::New<FastNoise::DomainScale>();
            domainScale->SetSource(source);
            domainScale->SetScaling(AZ::GetMax(config.m_frequency, MinFrequency));
            return domainScale;
        }

        template<typename TNode>
        FastNoise::SmartNode<TNode> CreateCellularNode(const FastNoiseCellularGradientConfig& config)
        {
            auto node = CreateScaledNode<TNode>(config);
            node->SetDistanceFunction(static_cast<FastNoise::DistanceFunction>(config.m_distanceFunction));
            node->SetMinkowskiP(AZ::GetMax(config.m_minkowskiP, MinMinkowskiP));
            node->SetGridJitter(config.m_gridJitter);
            node->SetSizeJitter(config.m_sizeJitter);
            return node;
        }

        //! Reflects a noise type configuration that has no settings beyond the shared FastNoiseGradientConfig ones.
        template<typename TConfig, typename TBaseConfig = FastNoiseGradientConfig>
        void ReflectConfigWithoutFields(AZ::ReflectContext* context, const char* displayName)
        {
            if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serializeContext->Class<TConfig, TBaseConfig>()
                    ->Version(0)
                    ;

                if (auto editContext = serializeContext->GetEditContext())
                {
                    editContext->Class<TConfig>(displayName, "")
                        ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                        ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                        ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                        ;
                }
            }
        }

        //! Reflects a FastNoise noise component: its serialized class, its behavior constant and the buses it handles.
        template<typename TComponent, typename TBase, typename TConfig>
        void ReflectComponent(AZ::ReflectContext* context, const char* typeIdConstantName, TConfig TComponent::* configurationMember)
        {
            if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serializeContext->Class<TComponent, TBase>()
                    ->Version(0)
                    ->Field("Configuration", configurationMember)
                    ;
            }

            if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
            {
                behaviorContext->Constant(typeIdConstantName, BehaviorConstant(azrtti_typeid<TComponent>()));

                auto classBuilder = behaviorContext->template Class<TComponent>();
                classBuilder->RequestBus("FastNoiseGradientRequestBus");
                if constexpr (AZStd::is_base_of_v<FastNoiseCellularGradientComponentBase, TComponent>)
                {
                    classBuilder->RequestBus("FastNoiseCellularGradientRequestBus");
                }
            }
        }

        template<typename TConfig>
        bool ReadInConfig(TConfig& configuration, const AZ::ComponentConfig* baseConfig)
        {
            if (auto config = azrtti_cast<const TConfig*>(baseConfig))
            {
                configuration = *config;
                return true;
            }
            return false;
        }

        template<typename TConfig>
        bool WriteOutConfig(const TConfig& configuration, AZ::ComponentConfig* outBaseConfig)
        {
            if (auto config = azrtti_cast<TConfig*>(outBaseConfig))
            {
                *config = configuration;
                return true;
            }
            return false;
        }
    } // namespace FastNoiseUtils
} // namespace GradientSignal
