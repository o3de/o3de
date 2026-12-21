/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "FastNoiseGradientComponent.h"
#include <AzCore/Math/MathUtils.h>
#include <AzCore/RTTI/BehaviorContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzFramework/Translation/TranslationDef.h>
#include <External/FastNoiseLite/FastNoiseLite.h>
#include <LmbrCentral/Dependency/DependencyNotificationBus.h>
#include <GradientSignal/Ebuses/GradientTransformRequestBus.h>

namespace FastNoiseGem
{

    AZ::u32 FastNoiseGradientConfig::GetCellularParameterVisibility() const
    {
        return m_noiseType == FastNoiseLite::NoiseType::NoiseType_Cellular ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }

    AZ::u32 FastNoiseGradientConfig::GetFractalParameterVisbility() const
    {
        switch (m_noiseType)
        {
        case FastNoiseLite::NoiseType::NoiseType_ValueCubic:
        case FastNoiseLite::NoiseType::NoiseType_Perlin:
        case FastNoiseLite::NoiseType::NoiseType_Value:
        case FastNoiseLite::NoiseType::NoiseType_OpenSimplex2:
        case FastNoiseLite::NoiseType::NoiseType_OpenSimplex2S:
            return AZ::Edit::PropertyVisibility::Show;
        }
        return AZ::Edit::PropertyVisibility::Hide;
    }

    AZ::u32 FastNoiseGradientConfig::GetFrequencyParameterVisbility() const
    {
        return AZ::Edit::PropertyVisibility::Show;
    }

    bool FastNoiseGradientConfig::operator==(const FastNoiseGradientConfig& rhs) const
    {
        return (m_cellularDistanceFunction == rhs.m_cellularDistanceFunction)
        && (m_cellularJitter == rhs.m_cellularJitter)
        && (m_cellularReturnType == rhs.m_cellularReturnType)
        && (m_fractalType == rhs.m_fractalType)
        && (m_rotationType3D == rhs.m_rotationType3D)
        && (m_domainWarpType == rhs.m_domainWarpType)
        && (m_frequency == rhs.m_frequency)
        && (m_gain == rhs.m_gain)
        && (m_lacunarity == rhs.m_lacunarity)
        && (m_noiseType == rhs.m_noiseType)
        && (m_octaves == rhs.m_octaves)
        && (m_seed == rhs.m_seed);
    }

