/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/ComponentBus.h>
#include <AzCore/RTTI/TypeInfoSimple.h>

namespace GradientSignal
{
    //! Fractal applied on top of a FastNoise noise source.
    enum class FastNoiseFractalType : AZ::u8
    {
        None,
        FBm,
        Ridged,
    };

    //! Mirrors FastNoise::DistanceFunction.
    enum class FastNoiseDistanceFunction : AZ::u8
    {
        Euclidean,
        EuclideanSquared,
        Manhattan,
        Hybrid,
        MaxAxis,
        Minkowski,
    };

    //! How the noise output repeats across the XY plane.
    enum class FastNoiseTilingType : AZ::u8
    {
        None,
        Mirrored, //!< Tiles in X, Y and Z by mirroring the noise at every tile border.
        Seamless, //!< Tiles in X and Y by sampling the noise on a 4D torus; the output no longer varies along Z.
    };

    //! Mirrors FastNoise::CellularDistance::ReturnType.
    enum class FastNoiseCellularDistanceReturnType : AZ::u8
    {
        Index0,
        Index0Add1,
        Index0Sub1,
        Index0Mul1,
        Index0Div1,
    };
} // namespace GradientSignal

namespace AZ
{
    AZ_TYPE_INFO_SPECIALIZE(GradientSignal::FastNoiseFractalType, "{5B0C9F63-2E86-4E2B-9D7A-6A2F5C1C7E41}");
    AZ_TYPE_INFO_SPECIALIZE(GradientSignal::FastNoiseTilingType, "{1D4E6A80-3C7B-4F29-B5D1-9E0A2C4F6B35}");
    AZ_TYPE_INFO_SPECIALIZE(GradientSignal::FastNoiseDistanceFunction, "{C0E1B3B6-0B5F-4D84-8E6D-3F2E6B2A9D17}");
    AZ_TYPE_INFO_SPECIALIZE(GradientSignal::FastNoiseCellularDistanceReturnType, "{8F3A7D52-6C1E-4B8A-A0E4-2D9B7F5C3E68}");
} // namespace AZ

namespace GradientSignal
{
    //! Settings shared by every FastNoise gradient component.
    class FastNoiseGradientRequests
        : public AZ::ComponentBus
    {
    public:
        static const AZ::EBusHandlerPolicy HandlerPolicy = AZ::EBusHandlerPolicy::Single;

        virtual int GetRandomSeed() const = 0;
        virtual void SetRandomSeed(int seed) = 0;

        virtual float GetFrequency() const = 0;
        virtual void SetFrequency(float frequency) = 0;

        virtual FastNoiseFractalType GetFractalType() const = 0;
        virtual void SetFractalType(FastNoiseFractalType type) = 0;

        virtual int GetOctaves() const = 0;
        virtual void SetOctaves(int octaves) = 0;

        virtual float GetLacunarity() const = 0;
        virtual void SetLacunarity(float lacunarity) = 0;

        virtual float GetGain() const = 0;
        virtual void SetGain(float gain) = 0;

        virtual float GetWeightedStrength() const = 0;
        virtual void SetWeightedStrength(float weightedStrength) = 0;

        virtual FastNoiseTilingType GetTilingType() const = 0;
        virtual void SetTilingType(FastNoiseTilingType tilingType) = 0;

        virtual float GetTileSize() const = 0;
        virtual void SetTileSize(float tileSize) = 0;
    };

    using FastNoiseGradientRequestBus = AZ::EBus<FastNoiseGradientRequests>;

    //! Settings shared by the FastNoise cellular gradient components.
    class FastNoiseCellularGradientRequests
        : public AZ::ComponentBus
    {
    public:
        static const AZ::EBusHandlerPolicy HandlerPolicy = AZ::EBusHandlerPolicy::Single;

        virtual FastNoiseDistanceFunction GetDistanceFunction() const = 0;
        virtual void SetDistanceFunction(FastNoiseDistanceFunction distanceFunction) = 0;

        virtual float GetMinkowskiP() const = 0;
        virtual void SetMinkowskiP(float minkowskiP) = 0;

        virtual float GetGridJitter() const = 0;
        virtual void SetGridJitter(float gridJitter) = 0;

        virtual float GetSizeJitter() const = 0;
        virtual void SetSizeJitter(float sizeJitter) = 0;
    };

    using FastNoiseCellularGradientRequestBus = AZ::EBus<FastNoiseCellularGradientRequests>;
} // namespace GradientSignal
