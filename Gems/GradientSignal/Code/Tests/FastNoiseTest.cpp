/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>

#include <AzCore/Component/Entity.h>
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
#include <LmbrCentral/Shape/BoxShapeComponentBus.h>

namespace UnitTest
{
    template<typename TComponent, typename TConfig>
    struct FastNoiseComponentTypes
    {
        using Component = TComponent;
        using Config = TConfig;
    };

    using FastNoiseComponentTypeList = ::testing::Types<
        FastNoiseComponentTypes<GradientSignal::FastNoisePerlinGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseSimplexGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseSuperSimplexGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseValueGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseWhiteGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseCheckerboardGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseConstantGradientComponent, GradientSignal::FastNoiseConstantGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseSineWaveGradientComponent, GradientSignal::FastNoiseGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseCellularValueGradientComponent, GradientSignal::FastNoiseCellularValueGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseCellularDistanceGradientComponent, GradientSignal::FastNoiseCellularDistanceGradientConfig>>;

    template<typename T>
    class FastNoiseTest : public ::testing::Test
    {
    protected:
        using Component = typename T::Component;
        using Config = typename T::Config;

        static constexpr float ShapeHalfBounds = 128.0f;

        AZStd::unique_ptr<AZ::Entity> CreateNoiseEntity(const Config& config)
        {
            auto entity = AZStd::make_unique<AZ::Entity>("noise_entity");
            entity->CreateComponent<AzFramework::TransformComponent>();
            entity->CreateComponent<GradientSignal::GradientTransformComponent>();

            LmbrCentral::BoxShapeConfig boxConfig(AZ::Vector3(ShapeHalfBounds * 2.0f));
            AZ::Component* boxComponent = entity->CreateComponent(LmbrCentral::BoxShapeComponentTypeId);
            boxComponent->SetConfiguration(boxConfig);

            entity->CreateComponent<Component>(config);
            entity->Init();
            entity->Activate();
            return entity;
        }

        static Config CreateTestConfig()
        {
            Config config;
            config.m_frequency = 0.05f;
            return config;
        }
    };

    TYPED_TEST_SUITE(FastNoiseTest, FastNoiseComponentTypeList);

    TYPED_TEST(FastNoiseTest, ComponentCreatesSuccessfully)
    {
        using Component = typename TestFixture::Component;

        AZ::Entity entity("noise_entity");
        Component* createdComponent = entity.CreateComponent<Component>();
        EXPECT_NE(createdComponent, nullptr);
        EXPECT_EQ(entity.FindComponent<Component>(), createdComponent);
    }

    TYPED_TEST(FastNoiseTest, ComponentMatchesConfiguration)
    {
        using Component = typename TestFixture::Component;
        using Config = typename TestFixture::Config;

        Config config;
        config.m_seed = 1234;
        config.m_frequency = 0.25f;
        config.m_fractalType = GradientSignal::FastNoiseFractalType::Ridged;
        config.m_octaves = 5;

        Component component(config);
        Config componentConfig;
        EXPECT_TRUE(component.WriteOutConfig(&componentConfig));
        EXPECT_EQ(config, componentConfig);

        Config readConfig;
        readConfig.m_seed = 42;
        Component readComponent;
        EXPECT_TRUE(readComponent.ReadInConfig(&readConfig));
        EXPECT_TRUE(readComponent.WriteOutConfig(&componentConfig));
        EXPECT_EQ(readConfig, componentConfig);
    }

