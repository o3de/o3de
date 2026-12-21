/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/ComponentBus.h>

#include <External/FastNoiseLite/FastNoiseLite.h>

namespace FastNoiseGem
{
    class FastNoiseGradientRequests
        : public AZ::ComponentBus
    {
    public:
        /**
         * Overrides the default AZ::EBusTraits handler policy to allow one
         * listener only.
         */
        static const AZ::EBusHandlerPolicy HandlerPolicy = AZ::EBusHandlerPolicy::Single;

        virtual int GetRandomSeed() const = 0;
        virtual void SetRandomSeed(int seed) = 0;

        virtual float GetFrequency() const = 0;
        virtual void SetFrequency(float freq) = 0;


        virtual FastNoiseLite::NoiseType GetNoiseType() const = 0;
        virtual void SetNoiseType(FastNoiseLite::NoiseType type) = 0;

        virtual int GetOctaves() const = 0;
        virtual void SetOctaves(int octaves) = 0;

        virtual float GetLacunarity() const = 0;
        virtual void SetLacunarity(float lacunarity) = 0;

        virtual float GetGain() const = 0;
        virtual void SetGain(float gain) = 0;

        virtual FastNoiseLite::FractalType GetFractalType() const = 0;
        virtual void SetFractalType(FastNoiseLite::FractalType type) = 0;

        virtual FastNoiseLite::RotationType3D GetRotationType3D() const = 0;
        virtual void SetRotationType3D(FastNoiseLite::RotationType3D type) = 0;

        virtual FastNoiseLite::DomainWarpType GetDomainWarpType() const = 0;
        virtual void SetDomainWarpType(FastNoiseLite::DomainWarpType type) = 0;
    };

    using FastNoiseGradientRequestBus = AZ::EBus<FastNoiseGradientRequests>;
}
