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
#include <FastNoisePerlinGradientComponent.h>
#include <FastNoiseSimplexGradientComponent.h>
#include <FastNoiseSuperSimplexGradientComponent.h>
#include <FastNoiseValueGradientComponent.h>
#include <FastNoiseWhiteGradientComponent.h>
#include <FastNoiseCheckerboardGradientComponent.h>
#include <FastNoiseConstantGradientComponent.h>
#include <FastNoiseSineWaveGradientComponent.h>
#include <FastNoiseCellularValueGradientComponent.h>
#include <FastNoiseCellularDistanceGradientComponent.h>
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
        template<typename TComponent, typename TConfig>
        void RunGetValueOrGetValuesBenchmark(benchmark::State& state, FastNoiseGem::FastNoiseFractalType fractalType = FastNoiseGem::FastNoiseFractalType::None)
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

    using FastNoiseGem::FastNoiseFractalType;

    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Value, FastNoiseGem::FastNoiseValueGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_ValueFractal, FastNoiseGem::FastNoiseValueGradientComponent, FastNoiseGem::FastNoiseGradientConfig, FastNoiseFractalType::FBm)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Perlin, FastNoiseGem::FastNoisePerlinGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_PerlinFractal, FastNoiseGem::FastNoisePerlinGradientComponent, FastNoiseGem::FastNoiseGradientConfig, FastNoiseFractalType::FBm)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Simplex, FastNoiseGem::FastNoiseSimplexGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_SimplexFractal, FastNoiseGem::FastNoiseSimplexGradientComponent, FastNoiseGem::FastNoiseGradientConfig, FastNoiseFractalType::FBm)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_SuperSimplex, FastNoiseGem::FastNoiseSuperSimplexGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_WhiteNoise, FastNoiseGem::FastNoiseWhiteGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Checkerboard, FastNoiseGem::FastNoiseCheckerboardGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_Constant, FastNoiseGem::FastNoiseConstantGradientComponent, FastNoiseGem::FastNoiseConstantGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_SineWave, FastNoiseGem::FastNoiseSineWaveGradientComponent, FastNoiseGem::FastNoiseGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_CellularValue, FastNoiseGem::FastNoiseCellularValueGradientComponent, FastNoiseGem::FastNoiseCellularValueGradientConfig)
    FASTNOISE_BENCHMARK(BM_FastNoiseGradient_CellularDistance, FastNoiseGem::FastNoiseCellularDistanceGradientComponent, FastNoiseGem::FastNoiseCellularDistanceGradientConfig)

#undef FASTNOISE_BENCHMARK


} // namespace UnitTest

#endif
