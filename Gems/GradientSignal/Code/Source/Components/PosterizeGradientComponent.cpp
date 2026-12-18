/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <GradientSignal/Components/PosterizeGradientComponent.h>
#include "FastNoiseModifierGraph.h"
#include <AzCore/Math/MathUtils.h>
#include <AzCore/RTTI/BehaviorContext.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzFramework/Translation/TranslationDef.h>

namespace GradientSignal
{
    void PosterizeGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<PosterizeGradientConfig, AZ::ComponentConfig>()
                ->Version(1)
                ->Field("Mode", &PosterizeGradientConfig::m_mode)
                ->Field("Bands", &PosterizeGradientConfig::m_bands)
                ->Field("Gradient", &PosterizeGradientConfig::m_gradientSampler)
                ;

            AZ::EditContext* edit = serialize->GetEditContext();
            if (edit)
            {
                edit->Class<PosterizeGradientConfig>(
                    QT_TRANSLATE_NOOP("GradientSignal", "Posterize Gradient"), "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &PosterizeGradientConfig::m_mode, QT_TRANSLATE_NOOP("GradientSignal", "Mode"), "")
                    ->EnumAttribute(ModeType::Ceiling, QT_TRANSLATE_NOOP("GradientSignal", "Ceiling"))
                    ->EnumAttribute(ModeType::Floor, QT_TRANSLATE_NOOP("GradientSignal", "Floor"))
                    ->EnumAttribute(ModeType::Round, QT_TRANSLATE_NOOP("GradientSignal", "Round"))
                    ->EnumAttribute(ModeType::Ps, QT_TRANSLATE_NOOP("GradientSignal", "PS"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &PosterizeGradientConfig::m_bands, QT_TRANSLATE_NOOP("GradientSignal", "Bands"), "")
                    ->Attribute(AZ::Edit::Attributes::Min, 2)
                    ->Attribute(AZ::Edit::Attributes::Max, 255)
                    ->DataElement(nullptr, &PosterizeGradientConfig::m_gradientSampler, QT_TRANSLATE_NOOP("GradientSignal", "Gradient"), QT_TRANSLATE_NOOP("GradientSignal", "Input gradient whose values will be transformed in relation to threshold."))
                    ;
            }
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
        {
            behaviorContext->Class<PosterizeGradientConfig>()
                ->Constructor()
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Property("bands", BehaviorValueProperty(&PosterizeGradientConfig::m_bands))
                ->Property("mode", 
                    [](PosterizeGradientConfig* config) { return (AZ::u8&)(config->m_mode); },
                    [](PosterizeGradientConfig* config, const AZ::u8& i) { config->m_mode = (PosterizeGradientConfig::ModeType)i; })
                ->Property("gradientSampler", BehaviorValueProperty(&PosterizeGradientConfig::m_gradientSampler))
                ;
        }
    }

    void PosterizeGradientComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void PosterizeGradientComponent::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void PosterizeGradientComponent::GetRequiredServices([[maybe_unused]] AZ::ComponentDescriptor::DependencyArrayType& services)
    {
    }

    void PosterizeGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        PosterizeGradientConfig::Reflect(context);

        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<PosterizeGradientComponent, AZ::Component>()
                ->Version(0)
                ->Field("Configuration", &PosterizeGradientComponent::m_configuration)
                ;
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
        {
            behaviorContext->Constant("PosterizeGradientComponentTypeId", BehaviorConstant(PosterizeGradientComponentTypeId));

            behaviorContext->Class<PosterizeGradientComponent>()->RequestBus("PosterizeGradientRequestBus");

            behaviorContext->EBus<PosterizeGradientRequestBus>("PosterizeGradientRequestBus")
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Event("GetBands", &PosterizeGradientRequestBus::Events::GetBands)
                ->Event("SetBands", &PosterizeGradientRequestBus::Events::SetBands)
                ->VirtualProperty("Bands", "GetBands", "SetBands")
                ->Event("GetModeType", &PosterizeGradientRequestBus::Events::GetModeType)
                ->Event("SetModeType", &PosterizeGradientRequestBus::Events::SetModeType)
                ->VirtualProperty("Bands", "GetBands", "SetBands")
                ->Event("GetGradientSampler", &PosterizeGradientRequestBus::Events::GetGradientSampler)
                ;
        }
    }

