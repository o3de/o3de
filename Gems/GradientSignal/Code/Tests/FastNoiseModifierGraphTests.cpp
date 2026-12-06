/*
 * Copyright (c) Contributors to the Open 3D Engine Project. For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>

#include <AzCore/Math/MathUtils.h>
#include <AzCore/std/containers/vector.h>
#include <Components/FastNoiseModifierGraph.h>
#include <GradientSignal/SmoothStep.h>
#include <GradientSignal/Util.h>

namespace UnitTest
{
    // Compares the FastNoise2 modifier graphs against the original C++ implementations of the modifier math.
    class FastNoiseModifierGraphTest : public ::testing::Test
    {
    protected:
        static AZStd::vector<float> TestInputs()
        {
            AZStd::vector<float> inputs;
            for (int i = -500; i <= 1500; ++i)
            {
                inputs.push_back(static_cast<float>(i) / 1000.0f);
            }
            return inputs;
        }

        template<typename TReference>
        static void CompareToReference(const GradientSignal::FastNoiseModifierGraph& graph, TReference reference, float tolerance)
        {
            AZStd::vector<float> inputs = TestInputs();
            AZStd::vector<float> batchOutputs = inputs;
            graph.GetValues(batchOutputs.data(), batchOutputs.size());

            for (size_t index = 0; index < inputs.size(); ++index)
            {
                const float expected = reference(inputs[index]);
                EXPECT_NEAR(graph.GetValue(inputs[index]), expected, tolerance) << "input " << inputs[index];
                EXPECT_NEAR(batchOutputs[index], expected, tolerance) << "input " << inputs[index];
            }
        }
    };

    TEST_F(FastNoiseModifierGraphTest, Invert_MatchesReference)
    {
        auto graph = GradientSignal::FastNoiseModifierGraph::CreateInvert();
        CompareToReference(*graph, [](float input) { return 1.0f - AZ::GetClamp(input, 0.0f, 1.0f); }, 0.0f);
    }

    TEST_F(FastNoiseModifierGraphTest, Threshold_MatchesReference)
    {
        for (float threshold : { 0.0f, 0.25f, 0.333f, 0.5f, 1.0f })
        {
            auto graph = GradientSignal::FastNoiseModifierGraph::CreateThreshold(threshold);
            CompareToReference(*graph, [threshold](float input) { return (input <= threshold) ? 0.0f : 1.0f; }, 0.0f);
        }
    }

    TEST_F(FastNoiseModifierGraphTest, Levels_WholeNumberPowers_MatchReference)
    {
        struct LevelsSettings { float m_mid, m_min, m_max, m_outMin, m_outMax; };
        for (const auto& s : { LevelsSettings{ 1.0f, 0.0f, 1.0f, 0.0f, 1.0f }, LevelsSettings{ 0.5f, 0.1f, 0.9f, 0.2f, 0.8f },
                               LevelsSettings{ 0.25f, 0.0f, 0.5f, 1.0f, 0.0f }, LevelsSettings{ 1.0f, 0.4f, 0.4f, 0.1f, 0.9f },
                               LevelsSettings{ 1.0f, -1.0f, 2.0f, -1.0f, 2.0f } })
        {
            auto graph = GradientSignal::FastNoiseModifierGraph::CreateLevels(s.m_mid, s.m_min, s.m_max, s.m_outMin, s.m_outMax);
            CompareToReference(
                *graph,
                [s](float input) { return GradientSignal::GetLevels(input, s.m_mid, s.m_min, s.m_max, s.m_outMin, s.m_outMax); },
                0.00001f);
        }
    }

    TEST_F(FastNoiseModifierGraphTest, Levels_FractionalPowers_CloseToReference)
    {
        // Fractional powers use FastNoise2's PowFloat, which approximates powf() to within about 1%.
        for (float mid : { 2.0f, 10.0f, 1.5f })
        {
            auto graph = GradientSignal::FastNoiseModifierGraph::CreateLevels(mid, 0.1f, 0.9f, 0.0f, 1.0f);
            CompareToReference(
                *graph, [mid](float input) { return GradientSignal::GetLevels(input, mid, 0.1f, 0.9f, 0.0f, 1.0f); }, 0.02f);
        }
    }

    TEST_F(FastNoiseModifierGraphTest, Levels_FractionalPowers_InputsAtOrBelowMinAreOutputMin)
    {
        // PowFloat raises FLT_MIN instead of 0, which would leave a small nonzero floor without masking.
        for (float mid : { 2.0f, 10.0f, 1.5f })
        {
            auto graph = GradientSignal::FastNoiseModifierGraph::CreateLevels(mid, 0.25f, 0.75f, 0.0f, 1.0f);
            for (float input : { -1.0f, 0.0f, 0.1f, 0.25f })
            {
                EXPECT_EQ(graph->GetValue(input), 0.0f);
            }
        }
    }

    TEST_F(FastNoiseModifierGraphTest, Posterize_MatchesReference)
    {
        using Mode = GradientSignal::FastNoiseModifierGraph::PosterizeMode;
        for (int bands : { 0, 2, 3, 7, 10, 255 })
        {
            for (Mode mode : { Mode::Floor, Mode::Round, Mode::Ceiling, Mode::Ps })
            {
                auto graph = GradientSignal::FastNoiseModifierGraph::CreatePosterize(bands, mode);
                CompareToReference(
                    *graph,
                    [bands, mode](float input)
                    {
                        const float bandCount = AZ::GetMax(static_cast<float>(bands), 2.0f);
                        const float band = AZ::GetMin(floorf(AZ::GetClamp(input, 0.0f, 1.0f) * bandCount), bandCount - 1.0f);
                        float output = 0.0f;
                        switch (mode)
                        {
                        case Mode::Floor: output = band / bandCount; break;
                        case Mode::Round: output = (band + 0.5f) / bandCount; break;
                        case Mode::Ceiling: output = (band + 1.0f) / bandCount; break;
                        case Mode::Ps: output = band / (bandCount - 1.0f); break;
                        }
                        return AZ::GetMin(output, 1.0f);
                    },
                    0.000001f);
            }
        }
    }

    TEST_F(FastNoiseModifierGraphTest, SmoothStep_MatchesReference)
    {
        struct SmoothStepSettings { float m_mid, m_range, m_strength; };
        for (const auto& s : { SmoothStepSettings{ 0.5f, 0.5f, 0.25f }, SmoothStepSettings{ 0.3f, 0.2f, 0.0f },
                               SmoothStepSettings{ 0.5f, 1.0f, 1.0f }, SmoothStepSettings{ 0.7f, 0.1f, 2.0f } })
        {
            GradientSignal::SmoothStep smoothStep;
            smoothStep.m_falloffMidpoint = s.m_mid;
            smoothStep.m_falloffRange = s.m_range;
            smoothStep.m_falloffStrength = s.m_strength;

            auto graph = GradientSignal::FastNoiseModifierGraph::CreateSmoothStep(s.m_mid, s.m_range, s.m_strength);
            CompareToReference(*graph, [&smoothStep](float input) { return smoothStep.GetSmoothedValue(input); }, 0.000001f);
        }
    }

    TEST_F(FastNoiseModifierGraphTest, Dither_MatchesBayerMatrices)
    {
        constexpr float bayer4x4[] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
        constexpr float bayer8x8[] = { 0,  32, 8,  40, 2,  34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4,  36, 14, 46,
                                       6,  38, 60, 28, 52, 20, 62, 30, 54, 22, 3,  35, 11, 43, 1,  33, 9,  41, 51, 19, 59, 27,
                                       49, 17, 57, 25, 15, 47, 7,  39, 13, 45, 5,  37, 63, 31, 55, 23, 61, 29, 53, 21 };

        for (int patternSize : { 4, 8 })
        {
            auto graph = GradientSignal::FastNoiseModifierGraph::CreateDither(patternSize);
            const float* matrix = (patternSize == 4) ? bayer4x4 : bayer8x8;
            const float cellCount = static_cast<float>(patternSize * patternSize);

            AZStd::vector<float> xs, ys, values, expected;
            for (int y = -20; y < 20; ++y)
            {
                for (int x = -20; x < 20; ++x)
                {
                    for (float value : { 0.0f, 0.1f, 0.5f, 0.51f, 1.0f })
                    {
                        // Sample inside each cell, including both sides of zero.
                        const float px = static_cast<float>(x) + 0.3f;
                        const float py = static_cast<float>(y) + 0.7f;
                        const int ix = ((x % patternSize) + patternSize) % patternSize;
                        const int iy = ((y % patternSize) + patternSize) % patternSize;
                        xs.push_back(px);
                        ys.push_back(py);
                        values.push_back(value);
                        expected.push_back((value > matrix[iy * patternSize + ix] / cellCount) ? 1.0f : 0.0f);
                    }
                }
            }

            AZStd::vector<float> batchOutputs = values;
            graph->GetDitherValues(xs.data(), ys.data(), batchOutputs.data(), batchOutputs.size());
            for (size_t index = 0; index < values.size(); ++index)
            {
                EXPECT_EQ(graph->GetDitherValue(xs[index], ys[index], values[index]), expected[index]);
                EXPECT_EQ(batchOutputs[index], expected[index]);
            }
        }
    }
} // namespace UnitTest
