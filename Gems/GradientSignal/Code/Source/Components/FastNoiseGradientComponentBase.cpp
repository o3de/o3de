/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "FastNoiseComponentUtils.h"
#include <LmbrCentral/Dependency/DependencyNotificationBus.h>

namespace GradientSignal
{
    namespace
    {
        using namespace FastNoiseUtils;

        static_assert(static_cast<int>(FastNoiseDistanceFunction::Euclidean) == static_cast<int>(FastNoise::DistanceFunction::Euclidean));
        static_assert(static_cast<int>(FastNoiseDistanceFunction::EuclideanSquared) == static_cast<int>(FastNoise::DistanceFunction::EuclideanSquared));
        static_assert(static_cast<int>(FastNoiseDistanceFunction::Manhattan) == static_cast<int>(FastNoise::DistanceFunction::Manhattan));
        static_assert(static_cast<int>(FastNoiseDistanceFunction::Hybrid) == static_cast<int>(FastNoise::DistanceFunction::Hybrid));
        static_assert(static_cast<int>(FastNoiseDistanceFunction::MaxAxis) == static_cast<int>(FastNoise::DistanceFunction::MaxAxis));
        static_assert(static_cast<int>(FastNoiseDistanceFunction::Minkowski) == static_cast<int>(FastNoise::DistanceFunction::Minkowski));

        // FastNoise noise returns values in [-1, 1], remap to the [0, 1] range of gradients.
        float RemapNoiseValue(float value)
        {
            // FastNoise's Euclidean cellular distance is NaN exactly at a cell center (0 * InvSqrt(0)), where the distance is 0.
            if (AZStd::isnan(value))
            {
                return 0.0f;
            }
            return AZ::GetClamp((value + 1.0f) * 0.5f, 0.0f, 1.0f);
        }

        // Folds a coordinate into [0, tileSize) by mirroring it at every tile border, producing a
        // triangle-wave domain that tiles continuously in every direction.
        float MirrorTileCoordinate(float value, float tileSize)
        {
            const float period = tileSize * 2.0f;
            float wrapped = AZStd::fmod(value, period);
            if (wrapped < 0.0f)
            {
                wrapped += period;
            }
            return wrapped > tileSize ? period - wrapped : wrapped;
        }

        // Maps a tiling position onto a 4D torus, the same construction FastNoise uses for GenTileable2D:
        // the ring circumference in noise space equals the tile size, so the noise wraps around seamlessly.
        void PositionToTorus4D(float x, float y, float tileSize, float& outX, float& outY, float& outZ, float& outW)
        {
            constexpr float TwoPi = 2.0f * AZ::Constants::Pi;
            const float radius = tileSize / TwoPi;
            // Normalize into the canonical tile first with fmod, which is exactly rounded: positions a whole number
            // of tiles apart produce bit-identical coordinates no matter how far they are from the origin, so even
            // the white noise hash repeats exactly and small tiles keep their tile-internal precision.
            float xReduced = AZStd::fmod(x, tileSize);
            float yReduced = AZStd::fmod(y, tileSize);
            if (xReduced < 0.0f)
            {
                xReduced += tileSize;
            }
            if (yReduced < 0.0f)
            {
                yReduced += tileSize;
            }
            // fmod returns negative zero at exact negative tile multiples; canonicalize it so the noise inputs
            // are bit-identical on both sides of the origin even for hash-based noises like white noise.
            if (xReduced == 0.0f)
            {
                xReduced = 0.0f;
            }
            if (yReduced == 0.0f)
            {
                yReduced = 0.0f;
            }
            const float xAngle = TwoPi * xReduced / tileSize;
            const float yAngle = TwoPi * yReduced / tileSize;
            outX = AZStd::cos(xAngle) * radius;
            outY = AZStd::cos(yAngle) * radius;
            outZ = AZStd::sin(xAngle) * radius;
            outW = AZStd::sin(yAngle) * radius;
        }

        bool IsSharedTypeReflectionNeeded(const AZ::SerializeContext& serializeContext, const AZ::TypeId& typeId)
        {
            const bool isReflected = serializeContext.FindClassData(typeId) != nullptr;
            return isReflected == serializeContext.IsRemovingReflection();
        }