    TYPED_TEST(FastNoiseTest, ValuesAreInRangeAndVary)
    {
        constexpr bool isConstant = AZStd::is_same_v<typename TestFixture::Component, GradientSignal::FastNoiseConstantGradientComponent>;

        for (auto fractalType : { GradientSignal::FastNoiseFractalType::None, GradientSignal::FastNoiseFractalType::FBm,
                                  GradientSignal::FastNoiseFractalType::Ridged })
        {
            auto config = TestFixture::CreateTestConfig();
            config.m_fractalType = fractalType;
            auto entity = this->CreateNoiseEntity(config);

            // The z coordinate is non-zero because SineWave multiplies the sine of every dimension, so it is
            // zero everywhere on the z=0 plane.
            constexpr float SampleZ = 3.7f;

            float minValue = 1.0f;
            float maxValue = 0.0f;
            GradientSignal::GradientSampleParams params;
            for (float y = -TestFixture::ShapeHalfBounds; y < TestFixture::ShapeHalfBounds; y += 7.0f)
            {
                for (float x = -TestFixture::ShapeHalfBounds; x < TestFixture::ShapeHalfBounds; x += 7.0f)
                {
                    params.m_position = AZ::Vector3(x, y, SampleZ);
                    float value = -1.0f;
                    GradientSignal::GradientRequestBus::EventResult(value, entity->GetId(), &GradientSignal::GradientRequestBus::Events::GetValue, params);
                    EXPECT_GE(value, 0.0f);
                    EXPECT_LE(value, 1.0f);
                    minValue = AZStd::min(minValue, value);
                    maxValue = AZStd::max(maxValue, value);
                }
            }

            if constexpr (isConstant)
            {
                // The constant noise output is spatially constant in every fractal mode; without a fractal it is
                // the configured value remapped from [-1, 1] to [0, 1].
                EXPECT_EQ(minValue, maxValue);
                if (fractalType == GradientSignal::FastNoiseFractalType::None)
                {
                    EXPECT_NEAR((config.m_value + 1.0f) * 0.5f, minValue, 0.0001f);
                }
            }
            else
            {
                EXPECT_LT(minValue, maxValue);
            }

            entity->Deactivate();
        }
    }

    TYPED_TEST(FastNoiseTest, VerifyGetValueAndGetValuesMatch)
    {
        auto config = TestFixture::CreateTestConfig();
        config.m_fractalType = GradientSignal::FastNoiseFractalType::FBm;
        auto entity = this->CreateNoiseEntity(config);

        UnitTest::GradientSignalTestHelpers::CompareGetValueAndGetValues(entity->GetId(), -TestFixture::ShapeHalfBounds, TestFixture::ShapeHalfBounds);

        entity->Deactivate();
    }

    TYPED_TEST(FastNoiseTest, RequestBusChangesOutput)
    {
        auto entity = this->CreateNoiseEntity(TestFixture::CreateTestConfig());
        const AZ::EntityId entityId = entity->GetId();

        const AZStd::vector<AZ::Vector3> positions = { AZ::Vector3(1.5f, 2.5f, 0.0f), AZ::Vector3(13.0f, -7.0f, 0.0f),
                                                       AZ::Vector3(-40.0f, 21.0f, 0.0f), AZ::Vector3(77.0f, 64.0f, 0.0f) };
        auto sample = [&]()
        {
            AZStd::vector<float> values(positions.size(), -1.0f);
            GradientSignal::GradientRequestBus::Event(entityId, &GradientSignal::GradientRequestBus::Events::GetValues, positions, values);
            return values;
        };

        const auto originalValues = sample();

        GradientSignal::FastNoiseGradientRequestBus::Event(entityId, &GradientSignal::FastNoiseGradientRequestBus::Events::SetRandomSeed, 9876);
        int seed = 0;
        GradientSignal::FastNoiseGradientRequestBus::EventResult(seed, entityId, &GradientSignal::FastNoiseGradientRequestBus::Events::GetRandomSeed);
        EXPECT_EQ(seed, 9876);

        // Constant, Checkerboard and SineWave are not seeded, so their output does not change with the seed.
        constexpr bool isSeedDependent =
            !AZStd::is_same_v<typename TestFixture::Component, GradientSignal::FastNoiseConstantGradientComponent> &&
            !AZStd::is_same_v<typename TestFixture::Component, GradientSignal::FastNoiseCheckerboardGradientComponent> &&
            !AZStd::is_same_v<typename TestFixture::Component, GradientSignal::FastNoiseSineWaveGradientComponent>;
        if constexpr (isSeedDependent)
        {
            EXPECT_NE(originalValues, sample());
        }

        GradientSignal::FastNoiseGradientRequestBus::Event(entityId, &GradientSignal::FastNoiseGradientRequestBus::Events::SetOctaves, 0);
        int octaves = 0;
        GradientSignal::FastNoiseGradientRequestBus::EventResult(octaves, entityId, &GradientSignal::FastNoiseGradientRequestBus::Events::GetOctaves);
        EXPECT_EQ(octaves, 1);

        entity->Deactivate();
    }

