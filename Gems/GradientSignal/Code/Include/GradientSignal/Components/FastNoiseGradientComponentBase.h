/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/Component.h>
#include <AzCore/RTTI/TypeInfo.h>
#include <AzCore/std/parallel/shared_mutex.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <GradientSignal/Ebuses/GradientRequestBus.h>
#include <GradientSignal/Ebuses/GradientTransformRequestBus.h>
#include <GradientSignal/Ebuses/FastNoiseGradientRequestBus.h>

// FastNoise declares a 'FastNoise' namespace, which collides with the 'FastNoise' class of the legacy FastNoise library
// used by FastNoiseGradientComponent. The FastNoise types are therefore kept out of the component headers.

namespace LmbrCentral
{
    template<typename, typename>
    class EditorWrappedComponentBase;
}

namespace GradientSignal
{
    struct FastNoiseGenerator;

    //! Shared configuration of every FastNoise noise component.
    class FastNoiseGradientConfig
        : public AZ::ComponentConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoiseGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoiseGradientConfig, "{2B0D6D0E-7F4B-4A58-9E3E-53F0C3A4D7B1}", AZ::ComponentConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoiseGradientConfig& rhs) const;

        AZ::u32 GetFractalParameterVisibility() const;
        AZ::u32 GetTileSizeVisibility() const;

        int m_seed = 1;
        float m_frequency = 1.0f;

        FastNoiseFractalType m_fractalType = FastNoiseFractalType::None;
        int m_octaves = 3;
        float m_lacunarity = 2.0f;
        float m_gain = 0.5f;
        float m_weightedStrength = 0.0f;

        FastNoiseTilingType m_tilingType = FastNoiseTilingType::None;
        float m_tileSize = 128.0f;
    };

    //! Shared configuration of the FastNoise cellular noise components.
    class FastNoiseCellularGradientConfig
        : public FastNoiseGradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoiseCellularGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoiseCellularGradientConfig, "{4C6E8A0B-3D5F-4B27-9A1C-8E0F2A4B6D73}", FastNoiseGradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoiseCellularGradientConfig& rhs) const;

        AZ::u32 GetMinkowskiParameterVisibility() const;

        FastNoiseDistanceFunction m_distanceFunction = FastNoiseDistanceFunction::EuclideanSquared;
        float m_minkowskiP = 1.5f;
        float m_gridJitter = 1.0f;
        float m_sizeJitter = 0.0f;
    };

    //! Implements the gradient queries for a FastNoise node tree. Each noise type derives from this and builds its source node.
    class FastNoiseGradientComponentBase
        : public AZ::Component
        , private GradientSignal::GradientRequestBus::Handler
        , private GradientSignal::GradientTransformNotificationBus::Handler
        , private FastNoiseGradientRequestBus::Handler
    {
    public:
        AZ_RTTI(FastNoiseGradientComponentBase, "{6B8D0F2A-4C5E-4A3B-9D7F-1B3D5F7A9C06}", AZ::Component);
        static void GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& services);
        static void GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& services);
        static void GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& services);
        static void Reflect(AZ::ReflectContext* context);

        FastNoiseGradientComponentBase();
        ~FastNoiseGradientComponentBase() override;

        // AZ::Component overrides...
        void Activate() override;
        void Deactivate() override;

        // GradientRequestBus overrides...
        float GetValue(const GradientSignal::GradientSampleParams& sampleParams) const override;
        void GetValues(AZStd::span<const AZ::Vector3> positions, AZStd::span<float> outValues) const override;

    protected:
        virtual FastNoiseGradientConfig& GetBaseConfiguration() = 0;
        virtual const FastNoiseGradientConfig& GetBaseConfiguration() const = 0;

        //! Creates the noise source node; the base class wraps it in the configured fractal.
        virtual void CreateSourceNode(FastNoiseGenerator& generator) const = 0;

        //! Applies a configuration change, rebuilds the node tree and notifies dependents.
        template<typename TModifier>
        void ModifyConfiguration(TModifier&& modifier);

    private:
        void RebuildGenerator();

        // GradientTransformNotificationBus overrides...
        void OnGradientTransformChanged(const GradientSignal::GradientTransform& newTransform) override;

        // FastNoiseGradientRequestBus overrides...
        int GetRandomSeed() const override;
        void SetRandomSeed(int seed) override;
        float GetFrequency() const override;
        void SetFrequency(float frequency) override;
        FastNoiseFractalType GetFractalType() const override;
        void SetFractalType(FastNoiseFractalType type) override;
        int GetOctaves() const override;
        void SetOctaves(int octaves) override;
        float GetLacunarity() const override;
        void SetLacunarity(float lacunarity) override;
        float GetGain() const override;
        void SetGain(float gain) override;
        float GetWeightedStrength() const override;
        void SetWeightedStrength(float weightedStrength) override;
        FastNoiseTilingType GetTilingType() const override;
        void SetTilingType(FastNoiseTilingType tilingType) override;
        float GetTileSize() const override;
        void SetTileSize(float tileSize) override;

        AZStd::unique_ptr<FastNoiseGenerator> m_generator;
        GradientSignal::GradientTransform m_gradientTransform;
        mutable AZStd::shared_mutex m_queryMutex;
    };

    //! Adds the FastNoiseCellularGradientRequestBus to the cellular noise components.
    class FastNoiseCellularGradientComponentBase
        : public FastNoiseGradientComponentBase
        , private FastNoiseCellularGradientRequestBus::Handler
    {
    public:
        AZ_RTTI(FastNoiseCellularGradientComponentBase, "{8D0F2B4C-6E7A-4C5D-B1F3-3D5F7B9C1E28}", FastNoiseGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        // AZ::Component overrides...
        void Activate() override;
        void Deactivate() override;

    protected:
        virtual FastNoiseCellularGradientConfig& GetCellularConfiguration() = 0;
        virtual const FastNoiseCellularGradientConfig& GetCellularConfiguration() const = 0;

    private:
        // FastNoiseCellularGradientRequestBus overrides...
        FastNoiseDistanceFunction GetDistanceFunction() const override;
        void SetDistanceFunction(FastNoiseDistanceFunction distanceFunction) override;
        float GetMinkowskiP() const override;
        void SetMinkowskiP(float minkowskiP) override;
        float GetGridJitter() const override;
        void SetGridJitter(float gridJitter) override;
        float GetSizeJitter() const override;
        void SetSizeJitter(float sizeJitter) override;
    };
} // namespace GradientSignal