    PosterizeGradientComponent::PosterizeGradientComponent(const PosterizeGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void PosterizeGradientComponent::Activate()
    {
        UpdateGraph();
        m_dependencyMonitor.Reset();
        m_dependencyMonitor.ConnectOwner(GetEntityId());
        m_dependencyMonitor.ConnectDependency(m_configuration.m_gradientSampler.m_gradientId);
        PosterizeGradientRequestBus::Handler::BusConnect(GetEntityId());

        // Connect to GradientRequestBus last so that everything is initialized before listening for gradient queries.
        GradientRequestBus::Handler::BusConnect(GetEntityId());
    }

    void PosterizeGradientComponent::UpdateGraph()
    {
        FastNoiseModifierGraph::PosterizeMode mode = FastNoiseModifierGraph::PosterizeMode::Ps;
        switch (m_configuration.m_mode)
        {
        case PosterizeGradientConfig::ModeType::Ceiling:
            mode = FastNoiseModifierGraph::PosterizeMode::Ceiling;
            break;
        case PosterizeGradientConfig::ModeType::Floor:
            mode = FastNoiseModifierGraph::PosterizeMode::Floor;
            break;
        case PosterizeGradientConfig::ModeType::Round:
            mode = FastNoiseModifierGraph::PosterizeMode::Round;
            break;
        case PosterizeGradientConfig::ModeType::Ps:
            mode = FastNoiseModifierGraph::PosterizeMode::Ps;
            break;
        }
        m_graph.reset(FastNoiseModifierGraph::CreatePosterize(m_configuration.m_bands, mode).release());
    }

    void PosterizeGradientComponent::Deactivate()
    {
        // Disconnect from GradientRequestBus first to ensure no queries are in process when deactivating.
        GradientRequestBus::Handler::BusDisconnect();

        m_dependencyMonitor.Reset();
        PosterizeGradientRequestBus::Handler::BusDisconnect();
    }

    bool PosterizeGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        if (auto config = azrtti_cast<const PosterizeGradientConfig*>(baseConfig))
        {
            m_configuration = *config;
            return true;
        }
        return false;
    }

    bool PosterizeGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        if (auto config = azrtti_cast<PosterizeGradientConfig*>(outBaseConfig))
        {
            *config = m_configuration;
            return true;
        }
        return false;
    }

    float PosterizeGradientComponent::GetValue(const GradientSampleParams& sampleParams) const
    {
        AZStd::shared_lock lock(m_queryMutex);

        return m_graph->GetValue(m_configuration.m_gradientSampler.GetValue(sampleParams));
    }

    void PosterizeGradientComponent::GetValues(AZStd::span<const AZ::Vector3> positions, AZStd::span<float> outValues) const
    {
        if (positions.size() != outValues.size())
        {
            AZ_Assert(false, "input and output lists are different sizes (%zu vs %zu).", positions.size(), outValues.size());
            return;
        }

        AZStd::shared_lock lock(m_queryMutex);

        // Fill in the outValues with all of the generated inupt gradient values.
        m_configuration.m_gradientSampler.GetValues(positions, outValues);

        // Posterize all of the input values.
        m_graph->GetValues(outValues.data(), outValues.size());
    }

    bool PosterizeGradientComponent::IsEntityInHierarchy(const AZ::EntityId& entityId) const
    {
        return m_configuration.m_gradientSampler.IsEntityInHierarchy(entityId);
    }

    AZ::s32 PosterizeGradientComponent::GetBands() const
    {
        return m_configuration.m_bands;
    }

    void PosterizeGradientComponent::SetBands(AZ::s32 bands)
    {
        // Only hold the lock while we're changing the data. Don't hold onto it during the OnCompositionChanged call, because that can
        // execute an arbitrary amount of logic, including calls back to this component.
        {
            AZStd::unique_lock lock(m_queryMutex);
            m_configuration.m_bands = bands;
            UpdateGraph();
        }

        LmbrCentral::DependencyNotificationBus::Event(GetEntityId(), &LmbrCentral::DependencyNotificationBus::Events::OnCompositionChanged);
    }

    AZ::u8 PosterizeGradientComponent::GetModeType() const
    {
        return static_cast<AZ::u8>(m_configuration.m_mode);
    }

    void PosterizeGradientComponent::SetModeType(AZ::u8 modeType)
    {
        // Only hold the lock while we're changing the data. Don't hold onto it during the OnCompositionChanged call, because that can
        // execute an arbitrary amount of logic, including calls back to this component.
        {
            AZStd::unique_lock lock(m_queryMutex);
            m_configuration.m_mode = static_cast<PosterizeGradientConfig::ModeType>(modeType);
            UpdateGraph();
        }

        LmbrCentral::DependencyNotificationBus::Event(GetEntityId(), &LmbrCentral::DependencyNotificationBus::Events::OnCompositionChanged);
    }

    GradientSampler& PosterizeGradientComponent::GetGradientSampler()
    {
        return m_configuration.m_gradientSampler;
    }
}