    template<typename T>
    class FastNoiseCellularTest : public FastNoiseTest<T>
    {
    };

    using FastNoiseCellularComponentTypeList = ::testing::Types<
        FastNoiseComponentTypes<GradientSignal::FastNoiseCellularValueGradientComponent, GradientSignal::FastNoiseCellularValueGradientConfig>,
        FastNoiseComponentTypes<GradientSignal::FastNoiseCellularDistanceGradientComponent, GradientSignal::FastNoiseCellularDistanceGradientConfig>>;

    TYPED_TEST_SUITE(FastNoiseCellularTest, FastNoiseCellularComponentTypeList);

    TYPED_TEST(FastNoiseCellularTest, CellularRequestBusWorks)
    {
        auto entity = this->CreateNoiseEntity(TestFixture::CreateTestConfig());
        const AZ::EntityId entityId = entity->GetId();

        using Bus = GradientSignal::FastNoiseCellularGradientRequestBus;
        Bus::Event(entityId, &Bus::Events::SetDistanceFunction, GradientSignal::FastNoiseDistanceFunction::Manhattan);
        Bus::Event(entityId, &Bus::Events::SetGridJitter, 0.5f);

        auto distanceFunction = GradientSignal::FastNoiseDistanceFunction::Euclidean;
        float gridJitter = 0.0f;
        Bus::EventResult(distanceFunction, entityId, &Bus::Events::GetDistanceFunction);
        Bus::EventResult(gridJitter, entityId, &Bus::Events::GetGridJitter);
        EXPECT_EQ(distanceFunction, GradientSignal::FastNoiseDistanceFunction::Manhattan);
        EXPECT_FLOAT_EQ(gridJitter, 0.5f);

        UnitTest::GradientSignalTestHelpers::CompareGetValueAndGetValues(entityId, -TestFixture::ShapeHalfBounds, TestFixture::ShapeHalfBounds);

        entity->Deactivate();
    }

    TYPED_TEST(FastNoiseTest, TilingRepeatsAtTileBorders)
    {
        constexpr float TileSize = 64.0f;

        for (auto tilingType : { GradientSignal::FastNoiseTilingType::Mirrored, GradientSignal::FastNoiseTilingType::Seamless })
        {
            auto config = TestFixture::CreateTestConfig();
            config.m_tilingType = tilingType;
            config.m_tileSize = TileSize;
            auto entity = this->CreateNoiseEntity(config);

            auto sampleAt = [&](const AZ::Vector3& position)
            {
                GradientSignal::GradientSampleParams params;
                params.m_position = position;
                float value = -1.0f;
                GradientSignal::GradientRequestBus::EventResult(
                    value, entity->GetId(), &GradientSignal::GradientRequestBus::Events::GetValue, params);
                return value;
            };

            // Mirrored folding has period 2 * TileSize (every second tile is a mirror image), while the Seamless
            // torus repeats every TileSize. Both match within the float precision of the coordinate transforms.
            constexpr float tolerance = 0.0001f;
            const float xPeriod = tilingType == GradientSignal::FastNoiseTilingType::Mirrored ? TileSize * 2.0f : TileSize;
            for (float x = -100.0f; x < 100.0f; x += 23.0f)
            {
                for (float y = -100.0f; y < 100.0f; y += 31.0f)
                {
                    const float value = sampleAt(AZ::Vector3(x, y, 0.0f));
                    EXPECT_NEAR(value, sampleAt(AZ::Vector3(x + xPeriod, y, 0.0f)), tolerance);
                    EXPECT_NEAR(value, sampleAt(AZ::Vector3(x, y + xPeriod, 0.0f)), tolerance);
                }
            }

            entity->Deactivate();
        }
    }

} // namespace UnitTest