    void FastNoiseGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseGradientConfig, AZ::ComponentConfig>()
                ->Version(1)
                ->Field("NoiseType", &FastNoiseGradientConfig::m_noiseType)
                ->Field("Seed", &FastNoiseGradientConfig::m_seed)
                ->Field("Frequency", &FastNoiseGradientConfig::m_frequency)
                ->Field("Octaves", &FastNoiseGradientConfig::m_octaves)
                ->Field("Lacunarity", &FastNoiseGradientConfig::m_lacunarity)
                ->Field("Gain", &FastNoiseGradientConfig::m_gain)
                ->Field("FractalType", &FastNoiseGradientConfig::m_fractalType)
                ->Field("RotationType3D", &FastNoiseGradientConfig::m_rotationType3D)
                ->Field("CellularDistanceFunction", &FastNoiseGradientConfig::m_cellularDistanceFunction)
                ->Field("CellularReturnType", &FastNoiseGradientConfig::m_cellularReturnType)
                ->Field("CellularJitter", &FastNoiseGradientConfig::m_cellularJitter)
                ->Field("DomainWarpType", &FastNoiseGradientConfig::m_domainWarpType)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoiseGradientConfig>(
                    QT_TRANSLATE_NOOP("FastNoiseGem", "FastNoise Gradient"), "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_seed, QT_TRANSLATE_NOOP("FastNoiseGem", "Random Seed"), QT_TRANSLATE_NOOP("FastNoiseGem", "Using different seeds will cause the noise output to change"))
                    ->Attribute(AZ::Edit::Attributes::Min, 1)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<int>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMin, 1)
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 100)
                    ->Attribute(AZ::Edit::Attributes::Step, 10)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_noiseType, QT_TRANSLATE_NOOP("FastNoiseGem", "Noise Type"), QT_TRANSLATE_NOOP("FastNoiseGem", "Sets the type of noise generator used"))
                    ->Attribute(AZ::Edit::Attributes::Min, std::numeric_limits<int>::min())
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<int>::max())
                    ->EnumAttribute(FastNoiseLite::NoiseType::NoiseType_Value, QT_TRANSLATE_NOOP("FastNoiseGem", "Value"))
                    ->EnumAttribute(FastNoiseLite::NoiseType::NoiseType_Perlin, QT_TRANSLATE_NOOP("FastNoiseGem", "Perlin"))
                    ->EnumAttribute(FastNoiseLite::NoiseType::NoiseType_OpenSimplex2, QT_TRANSLATE_NOOP("FastNoiseGem", "OpenSimplex"))
                    ->EnumAttribute(FastNoiseLite::NoiseType::NoiseType_OpenSimplex2S, QT_TRANSLATE_NOOP("FastNoiseGem", "OpenSimplex 2S"))
                    ->EnumAttribute(FastNoiseLite::NoiseType::NoiseType_Cellular, QT_TRANSLATE_NOOP("FastNoiseGem", "Cellular"))
                    ->EnumAttribute(FastNoiseLite::NoiseType::NoiseType_ValueCubic, QT_TRANSLATE_NOOP("FastNoiseGem", "Cubic"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_frequency, QT_TRANSLATE_NOOP("FastNoiseGem", "Frequency"), QT_TRANSLATE_NOOP("FastNoiseGem", "Higher frequencies are more coarse"))
                    ->Attribute(AZ::Edit::Attributes::DisplayDecimals, 4)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0001f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 8.0f)
                    ->Attribute(AZ::Edit::Attributes::SliderCurveMidpoint, 0.25) // Give the frequency a non-linear scale slider with higher precision at the low end
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFrequencyParameterVisbility)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_octaves, QT_TRANSLATE_NOOP("FastNoiseGem", "Octaves"), QT_TRANSLATE_NOOP("FastNoiseGem", "Number of recursions in the pattern generation, higher octaves refine the pattern"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, 20)
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 8)
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisbility)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_lacunarity, QT_TRANSLATE_NOOP("FastNoiseGem", "Lacunarity"), QT_TRANSLATE_NOOP("FastNoiseGem", "The frequency multiplier between each octave"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 5.f)
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisbility)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_gain, QT_TRANSLATE_NOOP("FastNoiseGem", "Gain"), QT_TRANSLATE_NOOP("FastNoiseGem", "The relative strength of noise from each layer when compared to the last"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 5.f)
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisbility)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_cellularDistanceFunction, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance Function"), QT_TRANSLATE_NOOP("FastNoiseGem", "Sets the distance function used to calculate the cell for a given point"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetCellularParameterVisibility)
                    ->EnumAttribute(FastNoiseLite::CellularDistanceFunction::CellularDistanceFunction_Euclidean, QT_TRANSLATE_NOOP("FastNoiseGem", "Euclidean"))
                    ->EnumAttribute(FastNoiseLite::CellularDistanceFunction::CellularDistanceFunction_EuclideanSq, QT_TRANSLATE_NOOP("FastNoiseGem", "Euclidean Squared"))
                    ->EnumAttribute(FastNoiseLite::CellularDistanceFunction::CellularDistanceFunction_Manhattan, QT_TRANSLATE_NOOP("FastNoiseGem", "Manhattan"))
                    ->EnumAttribute(FastNoiseLite::CellularDistanceFunction::CellularDistanceFunction_Hybrid, QT_TRANSLATE_NOOP("FastNoiseGem", "Hybrid"))
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_cellularReturnType, QT_TRANSLATE_NOOP("FastNoiseGem", "Return Type"), QT_TRANSLATE_NOOP("FastNoiseGem", "Alters the value type the cellular function returns from its calculation"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetCellularParameterVisibility)
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_CellValue, QT_TRANSLATE_NOOP("FastNoiseGem", "CellValue"))
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_Distance, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance"))
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_Distance2, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance2"))
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_Distance2Add, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance2Add"))
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_Distance2Sub, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance2Sub"))
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_Distance2Mul, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance2Mul"))
                    ->EnumAttribute(FastNoiseLite::CellularReturnType::CellularReturnType_Distance2Div, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance2Div"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_cellularJitter, QT_TRANSLATE_NOOP("FastNoiseGem", "Jitter"), QT_TRANSLATE_NOOP("FastNoiseGem", "Sets the maximum distance a cellular point can move from its grid position"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 10.f)
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetCellularParameterVisibility)
                    ->ClassElement(AZ::Edit::ClassElements::Group, QT_TRANSLATE_NOOP("FastNoiseGem", "FastNoise Advanced Settings"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, false)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_fractalType, QT_TRANSLATE_NOOP("FastNoiseGem", "Fractal Type"), QT_TRANSLATE_NOOP("FastNoiseGem", "Sets how the fractal is combined"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisbility)
                    ->EnumAttribute(FastNoiseLite::FractalType::FractalType_None, QT_TRANSLATE_NOOP("FastNoiseGem", "None"))
                    ->EnumAttribute(FastNoiseLite::FractalType::FractalType_FBm, QT_TRANSLATE_NOOP("FastNoiseGem", "FBM"))
                    ->EnumAttribute(FastNoiseLite::FractalType::FractalType_Ridged, QT_TRANSLATE_NOOP("FastNoiseGem", "Ridged"))
                    ->EnumAttribute(FastNoiseLite::FractalType::FractalType_PingPong, QT_TRANSLATE_NOOP("FastNoiseGem", "Ping Pong"))
                    ->EnumAttribute(FastNoiseLite::FractalType::FractalType_DomainWarpProgressive, QT_TRANSLATE_NOOP("FastNoiseGem", "Domain Warp Progressive"))
                    ->EnumAttribute(FastNoiseLite::FractalType::FractalType_DomainWarpIndependent, QT_TRANSLATE_NOOP("FastNoiseGem", "Domain Warp Independent"))
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_rotationType3D, QT_TRANSLATE_NOOP("FastNoiseGem", "Rotation Type 3D"), QT_TRANSLATE_NOOP("FastNoiseGem", "Sets the rotation type used for 3D noise and domain warping"))
                    ->EnumAttribute(FastNoiseLite::RotationType3D::RotationType3D_None, QT_TRANSLATE_NOOP("FastNoiseGem", "None"))
                    ->EnumAttribute(FastNoiseLite::RotationType3D::RotationType3D_ImproveXYPlanes, QT_TRANSLATE_NOOP("FastNoiseGem", "Improve XY Planes"))
                    ->EnumAttribute(FastNoiseLite::RotationType3D::RotationType3D_ImproveXZPlanes, QT_TRANSLATE_NOOP("FastNoiseGem", "Improve XZ Planes"))
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_domainWarpType, QT_TRANSLATE_NOOP("FastNoiseGem", "Domain Warp Type"), QT_TRANSLATE_NOOP("FastNoiseGem", "Sets the domain warp type used for domain warping"))
                    ->EnumAttribute(FastNoiseLite::DomainWarpType::DomainWarpType_OpenSimplex2, QT_TRANSLATE_NOOP("FastNoiseGem", "OpenSimplex2"))
                    ->EnumAttribute(FastNoiseLite::DomainWarpType::DomainWarpType_OpenSimplex2Reduced, QT_TRANSLATE_NOOP("FastNoiseGem", "OpenSimplex2 Reduced"))
                    ->EnumAttribute(FastNoiseLite::DomainWarpType::DomainWarpType_BasicGrid, QT_TRANSLATE_NOOP("FastNoiseGem", "Basic Grid"))
                    ;
            }
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
        {
            behaviorContext->Class<FastNoiseGradientConfig>()
                ->Constructor()
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Property("randomSeed", BehaviorValueProperty(&FastNoiseGradientConfig::m_seed))
                ->Property("frequency", BehaviorValueProperty(&FastNoiseGradientConfig::m_frequency))
                ->Property("octaves", BehaviorValueProperty(&FastNoiseGradientConfig::m_octaves))
                ->Property("lacunarity", BehaviorValueProperty(&FastNoiseGradientConfig::m_lacunarity))
                ->Property("gain", BehaviorValueProperty(&FastNoiseGradientConfig::m_gain))
                ->Property("noiseType",
                    [](FastNoiseGradientConfig* config) { return (int&)(config->m_noiseType); },
                    [](FastNoiseGradientConfig* config, const int& i) { config->m_noiseType = (FastNoiseLite::NoiseType)i; })
                ->Property("fractalType",
                    [](FastNoiseGradientConfig* config) { return (int&)(config->m_fractalType); },
                    [](FastNoiseGradientConfig* config, const int& i) { config->m_fractalType = (FastNoiseLite::FractalType)i; })
                ->Property("rotationType3D",
                    [](FastNoiseGradientConfig* config) { return (int&)(config->m_rotationType3D); },
                    [](FastNoiseGradientConfig* config, const int& i) { config->m_rotationType3D = (FastNoiseLite::RotationType3D)i; })
                ->Property("domainWarpType",
                    [](FastNoiseGradientConfig* config) { return (int&)(config->m_domainWarpType); },
                    [](FastNoiseGradientConfig* config, const int& i) { config->m_domainWarpType = (FastNoiseLite::DomainWarpType)i; })
                ;
        }
    }

    void FastNoiseGradientComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void FastNoiseGradientComponent::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void FastNoiseGradientComponent::GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientTransformService"));
    }

    void FastNoiseGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientConfig::Reflect(context);

        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<FastNoiseGradientComponent, AZ::Component>()
                ->Version(0)
                ->Field("Configuration", &FastNoiseGradientComponent::m_configuration)
                ;
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
        {
            behaviorContext->Constant("FastNoiseGradientComponentTypeId", BehaviorConstant(FastNoiseGradientComponentTypeId));

            behaviorContext->Class<FastNoiseGradientComponent>()->RequestBus("FastNoiseGradientRequestBus");

            behaviorContext->EBus<FastNoiseGradientRequestBus>("FastNoiseGradientRequestBus")
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Event("GetRandomSeed", &FastNoiseGradientRequestBus::Events::GetRandomSeed)
                ->Event("SetRandomSeed", &FastNoiseGradientRequestBus::Events::SetRandomSeed)
                ->VirtualProperty("RandomSeed", "GetRandomSeed", "SetRandomSeed")
                ->Event("GetFrequency", &FastNoiseGradientRequestBus::Events::GetFrequency)
                ->Event("SetFrequency", &FastNoiseGradientRequestBus::Events::SetFrequency)
                ->VirtualProperty("Frequency", "GetFrequency", "SetFrequency")
                ->Event("GetNoiseType", &FastNoiseGradientRequestBus::Events::GetNoiseType)
                ->Event("SetNoiseType", &FastNoiseGradientRequestBus::Events::SetNoiseType)
                ->VirtualProperty("NoiseType", "GetNoiseType", "SetNoiseType")
                ->Event("GetOctaves", &FastNoiseGradientRequestBus::Events::GetOctaves)
                ->Event("SetOctaves", &FastNoiseGradientRequestBus::Events::SetOctaves)
                ->VirtualProperty("Octaves", "GetOctaves", "SetOctaves")
                ->Event("GetLacunarity", &FastNoiseGradientRequestBus::Events::GetLacunarity)
                ->Event("SetLacunarity", &FastNoiseGradientRequestBus::Events::SetLacunarity)
                ->VirtualProperty("Lacunarity", "GetLacunarity", "SetLacunarity")
                ->Event("GetGain", &FastNoiseGradientRequestBus::Events::GetGain)
                ->Event("SetGain", &FastNoiseGradientRequestBus::Events::SetGain)
                ->VirtualProperty("Gain", "GetGain", "SetGain")
                ->Event("GetFractalType", &FastNoiseGradientRequestBus::Events::GetFractalType)
                ->Event("SetFractalType", &FastNoiseGradientRequestBus::Events::SetFractalType)
                ->VirtualProperty("FractalType", "GetFractalType", "SetFractalType")
                ->Event("GetRotationType3D", &FastNoiseGradientRequestBus::Events::GetRotationType3D)
                ->Event("SetRotationType3D", &FastNoiseGradientRequestBus::Events::SetRotationType3D)
                ->VirtualProperty("RotationType3D", "GetRotationType3D", "SetRotationType3D")
                ->Event("GetDomainWarpType", &FastNoiseGradientRequestBus::Events::GetDomainWarpType)
                ->Event("SetDomainWarpType", &FastNoiseGradientRequestBus::Events::SetDomainWarpType)
                ->VirtualProperty("DomainWarpType", "GetDomainWarpType", "SetDomainWarpType")
                ;
        }
    }

    FastNoiseGradientComponent::FastNoiseGradientComponent(const FastNoiseGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoiseGradientComponent::Activate()
    {
        // This will immediately call OnGradientTransformChanged and initialize m_gradientTransform.
        GradientSignal::GradientTransformNotificationBus::Handler::BusConnect(GetEntityId());

        // Some platforms require random seeds to be > 0.  Clamp to a positive range to ensure we're always safe.
        m_generator.SetSeed(AZ::GetMax(m_configuration.m_seed, 1));
        m_generator.SetFrequency(m_configuration.m_frequency);
        m_generator.SetNoiseType(m_configuration.m_noiseType);

        m_generator.SetFractalOctaves(m_configuration.m_octaves);
        m_generator.SetFractalLacunarity(m_configuration.m_lacunarity);
        m_generator.SetFractalGain(m_configuration.m_gain);
        m_generator.SetFractalType(m_configuration.m_fractalType);

        m_generator.SetCellularDistanceFunction(m_configuration.m_cellularDistanceFunction);
        m_generator.SetCellularReturnType(m_configuration.m_cellularReturnType);
        m_generator.SetCellularJitter(m_configuration.m_cellularJitter);

        m_generator.SetRotationType3D(m_configuration.m_rotationType3D);
        m_generator.SetDomainWarpType(m_configuration.m_domainWarpType);

        FastNoiseGradientRequestBus::Handler::BusConnect(GetEntityId());

        // Connect to GradientRequestBus last so that everything is initialized before listening for gradient queries.
        GradientSignal::GradientRequestBus::Handler::BusConnect(GetEntityId());
    }

    void FastNoiseGradientComponent::Deactivate()
    {
        // Disconnect from GradientRequestBus first to ensure no queries are in process when deactivating.
        GradientSignal::GradientRequestBus::Handler::BusDisconnect();

        FastNoiseGradientRequestBus::Handler::BusDisconnect();
        GradientSignal::GradientTransformNotificationBus::Handler::BusDisconnect();
    }

    bool FastNoiseGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        if (auto config = azrtti_cast<const FastNoiseGradientConfig*>(baseConfig))
        {
            m_configuration = *config;
            return true;
        }
        return false;
    }

    bool FastNoiseGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        if (auto config = azrtti_cast<FastNoiseGradientConfig*>(outBaseConfig))
        {
            *config = m_configuration;
            return true;
        }
        return false;
    }

    void FastNoiseGradientComponent::OnGradientTransformChanged(const GradientSignal::GradientTransform& newTransform)
    {
        AZStd::unique_lock lock(m_queryMutex);
        m_gradientTransform = newTransform;
    }

    float FastNoiseGradientComponent::GetValue(const GradientSignal::GradientSampleParams& sampleParams) const
    {
        AZ::Vector3 uvw;
        bool wasPointRejected = false;

        AZStd::shared_lock lock(m_queryMutex);

        m_gradientTransform.TransformPositionToUVW(sampleParams.m_position, uvw, wasPointRejected);

        // Generator returns a range between [-1, 1], map that to [0, 1]
        return wasPointRejected ?
            0.0f :
            AZ::GetClamp((m_generator.GetNoise(uvw.GetX(), uvw.GetY(), uvw.GetZ()) + 1.0f) / 2.0f, 0.0f, 1.0f);
    }

    void FastNoiseGradientComponent::GetValues(AZStd::span<const AZ::Vector3> positions, AZStd::span<float> outValues) const
    {
        if (positions.size() != outValues.size())
        {
            AZ_Assert(false, "input and output lists are different sizes (%zu vs %zu).", positions.size(), outValues.size());
            return;
        }

        AZStd::shared_lock lock(m_queryMutex);
        AZ::Vector3 uvw;

        for (size_t index = 0; index < positions.size(); index++)
        {
            bool wasPointRejected = false;

            m_gradientTransform.TransformPositionToUVW(positions[index], uvw, wasPointRejected);

            // Generator returns a range between [-1, 1], map that to [0, 1]
            outValues[index] = wasPointRejected ?
                0.0f :
                AZ::GetClamp((m_generator.GetNoise(uvw.GetX(), uvw.GetY(), uvw.GetZ()) + 1.0f) / 2.0f, 0.0f, 1.0f);
        }
    }

    template <typename TValueType, TValueType FastNoiseGradientConfig::*TConfigMember, void (FastNoiseLite::*TMethod)(TValueType)>
    void FastNoiseGradientComponent::SetConfigValue(TValueType value)
    {
        // Only hold the lock while we're changing the data. Don't hold onto it during the OnCompositionChanged call, because that can
        // execute an arbitrary amount of logic, including calls back to this component.
        {
            AZStd::unique_lock lock(m_queryMutex);

            m_configuration.*TConfigMember = value;
            ((&m_generator)->*TMethod)(value);
        }

        LmbrCentral::DependencyNotificationBus::Event(GetEntityId(), &LmbrCentral::DependencyNotificationBus::Events::OnCompositionChanged);
    }

    int FastNoiseGradientComponent::GetRandomSeed() const
    {
        return m_configuration.m_seed;
    }

    void FastNoiseGradientComponent::SetRandomSeed(int seed)
    {
        // Some platforms require random seeds to be > 0.  Clamp to a positive range to ensure we're always safe.
        SetConfigValue<int, &FastNoiseGradientConfig::m_seed, &FastNoiseLite::SetSeed>(AZ::GetMax(seed, 1));
    }

    float FastNoiseGradientComponent::GetFrequency() const
    {
        return m_configuration.m_frequency;
    }
    
    void FastNoiseGradientComponent::SetFrequency(float freq)
    {
        SetConfigValue<float, &FastNoiseGradientConfig::m_frequency, &FastNoiseLite::SetFrequency>(freq);
    }

    FastNoiseLite::NoiseType FastNoiseGradientComponent::GetNoiseType() const
    {
        return m_configuration.m_noiseType;
    }

    void FastNoiseGradientComponent::SetNoiseType(FastNoiseLite::NoiseType type)
    {
        SetConfigValue<FastNoiseLite::NoiseType, &FastNoiseGradientConfig::m_noiseType, &FastNoiseLite::SetNoiseType>(type);
    }

    int FastNoiseGradientComponent::GetOctaves() const
    {
        return m_configuration.m_octaves;
    }

    void FastNoiseGradientComponent::SetOctaves(int octaves)
    {
        SetConfigValue<int, &FastNoiseGradientConfig::m_octaves, &FastNoiseLite ::SetFractalOctaves>(octaves);
    }

    float FastNoiseGradientComponent::GetLacunarity() const
    {
        return m_configuration.m_lacunarity;
    }

    void FastNoiseGradientComponent::SetLacunarity(float lacunarity)
    {
        SetConfigValue<float, &FastNoiseGradientConfig::m_lacunarity, &FastNoiseLite::SetFractalLacunarity>(lacunarity);
    }

    float FastNoiseGradientComponent::GetGain() const
    {
        return m_configuration.m_gain;
    }

    void FastNoiseGradientComponent::SetGain(float gain)
    {
        SetConfigValue<float, &FastNoiseGradientConfig::m_gain, &FastNoiseLite::SetFractalGain>(gain);
    }

    FastNoiseLite::FractalType FastNoiseGradientComponent::GetFractalType() const
    {
        return m_configuration.m_fractalType;
    }

    void FastNoiseGradientComponent::SetFractalType(FastNoiseLite::FractalType type)
    {
        SetConfigValue<FastNoiseLite::FractalType, &FastNoiseGradientConfig::m_fractalType, &FastNoiseLite::SetFractalType>(type);
    }

    FastNoiseLite::RotationType3D FastNoiseGradientComponent::GetRotationType3D() const
    {
        return m_configuration.m_rotationType3D;
    }

    void FastNoiseGradientComponent::SetRotationType3D(FastNoiseLite::RotationType3D type)
    {
        SetConfigValue<FastNoiseLite::RotationType3D, &FastNoiseGradientConfig::m_rotationType3D, &FastNoiseLite::SetRotationType3D>(type);
    }

    FastNoiseLite::DomainWarpType FastNoiseGradientComponent::GetDomainWarpType() const
    {
        return m_configuration.m_domainWarpType;
    }

    void FastNoiseGradientComponent::SetDomainWarpType(FastNoiseLite::DomainWarpType type)
    {
        SetConfigValue<FastNoiseLite::DomainWarpType, &FastNoiseGradientConfig::m_domainWarpType, &FastNoiseLite::SetDomainWarpType>(type);
    }

} // namespace FastNoiseGem