        bool IsSharedBusReflectionNeeded(const AZ::BehaviorContext& behaviorContext, const char* busName)
        {
            const bool isReflected = behaviorContext.m_ebuses.contains(busName);
            return isReflected == behaviorContext.IsRemovingReflection();
        }

        template<typename TFractal>
        FastNoise::SmartNode<> CreateFractalNode(const FastNoiseGradientConfig& config, const FastNoise::SmartNode<>& source)
        {
            auto fractal = FastNoise::New<TFractal>();
            fractal->SetSource(source);
            fractal->SetOctaveCount(AZ::GetMax(config.m_octaves, 1));
            fractal->SetLacunarity(config.m_lacunarity);
            fractal->SetGain(config.m_gain);
            fractal->SetWeightedStrength(config.m_weightedStrength);
            return fractal;
        }

    } // namespace

    //////////////////////////////////////////////////////////////////////////
    // FastNoiseGradientConfig

    void FastNoiseGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseGradientConfig, AZ::ComponentConfig>()
                ->Version(0)
                ->Field("Seed", &FastNoiseGradientConfig::m_seed)
                ->Field("Frequency", &FastNoiseGradientConfig::m_frequency)
                ->Field("FractalType", &FastNoiseGradientConfig::m_fractalType)
                ->Field("Octaves", &FastNoiseGradientConfig::m_octaves)
                ->Field("Lacunarity", &FastNoiseGradientConfig::m_lacunarity)
                ->Field("Gain", &FastNoiseGradientConfig::m_gain)
                ->Field("WeightedStrength", &FastNoiseGradientConfig::m_weightedStrength)
                ->Field("TilingType", &FastNoiseGradientConfig::m_tilingType)
                ->Field("TileSize", &FastNoiseGradientConfig::m_tileSize)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoiseGradientConfig>("FastNoise Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_seed, QT_TRANSLATE_NOOP("GradientSignal", "Random Seed"), QT_TRANSLATE_NOOP("GradientSignal", "Using different seeds will cause the noise output to change"))
                    ->Attribute(AZ::Edit::Attributes::Min, std::numeric_limits<int>::min())
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<int>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMin, 1)
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 100)
                    ->Attribute(AZ::Edit::Attributes::Step, 10)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_frequency, QT_TRANSLATE_NOOP("GradientSignal", "Frequency"), QT_TRANSLATE_NOOP("GradientSignal", "Higher frequencies are more coarse"))
                    ->Attribute(AZ::Edit::Attributes::DisplayDecimals, 4)
                    ->Attribute(AZ::Edit::Attributes::Min, MinFrequency)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 8.0f)
                    ->Attribute(AZ::Edit::Attributes::SliderCurveMidpoint, 0.25) // Give improved precision at smaller frequencies
                    ->Attribute(AZ::Edit::Attributes::Step, 0.25f)
                    ->ClassElement(AZ::Edit::ClassElements::Group, QT_TRANSLATE_NOOP("GradientSignal", "Fractal"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_fractalType, QT_TRANSLATE_NOOP("GradientSignal", "Fractal Type"), QT_TRANSLATE_NOOP("GradientSignal", "Combines multiple octaves of the noise"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::EntireTree)
                    ->EnumAttribute(FastNoiseFractalType::None, QT_TRANSLATE_NOOP("GradientSignal", "None"))
                    ->EnumAttribute(FastNoiseFractalType::FBm, QT_TRANSLATE_NOOP("GradientSignal", "FBm"))
                    ->EnumAttribute(FastNoiseFractalType::Ridged, QT_TRANSLATE_NOOP("GradientSignal", "Ridged"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_octaves, QT_TRANSLATE_NOOP("GradientSignal", "Octaves"), QT_TRANSLATE_NOOP("GradientSignal", "Each octave adds finer detail at higher frequencies"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 1)
                    ->Attribute(AZ::Edit::Attributes::Max, 16)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_lacunarity, QT_TRANSLATE_NOOP("GradientSignal", "Lacunarity"), QT_TRANSLATE_NOOP("GradientSignal", "Frequency multiplier between each octave"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 5.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_gain, QT_TRANSLATE_NOOP("GradientSignal", "Gain"), QT_TRANSLATE_NOOP("GradientSignal", "Relative strength of noise from each octave"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 5.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_weightedStrength, QT_TRANSLATE_NOOP("GradientSignal", "Weighted Strength"), QT_TRANSLATE_NOOP("GradientSignal", "Keep 0 for standard fractal behaviour, higher values reduce the contribution of octaves where earlier octaves are low"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, 1.0f)
                    ->ClassElement(AZ::Edit::ClassElements::Group, QT_TRANSLATE_NOOP("GradientSignal", "Tiling"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseGradientConfig::m_tilingType, QT_TRANSLATE_NOOP("GradientSignal", "Tiling Type"), QT_TRANSLATE_NOOP("GradientSignal", "How the noise repeats: Mirrored reflects the noise at every tile border, Seamless tiles seamlessly in X and Y but no longer varies along Z"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::EntireTree)
                    ->EnumAttribute(FastNoiseTilingType::None, QT_TRANSLATE_NOOP("GradientSignal", "None"))
                    ->EnumAttribute(FastNoiseTilingType::Mirrored, QT_TRANSLATE_NOOP("GradientSignal", "Mirrored"))
                    ->EnumAttribute(FastNoiseTilingType::Seamless, QT_TRANSLATE_NOOP("GradientSignal", "Seamless"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseGradientConfig::m_tileSize, QT_TRANSLATE_NOOP("GradientSignal", "Tile Size"), QT_TRANSLATE_NOOP("GradientSignal", "The size of one tile in noise units"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseGradientConfig::GetTileSizeVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, MinTileSize)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 1024.0f)
                    ;
            }
        }
    }

    bool FastNoiseGradientConfig::operator==(const FastNoiseGradientConfig& rhs) const
    {
        return (m_seed == rhs.m_seed)
            && (m_frequency == rhs.m_frequency)
            && (m_fractalType == rhs.m_fractalType)
            && (m_octaves == rhs.m_octaves)
            && (m_lacunarity == rhs.m_lacunarity)
            && (m_gain == rhs.m_gain)
            && (m_weightedStrength == rhs.m_weightedStrength)
            && (m_tilingType == rhs.m_tilingType)
            && (m_tileSize == rhs.m_tileSize);
    }

    AZ::u32 FastNoiseGradientConfig::GetFractalParameterVisibility() const
    {
        return m_fractalType != FastNoiseFractalType::None ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }

    AZ::u32 FastNoiseGradientConfig::GetTileSizeVisibility() const
    {
        return m_tilingType != FastNoiseTilingType::None ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }

    //////////////////////////////////////////////////////////////////////////
    // FastNoiseCellularGradientConfig

    void FastNoiseCellularGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseCellularGradientConfig, FastNoiseGradientConfig>()
                ->Version(0)
                ->Field("DistanceFunction", &FastNoiseCellularGradientConfig::m_distanceFunction)
                ->Field("MinkowskiP", &FastNoiseCellularGradientConfig::m_minkowskiP)
                ->Field("GridJitter", &FastNoiseCellularGradientConfig::m_gridJitter)
                ->Field("SizeJitter", &FastNoiseCellularGradientConfig::m_sizeJitter)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoiseCellularGradientConfig>("FastNoise Cellular Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->ClassElement(AZ::Edit::ClassElements::Group, QT_TRANSLATE_NOOP("GradientSignal", "Cellular"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoiseCellularGradientConfig::m_distanceFunction, QT_TRANSLATE_NOOP("GradientSignal", "Distance Function"), QT_TRANSLATE_NOOP("GradientSignal", "How the distance to the closest cells is calculated"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::EntireTree)
                    ->EnumAttribute(FastNoiseDistanceFunction::Euclidean, QT_TRANSLATE_NOOP("GradientSignal", "Euclidean"))
                    ->EnumAttribute(FastNoiseDistanceFunction::EuclideanSquared, QT_TRANSLATE_NOOP("GradientSignal", "Euclidean Squared"))
                    ->EnumAttribute(FastNoiseDistanceFunction::Manhattan, QT_TRANSLATE_NOOP("GradientSignal", "Manhattan"))
                    ->EnumAttribute(FastNoiseDistanceFunction::Hybrid, QT_TRANSLATE_NOOP("GradientSignal", "Hybrid"))
                    ->EnumAttribute(FastNoiseDistanceFunction::MaxAxis, QT_TRANSLATE_NOOP("GradientSignal", "Max Axis"))
                    ->EnumAttribute(FastNoiseDistanceFunction::Minkowski, QT_TRANSLATE_NOOP("GradientSignal", "Minkowski"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseCellularGradientConfig::m_minkowskiP, QT_TRANSLATE_NOOP("GradientSignal", "Minkowski P"), QT_TRANSLATE_NOOP("GradientSignal", "1 = Manhattan, 2 = Euclidean"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoiseCellularGradientConfig::GetMinkowskiParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, MinMinkowskiP)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 4.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseCellularGradientConfig::m_gridJitter, QT_TRANSLATE_NOOP("GradientSignal", "Grid Jitter"), QT_TRANSLATE_NOOP("GradientSignal", "How much to displace cells from their uniform grid position"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 2.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoiseCellularGradientConfig::m_sizeJitter, QT_TRANSLATE_NOOP("GradientSignal", "Size Jitter"), QT_TRANSLATE_NOOP("GradientSignal", "Applies a random multiplier to each cell's distance calculation"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 1.0f)
                    ;
            }
        }
    }

    bool FastNoiseCellularGradientConfig::operator==(const FastNoiseCellularGradientConfig& rhs) const
    {
        return FastNoiseGradientConfig::operator==(rhs)
            && (m_distanceFunction == rhs.m_distanceFunction)
            && (m_minkowskiP == rhs.m_minkowskiP)
            && (m_gridJitter == rhs.m_gridJitter)
            && (m_sizeJitter == rhs.m_sizeJitter);
    }

    AZ::u32 FastNoiseCellularGradientConfig::GetMinkowskiParameterVisibility() const
    {
        return m_distanceFunction == FastNoiseDistanceFunction::Minkowski ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }
    //////////////////////////////////////////////////////////////////////////
    // FastNoiseGradientComponentBase

    FastNoiseGradientComponentBase::FastNoiseGradientComponentBase()
        : m_generator(AZStd::make_unique<FastNoiseGenerator>())
    {
    }

    FastNoiseGradientComponentBase::~FastNoiseGradientComponentBase() = default;

    void FastNoiseGradientComponentBase::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void FastNoiseGradientComponentBase::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void FastNoiseGradientComponentBase::GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientTransformService"));
    }

    void FastNoiseGradientComponentBase::Reflect(AZ::ReflectContext* context)
    {
        // Every FastNoise component reflects its base classes, so the shared types are only reflected once.
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context);
            serializeContext && IsSharedTypeReflectionNeeded(*serializeContext, azrtti_typeid<FastNoiseGradientComponentBase>()))
        {
            FastNoiseGradientConfig::Reflect(context);

            serializeContext->Class<FastNoiseGradientComponentBase, AZ::Component>()
                ->Version(0)
                ;
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context);
            behaviorContext && IsSharedBusReflectionNeeded(*behaviorContext, "FastNoiseGradientRequestBus"))
        {
            behaviorContext->EBus<FastNoiseGradientRequestBus>("FastNoiseGradientRequestBus")
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Event("GetRandomSeed", &FastNoiseGradientRequestBus::Events::GetRandomSeed)
                ->Event("SetRandomSeed", &FastNoiseGradientRequestBus::Events::SetRandomSeed)
                ->VirtualProperty("RandomSeed", "GetRandomSeed", "SetRandomSeed")
                ->Event("GetFrequency", &FastNoiseGradientRequestBus::Events::GetFrequency)
                ->Event("SetFrequency", &FastNoiseGradientRequestBus::Events::SetFrequency)
                ->VirtualProperty("Frequency", "GetFrequency", "SetFrequency")
                ->Event("GetFractalType", &FastNoiseGradientRequestBus::Events::GetFractalType)
                ->Event("SetFractalType", &FastNoiseGradientRequestBus::Events::SetFractalType)
                ->VirtualProperty("FractalType", "GetFractalType", "SetFractalType")
                ->Event("GetOctaves", &FastNoiseGradientRequestBus::Events::GetOctaves)
                ->Event("SetOctaves", &FastNoiseGradientRequestBus::Events::SetOctaves)
                ->VirtualProperty("Octaves", "GetOctaves", "SetOctaves")
                ->Event("GetLacunarity", &FastNoiseGradientRequestBus::Events::GetLacunarity)
                ->Event("SetLacunarity", &FastNoiseGradientRequestBus::Events::SetLacunarity)
                ->VirtualProperty("Lacunarity", "GetLacunarity", "SetLacunarity")
                ->Event("GetGain", &FastNoiseGradientRequestBus::Events::GetGain)
                ->Event("SetGain", &FastNoiseGradientRequestBus::Events::SetGain)
                ->VirtualProperty("Gain", "GetGain", "SetGain")
                ->Event("GetWeightedStrength", &FastNoiseGradientRequestBus::Events::GetWeightedStrength)
                ->Event("SetWeightedStrength", &FastNoiseGradientRequestBus::Events::SetWeightedStrength)
                ->VirtualProperty("WeightedStrength", "GetWeightedStrength", "SetWeightedStrength")
                ->Event("GetTilingType", &FastNoiseGradientRequestBus::Events::GetTilingType)
                ->Event("SetTilingType", &FastNoiseGradientRequestBus::Events::SetTilingType)
                ->VirtualProperty("TilingType", "GetTilingType", "SetTilingType")
                ->Event("GetTileSize", &FastNoiseGradientRequestBus::Events::GetTileSize)
                ->Event("SetTileSize", &FastNoiseGradientRequestBus::Events::SetTileSize)
                ->VirtualProperty("TileSize", "GetTileSize", "SetTileSize")
                ;
        }
    }

    void FastNoiseGradientComponentBase::Activate()
    {
        // This will immediately call OnGradientTransformChanged and initialize m_gradientTransform.
        GradientSignal::GradientTransformNotificationBus::Handler::BusConnect(GetEntityId());

        {
            AZStd::unique_lock lock(m_queryMutex);
            RebuildGenerator();
        }

        FastNoiseGradientRequestBus::Handler::BusConnect(GetEntityId());

        // Connect to GradientRequestBus last so that everything is initialized before listening for gradient queries.
        GradientSignal::GradientRequestBus::Handler::BusConnect(GetEntityId());
    }

    void FastNoiseGradientComponentBase::Deactivate()
    {
        // Disconnect from GradientRequestBus first to ensure no queries are in process when deactivating.
        GradientSignal::GradientRequestBus::Handler::BusDisconnect();

        FastNoiseGradientRequestBus::Handler::BusDisconnect();
        GradientSignal::GradientTransformNotificationBus::Handler::BusDisconnect();

        AZStd::unique_lock lock(m_queryMutex);
        m_generator->m_root = {};
        m_generator->m_source = {};
    }

    void FastNoiseGradientComponentBase::RebuildGenerator()
    {
        const FastNoiseGradientConfig& config = GetBaseConfiguration();

        CreateSourceNode(*m_generator);

        switch (config.m_fractalType)
        {
        case FastNoiseFractalType::FBm:
            m_generator->m_root = CreateFractalNode<FastNoise::FractalFBm>(config, m_generator->m_source);
            break;
        case FastNoiseFractalType::Ridged:
            m_generator->m_root = CreateFractalNode<FastNoise::FractalRidged>(config, m_generator->m_source);
            break;
        default:
            m_generator->m_root = m_generator->m_source;
            break;
        }
    }

    template<typename TModifier>
    void FastNoiseGradientComponentBase::ModifyConfiguration(TModifier&& modifier)
    {
        // Only hold the lock while we're changing the data. Don't hold onto it during the OnCompositionChanged call, because that can
        // execute an arbitrary amount of logic, including calls back to this component.
        {
            AZStd::unique_lock lock(m_queryMutex);
            modifier();
            RebuildGenerator();
        }

        LmbrCentral::DependencyNotificationBus::Event(GetEntityId(), &LmbrCentral::DependencyNotificationBus::Events::OnCompositionChanged);
    }

    void FastNoiseGradientComponentBase::OnGradientTransformChanged(const GradientSignal::GradientTransform& newTransform)
    {
        AZStd::unique_lock lock(m_queryMutex);
        m_gradientTransform = newTransform;
    }

    float FastNoiseGradientComponentBase::GetValue(const GradientSignal::GradientSampleParams& sampleParams) const
    {
        AZ::Vector3 uvw;
        bool wasPointRejected = false;

        AZStd::shared_lock lock(m_queryMutex);

        m_gradientTransform.TransformPositionToUVW(sampleParams.m_position, uvw, wasPointRejected);

        if (wasPointRejected || !m_generator->m_root)
        {
            return 0.0f;
        }

        const FastNoiseGradientConfig& config = GetBaseConfiguration();
        const float tileSize = AZ::GetMax(config.m_tileSize, MinTileSize);

        switch (config.m_tilingType)
        {
        case FastNoiseTilingType::Mirrored:
            return RemapNoiseValue(m_generator->m_root->GenSingle3D(
                MirrorTileCoordinate(uvw.GetX(), tileSize),
                MirrorTileCoordinate(uvw.GetY(), tileSize),
                MirrorTileCoordinate(uvw.GetZ(), tileSize),
                config.m_seed));
        case FastNoiseTilingType::Seamless:
        {
            float torusX, torusY, torusZ, torusW;
            PositionToTorus4D(uvw.GetX(), uvw.GetY(), tileSize, torusX, torusY, torusZ, torusW);
            return RemapNoiseValue(m_generator->m_root->GenSingle4D(torusX, torusY, torusZ, torusW, config.m_seed));
        }
        default:
            return RemapNoiseValue(m_generator->m_root->GenSingle3D(uvw.GetX(), uvw.GetY(), uvw.GetZ(), config.m_seed));
        }
    }

    void FastNoiseGradientComponentBase::GetValues(AZStd::span<const AZ::Vector3> positions, AZStd::span<float> outValues) const
    {
        if (positions.size() != outValues.size())
        {
            AZ_Assert(false, "input and output lists are different sizes (%zu vs %zu).", positions.size(), outValues.size());
            return;
        }

        AZStd::shared_lock lock(m_queryMutex);

        if (!m_generator->m_root)
        {
            AZStd::fill(outValues.begin(), outValues.end(), 0.0f);
            return;
        }

        // Positions are generated in fixed size batches so that FastNoise can process them with SIMD.
        constexpr size_t BatchSize = 256;
        float xPositions[BatchSize];
        float yPositions[BatchSize];
        float zPositions[BatchSize];
        float wPositions[BatchSize];
        float noiseValues[BatchSize];
        size_t outIndices[BatchSize];

        const FastNoiseGradientConfig& config = GetBaseConfiguration();
        const int seed = config.m_seed;
        const float tileSize = AZ::GetMax(config.m_tileSize, MinTileSize);
        AZ::Vector3 uvw;

        for (size_t batchStart = 0; batchStart < positions.size(); batchStart += BatchSize)
        {
            const size_t batchEnd = AZStd::min(batchStart + BatchSize, positions.size());
            size_t batchCount = 0;

            for (size_t index = batchStart; index < batchEnd; index++)
            {
                bool wasPointRejected = false;
                m_gradientTransform.TransformPositionToUVW(positions[index], uvw, wasPointRejected);

                if (wasPointRejected)
                {
                    outValues[index] = 0.0f;
                    continue;
                }

                switch (config.m_tilingType)
                {
                case FastNoiseTilingType::Mirrored:
                    xPositions[batchCount] = MirrorTileCoordinate(uvw.GetX(), tileSize);
                    yPositions[batchCount] = MirrorTileCoordinate(uvw.GetY(), tileSize);
                    zPositions[batchCount] = MirrorTileCoordinate(uvw.GetZ(), tileSize);
                    break;
                case FastNoiseTilingType::Seamless:
                    PositionToTorus4D(uvw.GetX(), uvw.GetY(), tileSize, xPositions[batchCount], yPositions[batchCount], zPositions[batchCount], wPositions[batchCount]);
                    break;
                default:
                    xPositions[batchCount] = uvw.GetX();
                    yPositions[batchCount] = uvw.GetY();
                    zPositions[batchCount] = uvw.GetZ();
                    break;
                }
                outIndices[batchCount] = index;
                batchCount++;
            }

            if (batchCount == 0)
            {
                continue;
            }

            if (config.m_tilingType == FastNoiseTilingType::Seamless)
            {
                m_generator->m_root->GenPositionArray4D(
                    noiseValues, static_cast<int>(batchCount), xPositions, yPositions, zPositions, wPositions, 0.0f, 0.0f, 0.0f, 0.0f, seed);
            }
            else
            {
                m_generator->m_root->GenPositionArray3D(
                    noiseValues, static_cast<int>(batchCount), xPositions, yPositions, zPositions, 0.0f, 0.0f, 0.0f, seed);
            }

            for (size_t batchIndex = 0; batchIndex < batchCount; batchIndex++)
            {
                outValues[outIndices[batchIndex]] = RemapNoiseValue(noiseValues[batchIndex]);
            }
        }
    }

    int FastNoiseGradientComponentBase::GetRandomSeed() const
    {
        return GetBaseConfiguration().m_seed;
    }

    void FastNoiseGradientComponentBase::SetRandomSeed(int seed)
    {
        ModifyConfiguration([this, seed]() { GetBaseConfiguration().m_seed = seed; });
    }

    float FastNoiseGradientComponentBase::GetFrequency() const
    {
        return GetBaseConfiguration().m_frequency;
    }

    void FastNoiseGradientComponentBase::SetFrequency(float frequency)
    {
        ModifyConfiguration([this, frequency]() { GetBaseConfiguration().m_frequency = AZ::GetMax(frequency, MinFrequency); });
    }

    FastNoiseFractalType FastNoiseGradientComponentBase::GetFractalType() const
    {
        return GetBaseConfiguration().m_fractalType;
    }

    void FastNoiseGradientComponentBase::SetFractalType(FastNoiseFractalType type)
    {
        ModifyConfiguration([this, type]() { GetBaseConfiguration().m_fractalType = type; });
    }

    int FastNoiseGradientComponentBase::GetOctaves() const
    {
        return GetBaseConfiguration().m_octaves;
    }

    void FastNoiseGradientComponentBase::SetOctaves(int octaves)
    {
        ModifyConfiguration([this, octaves]() { GetBaseConfiguration().m_octaves = AZ::GetMax(octaves, 1); });
    }

    float FastNoiseGradientComponentBase::GetLacunarity() const
    {
        return GetBaseConfiguration().m_lacunarity;
    }

    void FastNoiseGradientComponentBase::SetLacunarity(float lacunarity)
    {
        ModifyConfiguration([this, lacunarity]() { GetBaseConfiguration().m_lacunarity = lacunarity; });
    }

    float FastNoiseGradientComponentBase::GetGain() const
    {
        return GetBaseConfiguration().m_gain;
    }

    void FastNoiseGradientComponentBase::SetGain(float gain)
    {
        ModifyConfiguration([this, gain]() { GetBaseConfiguration().m_gain = gain; });
    }

    float FastNoiseGradientComponentBase::GetWeightedStrength() const
    {
        return GetBaseConfiguration().m_weightedStrength;
    }

    void FastNoiseGradientComponentBase::SetWeightedStrength(float weightedStrength)
    {
        ModifyConfiguration([this, weightedStrength]() { GetBaseConfiguration().m_weightedStrength = weightedStrength; });
    }

    //////////////////////////////////////////////////////////////////////////
    // FastNoiseCellularGradientComponentBase

    void FastNoiseCellularGradientComponentBase::Reflect(AZ::ReflectContext* context)
    {
        FastNoiseGradientComponentBase::Reflect(context);
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context);
            serializeContext && IsSharedTypeReflectionNeeded(*serializeContext, azrtti_typeid<FastNoiseCellularGradientComponentBase>()))
        {
            FastNoiseCellularGradientConfig::Reflect(context);

            serializeContext->Class<FastNoiseCellularGradientComponentBase, FastNoiseGradientComponentBase>()
                ->Version(0)
                ;
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context);
            behaviorContext && IsSharedBusReflectionNeeded(*behaviorContext, "FastNoiseCellularGradientRequestBus"))
        {
            behaviorContext->EBus<FastNoiseCellularGradientRequestBus>("FastNoiseCellularGradientRequestBus")
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Event("GetDistanceFunction", &FastNoiseCellularGradientRequestBus::Events::GetDistanceFunction)
                ->Event("SetDistanceFunction", &FastNoiseCellularGradientRequestBus::Events::SetDistanceFunction)
                ->VirtualProperty("DistanceFunction", "GetDistanceFunction", "SetDistanceFunction")
                ->Event("GetMinkowskiP", &FastNoiseCellularGradientRequestBus::Events::GetMinkowskiP)
                ->Event("SetMinkowskiP", &FastNoiseCellularGradientRequestBus::Events::SetMinkowskiP)
                ->VirtualProperty("MinkowskiP", "GetMinkowskiP", "SetMinkowskiP")
                ->Event("GetGridJitter", &FastNoiseCellularGradientRequestBus::Events::GetGridJitter)
                ->Event("SetGridJitter", &FastNoiseCellularGradientRequestBus::Events::SetGridJitter)
                ->VirtualProperty("GridJitter", "GetGridJitter", "SetGridJitter")
                ->Event("GetSizeJitter", &FastNoiseCellularGradientRequestBus::Events::GetSizeJitter)
                ->Event("SetSizeJitter", &FastNoiseCellularGradientRequestBus::Events::SetSizeJitter)
                ->VirtualProperty("SizeJitter", "GetSizeJitter", "SetSizeJitter")
                ;
        }
    }

    void FastNoiseCellularGradientComponentBase::Activate()
    {
        FastNoiseGradientComponentBase::Activate();
        FastNoiseCellularGradientRequestBus::Handler::BusConnect(GetEntityId());
    }

    void FastNoiseCellularGradientComponentBase::Deactivate()
    {
        FastNoiseCellularGradientRequestBus::Handler::BusDisconnect();
        FastNoiseGradientComponentBase::Deactivate();
    }

    FastNoiseDistanceFunction FastNoiseCellularGradientComponentBase::GetDistanceFunction() const
    {
        return GetCellularConfiguration().m_distanceFunction;
    }

    void FastNoiseCellularGradientComponentBase::SetDistanceFunction(FastNoiseDistanceFunction distanceFunction)
    {
        ModifyConfiguration([this, distanceFunction]() { GetCellularConfiguration().m_distanceFunction = distanceFunction; });
    }

    float FastNoiseCellularGradientComponentBase::GetMinkowskiP() const
    {
        return GetCellularConfiguration().m_minkowskiP;
    }

    void FastNoiseCellularGradientComponentBase::SetMinkowskiP(float minkowskiP)
    {
        ModifyConfiguration([this, minkowskiP]() { GetCellularConfiguration().m_minkowskiP = AZ::GetMax(minkowskiP, MinMinkowskiP); });
    }

    float FastNoiseCellularGradientComponentBase::GetGridJitter() const
    {
        return GetCellularConfiguration().m_gridJitter;
    }

    void FastNoiseCellularGradientComponentBase::SetGridJitter(float gridJitter)
    {
        ModifyConfiguration([this, gridJitter]() { GetCellularConfiguration().m_gridJitter = gridJitter; });
    }

    float FastNoiseCellularGradientComponentBase::GetSizeJitter() const
    {
        return GetCellularConfiguration().m_sizeJitter;
    }

    void FastNoiseCellularGradientComponentBase::SetSizeJitter(float sizeJitter)
    {
        ModifyConfiguration([this, sizeJitter]() { GetCellularConfiguration().m_sizeJitter = sizeJitter; });
    }

    FastNoiseTilingType FastNoiseGradientComponentBase::GetTilingType() const
    {
        return GetBaseConfiguration().m_tilingType;
    }

    void FastNoiseGradientComponentBase::SetTilingType(FastNoiseTilingType tilingType)
    {
        ModifyConfiguration([this, tilingType]() { GetBaseConfiguration().m_tilingType = tilingType; });
    }

    float FastNoiseGradientComponentBase::GetTileSize() const
    {
        return GetBaseConfiguration().m_tileSize;
    }

    void FastNoiseGradientComponentBase::SetTileSize(float tileSize)
    {
        ModifyConfiguration([this, tileSize]() { GetBaseConfiguration().m_tileSize = AZ::GetMax(tileSize, MinTileSize); });
    }

} // namespace GradientSignal
