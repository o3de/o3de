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
#include <AzFramework/Components/TransformComponent.h>
#include <GradientSignal/Components/FastNoisePerlinGradientComponent.h>
#include <GradientSignal/Components/FastNoiseSimplexGradientComponent.h>
#include <GradientSignal/Components/FastNoiseSuperSimplexGradientComponent.h>
#include <GradientSignal/Components/FastNoiseValueGradientComponent.h>
#include <GradientSignal/Components/FastNoiseWhiteGradientComponent.h>
#include <GradientSignal/Components/FastNoiseCheckerboardGradientComponent.h>
#include <GradientSignal/Components/FastNoiseConstantGradientComponent.h>
#include <GradientSignal/Components/FastNoiseSineWaveGradientComponent.h>
#include <GradientSignal/Components/FastNoiseCellularValueGradientComponent.h>
#include <GradientSignal/Components/FastNoiseCellularDistanceGradientComponent.h>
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
        template<typename TComponent, typename TConfig>
        void RunGetValueOrGetValuesBenchmark(benchmark::State& state, GradientSignal::FastNoiseFractalType fractalType = GradientSignal::FastNoiseFractalType::None)
        {
            AZ::Entity* noiseEntity = aznew AZ::Entity("noise_entity");
            ASSERT_TRUE(noiseEntity != nullptr);
            noiseEntity->CreateComponent<AzFramework::TransformComponent>();
            noiseEntity->CreateComponent(LmbrCentral::BoxShapeComponentTypeId);
            noiseEntity->CreateComponent<GradientSignal::GradientTransformComponent>();

            TConfig cfg;
            cfg.m_frequency = 0.01f;
            cfg.m_fractalType = fractalType;
            noiseEntity->CreateComponent<TComponent>(cfg);

            noiseEntity->Init();
            noiseEntity->Activate();

            UnitTest::GradientSignalTestHelpers::RunGetValueOrGetValuesBenchmark(state, noiseEntity->GetId());
        }

    };

#define FASTNOISE_BENCHMARK(SuiteName, Component, Config, ...)                                                 \
    BENCHMARK_DEFINE_F(FastNoiseGetValues, SuiteName)(benchmark::State& state)                                 \
    {                                                                                                          \
        RunGetValueOrGetValuesBenchmark<Component, Config>(state, ##__VA_ARGS__);                              \
    }                                                                                                          \
    GRADIENT_SIGNAL_GET_VALUES_BENCHMARK_REGISTER_F(FastNoiseGetValues, SuiteName);

    using GradientSignal::FastNoiseFractalType;

    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Value, GradientSignal::FastNoiseValueGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_ValueFractal, GradientSignal::FastNoiseValueGradientComponent, GradientSignal::FastNoiseGradientConfig, FastNoiseFractalType::FBm)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Perlin, GradientSignal::FastNoisePerlinGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_PerlinFractal, GradientSignal::FastNoisePerlinGradientComponent, GradientSignal::FastNoiseGradientConfig, FastNoiseFractalType::FBm)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Simplex, GradientSignal::FastNoiseSimplexGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_SimplexFractal, GradientSignal::FastNoiseSimplexGradientComponent, GradientSignal::FastNoiseGradientConfig, FastNoiseFractalType::FBm)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_SuperSimplex, GradientSignal::FastNoiseSuperSimplexGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_WhiteNoise, GradientSignal::FastNoiseWhiteGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Checkerboard, GradientSignal::FastNoiseCheckerboardGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Constant, GradientSignal::FastNoiseConstantGradientComponent, GradientSignal::FastNoiseConstantGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_SineWave, GradientSignal::FastNoiseSineWaveGradientComponent, GradientSignal::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_CellularValue, GradientSignal::FastNoiseCellularValueGradientComponent, GradientSignal::FastNoiseCellularValueGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_CellularDistance, GradientSignal::FastNoiseCellularDistanceGradientComponent, GradientSignal::FastNoiseCellularDistanceGradientConfig)

#undef FASTNOISE_BENCHMARK


} // namespace UnitTest

#endif
