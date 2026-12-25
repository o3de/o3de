/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#ifdef HAVE_BENCHMARK

#include <AzTest/AzTest.h>

#include <AzCore/Math/Vector3.h>
#include <FastNoiseGradientComponent.h>
#include <FastNoiseTest.h>
#include <GradientSignalTestHelpers.h>
#include <GradientSignal/Components/GradientTransformComponent.h>
#include <GradientSignal/Ebuses/GradientRequestBus.h>
#include <GradientSignal/Ebuses/GradientTransformModifierRequestBus.h>
#include <GradientSignal/GradientSampler.h>
#include <LmbrCentral/Shape/BoxShapeComponentBus.h>

namespace UnitTest
{
    class FastNoiseGetValues
        : public ::benchmark::Fixture
    {
    public:
        void RunGetValueOrGetValuesBenchmark(benchmark::State& state, FastNoiseLite::NoiseType noiseType)
        {
            AZ::Entity* noiseEntity = aznew AZ::Entity("noise_entity");
            ASSERT_TRUE(noiseEntity != nullptr);
            noiseEntity->CreateComponent<AzFramework::TransformComponent>();
            noiseEntity->CreateComponent(LmbrCentral::BoxShapeComponentTypeId);
            noiseEntity->CreateComponent<GradientSignal::GradientTransformComponent>();

            // Set up a FastNoise component with the requested noise type
            FastNoiseGem::FastNoiseGradientConfig cfg;
            cfg.m_frequency = 0.01f;
            cfg.m_noiseType = noiseType;
            noiseEntity->CreateComponent<FastNoiseGem::FastNoiseGradientComponent>(cfg);

            noiseEntity->Init();
            noiseEntity->Activate();

            UnitTest::GradientSignalTestHelpers::RunGetValueOrGetValuesBenchmark(state, noiseEntity->GetId());
        }

    };

    BENCHMARK_DEFINE_F(FastNoiseGetValues, BM_FastNoiseGradient_Value)(benchmark::State& state)
    {
        RunGetValueOrGetValuesBenchmark(state, FastNoiseLite::NoiseType::NoiseType_Value);
    }

    BENCHMARK_DEFINE_F(FastNoiseGetValues, BM_FastNoiseGradient_Perlin)(benchmark::State& state)
    {
        RunGetValueOrGetValuesBenchmark(state, FastNoiseLite::NoiseType::NoiseType_Perlin);
    }

    BENCHMARK_DEFINE_F(FastNoiseGetValues, BM_FastNoiseGradient_OpenSimplex2)(benchmark::State& state)
    {
        RunGetValueOrGetValuesBenchmark(state, FastNoiseLite::NoiseType::NoiseType_OpenSimplex2);
    }

    BENCHMARK_DEFINE_F(FastNoiseGetValues, BM_FastNoiseGradient_OpenSimplex2S)(benchmark::State& state)
    {
        RunGetValueOrGetValuesBenchmark(state, FastNoiseLite::NoiseType::NoiseType_OpenSimplex2S);
    }

    BENCHMARK_DEFINE_F(FastNoiseGetValues, BM_FastNoiseGradient_Cellular)(benchmark::State& state)
    {
        RunGetValueOrGetValuesBenchmark(state, FastNoiseLite::NoiseType::NoiseType_Cellular);
    }

    BENCHMARK_DEFINE_F(FastNoiseGetValues, BM_FastNoiseGradient_ValueCubic)(benchmark::State& state)
    {
        RunGetValueOrGetValuesBenchmark(state, FastNoiseLite::NoiseType::NoiseType_ValueCubic);
    }

    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, BM_FastNoiseGradient_Value);
    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, BM_FastNoiseGradient_Perlin);
    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, BM_FastNoiseGradient_OpenSimplex2);
    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, BM_FastNoiseGradient_OpenSimplex2S);
    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, BM_FastNoiseGradient_Cellular);
    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, BM_FastNoiseGradient_ValueCubic);

#endif
}
