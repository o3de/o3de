/*
 * Copyright (c) Contributors to the Open 3D Engine Project. For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "FastNoiseModifierGraph.h"

#include <FastNoise/FastNoise.h>

#include <algorithm>
#include <cmath>

namespace GradientSignal
{
    struct FastNoiseModifierGraphNodes
    {
        FastNoise::SmartNode<> m_root;
    };

    namespace
    {
        using Node = FastNoise::SmartNode<>;

        // The graphs read their input values from the generated positions, so evaluate them with a fixed seed.
        constexpr int GraphSeed = 0;
        constexpr size_t BatchSize = 256;

        //! A node that outputs one coordinate of the position it's evaluated at.
        template<FastNoise::Dim D>
        Node Axis()
        {
            auto node = FastNoise::New<FastNoise::Gradient>();
            node->SetMultiplier<D>(1.0f);
            return node;
        }

        template<typename TOperator, typename TLhs, typename TRhs>
        Node Op(const TLhs& lhs, const TRhs& rhs)
        {
            auto node = FastNoise::New<TOperator>();
            node->SetLHS(lhs);
            node->SetRHS(rhs);
            return node;
        }

        Node Clamp01(const Node& value)
        {
            return Op<FastNoise::Min>(Op<FastNoise::Max>(value, 0.0f), 1.0f);
        }

        // FastNoise2 is built with fast math, so Divide and Modulus aren't exact. The helpers below that need exact results
        // only use Min, Max, Add, Subtract, power-of-two Multiply and rounding.

        //! 1 when value > 0, otherwise 0. Two clamped scales by 2^100 take any positive float, including denormals, to 1
        //! without overflowing.
        Node Step(const Node& value)
        {
            constexpr float Scale = 1267650600228229401496703205376.0f; // 2^100
            const Node scaledOnce = Op<FastNoise::Min>(Op<FastNoise::Multiply>(Op<FastNoise::Max>(value, 0.0f), Scale), 1.0f);
            return Op<FastNoise::Min>(Op<FastNoise::Multiply>(scaledOnce, Scale), 1.0f);
        }

        //! floor(): round to the nearest integer, then step down by one if that rounded up.
        Node Floor(const Node& value)
        {
            auto rounded = FastNoise::New<FastNoise::Terrace>();
            rounded->SetSource(value);
            rounded->SetStepCount(1.0f);
            return Op<FastNoise::Subtract>(Node(rounded), Step(Op<FastNoise::Subtract>(Node(rounded), value)));
        }

        //! Bit 'bit' of floor(value), as 0 or 1: floor(value / 2^bit) - 2 * floor(value / 2^(bit + 1)).
        //! FastNoise2 re-evaluates a node for every reference to it, so this reads the position directly instead of reusing
        //! a floored node.
        Node Bit(const Node& value, int bit)
        {
            const Node scaled = (bit == 0) ? value : Op<FastNoise::Multiply>(value, 1.0f / static_cast<float>(1 << bit));
            const Node halfScaled = Op<FastNoise::Multiply>(value, 1.0f / static_cast<float>(2 << bit));
            return Op<FastNoise::Subtract>(Floor(scaled), Op<FastNoise::Multiply>(Floor(halfScaled), 2.0f));
        }

        //! The 2x2 Bayer matrix { 0, 2, 3, 1 } indexed by bits: 2x + 3y - 4xy.
        Node Bayer2x2(const Node& xBit, const Node& yBit)
        {
            const Node linear = Op<FastNoise::Add>(Op<FastNoise::Multiply>(xBit, 2.0f), Op<FastNoise::Multiply>(yBit, 3.0f));
            return Op<FastNoise::Subtract>(linear, Op<FastNoise::Multiply>(Op<FastNoise::Multiply>(xBit, yBit), 4.0f));
        }

        //! pow() for non-negative values. Whole-number powers use repeated multiplication. Other powers use PowFloat, whose
        //! Exp/Log approximations differ from powf() by up to about 1%. PowFloat raises FLT_MIN instead of 0, so zero is
        //! masked back to 0.
        Node Power(const Node& value, float power)
        {
            if (power == 1.0f)
            {
                return value;
            }
            if (power == std::floor(power) && power >= 2.0f)
            {
                auto integerPower = FastNoise::New<FastNoise::PowInt>();
                integerPower->SetValue(value);
                integerPower->SetPow(static_cast<int>(power));
                return integerPower;
            }
            auto floatPower = FastNoise::New<FastNoise::PowFloat>();
            floatPower->SetValue(value);
            floatPower->SetPow(power);
            return Op<FastNoise::Multiply>(Node(floatPower), Step(value));
        }

        //! GetRatio() from GradientSignal/Util.h: clamp((t - a) / (b - a), 0, 1), or a step at 'a' when a == b.
        Node Ratio(float a, float b, const Node& t)
        {
            if (a == b)
            {
                return Step(Op<FastNoise::Subtract>(t, a));
            }
            return Clamp01(Op<FastNoise::Divide>(Op<FastNoise::Subtract>(t, a), b - a));
        }

        //! GetSmoothStep() from GradientSignal/Util.h: t * t * (3 - 2t)
        Node SmoothStepCurve(const Node& t)
        {
            return Op<FastNoise::Multiply>(Op<FastNoise::Multiply>(t, t), Op<FastNoise::Subtract>(3.0f, Op<FastNoise::Multiply>(t, 2.0f)));
        }

        //! Lerp(a, b, t) as a + (b - a) * t, matching AZ::Lerp.
        Node Lerp(float a, float b, const Node& t)
        {
            return Op<FastNoise::Add>(Op<FastNoise::Multiply>(t, b - a), a);
        }
    } // namespace

    FastNoiseModifierGraph::FastNoiseModifierGraph(std::unique_ptr<FastNoiseModifierGraphNodes> nodes)
        : m_nodes(std::move(nodes))
    {
    }

    FastNoiseModifierGraph::~FastNoiseModifierGraph() = default;

    namespace
    {
        std::unique_ptr<FastNoiseModifierGraphNodes> MakeNodes(const Node& root)
        {
            auto nodes = std::make_unique<FastNoiseModifierGraphNodes>();
            nodes->m_root = root;
            return nodes;
        }
    } // namespace

    std::unique_ptr<FastNoiseModifierGraph> FastNoiseModifierGraph::CreateInvert()
    {
        const Node input = Axis<FastNoise::Dim::X>();
        return std::unique_ptr<FastNoiseModifierGraph>(
            new FastNoiseModifierGraph(MakeNodes(Op<FastNoise::Subtract>(1.0f, Clamp01(input)))));
    }

    std::unique_ptr<FastNoiseModifierGraph> FastNoiseModifierGraph::CreateThreshold(float threshold)
    {
        const Node input = Axis<FastNoise::Dim::X>();
        return std::unique_ptr<FastNoiseModifierGraph>(
            new FastNoiseModifierGraph(MakeNodes(Step(Op<FastNoise::Subtract>(input, threshold)))));
    }

    std::unique_ptr<FastNoiseModifierGraph> FastNoiseModifierGraph::CreateLevels(
        float inputMid, float inputMin, float inputMax, float outputMin, float outputMax)
    {
        // Clamp the midpoint to a non-zero value so that it's always safe to divide by it.
        inputMid = std::clamp(inputMid, 0.01f, 10.0f);
        inputMin = std::clamp(inputMin, 0.0f, 1.0f);
        inputMax = std::clamp(inputMax, 0.0f, 1.0f);
        outputMin = std::clamp(outputMin, 0.0f, 1.0f);
        outputMax = std::clamp(outputMax, 0.0f, 1.0f);

        const Node input = Clamp01(Axis<FastNoise::Dim::X>());
        Node root;
        if (inputMin == inputMax)
        {
            // Everything at or below the input range is outputMin, everything above it is outputMax.
            const Node above = Step(Op<FastNoise::Subtract>(input, inputMin));
            root = Op<FastNoise::Add>(
                Op<FastNoise::Multiply>(above, outputMax), Op<FastNoise::Multiply>(Op<FastNoise::Subtract>(1.0f, above), outputMin));
        }
        else
        {
            const float inputMidReciprocal = 1.0f / inputMid;
            const float inputExtentsReciprocal = 1.0f / (inputMax - inputMin);

            const Node remapped = Op<FastNoise::Min>(
                Op<FastNoise::Multiply>(Op<FastNoise::Max>(Op<FastNoise::Subtract>(input, inputMin), 0.0f), inputExtentsReciprocal), 1.0f);

            // Map the midpoint using 1/mid, so low values are dark and high values are light.
            const Node corrected = Power(remapped, inputMidReciprocal);
            root = Lerp(outputMin, outputMax, corrected);
        }

        return std::unique_ptr<FastNoiseModifierGraph>(new FastNoiseModifierGraph(MakeNodes(root)));
    }

    std::unique_ptr<FastNoiseModifierGraph> FastNoiseModifierGraph::CreatePosterize(int bands, PosterizeMode mode)
    {
        const float bandCount = std::max(static_cast<float>(bands), 2.0f);

        // "Quantize" the input down to a number that goes from 0 to (bands - 1).
        const Node input = Clamp01(Axis<FastNoise::Dim::X>());
        const Node band = Op<FastNoise::Min>(Floor(Op<FastNoise::Multiply>(input, bandCount)), bandCount - 1.0f);

        Node output;
        switch (mode)
        {
        default:
        case PosterizeMode::Floor:
            // The lowest value of each band: (0 to bands - 1) / bands
            output = Op<FastNoise::Divide>(band, bandCount);
            break;
        case PosterizeMode::Round:
            // The midpoint of each band: (0.5 to bands - 0.5) / bands
            output = Op<FastNoise::Divide>(Op<FastNoise::Add>(band, 0.5f), bandCount);
            break;
        case PosterizeMode::Ceiling:
            // The highest value of each band: (1 to bands) / bands
            output = Op<FastNoise::Divide>(Op<FastNoise::Add>(band, 1.0f), bandCount);
            break;
        case PosterizeMode::Ps:
            // Equally distributed from 0 to 1: (0 to bands - 1) / (bands - 1)
            output = Op<FastNoise::Divide>(band, bandCount - 1.0f);
            break;
        }

        return std::unique_ptr<FastNoiseModifierGraph>(new FastNoiseModifierGraph(MakeNodes(Op<FastNoise::Min>(output, 1.0f))));
    }

    std::unique_ptr<FastNoiseModifierGraph> FastNoiseModifierGraph::CreateSmoothStep(
        float falloffMidpoint, float falloffRange, float falloffStrength)
    {
        const float min = falloffMidpoint - falloffRange / 2.0f;
        const float max = falloffMidpoint + falloffRange / 2.0f;
        const float strength = std::clamp(falloffStrength, 0.0f, 1.0f);

        const Node input = Clamp01(Axis<FastNoise::Dim::X>());
        const Node rampUp = SmoothStepCurve(Ratio(min, min + strength, input));
        const Node rampDown = SmoothStepCurve(Ratio(max - strength, max, input));

        return std::unique_ptr<FastNoiseModifierGraph>(
            new FastNoiseModifierGraph(MakeNodes(Op<FastNoise::Multiply>(rampUp, Op<FastNoise::Subtract>(1.0f, rampDown)))));
    }

    std::unique_ptr<FastNoiseModifierGraph> FastNoiseModifierGraph::CreateDither(int patternSize)
    {
        // A 2^n x 2^n Bayer matrix is the sum of 2x2 Bayer matrices over the bits of the pattern index, with the lowest
        // bit weighted the most: M(x, y) = sum(4^(n - 1 - bit) * M2(xBit, yBit)).
        const int bitCount = (patternSize >= 8) ? 3 : 2;
        const float cellCount = static_cast<float>(1 << (2 * bitCount));

        const Node x = Axis<FastNoise::Dim::X>();
        const Node y = Axis<FastNoise::Dim::Y>();

        Node bayer;
        for (int bit = 0; bit < bitCount; ++bit)
        {
            const float weight = static_cast<float>(1 << (2 * (bitCount - 1 - bit)));
            const Node term = Op<FastNoise::Multiply>(Bayer2x2(Bit(x, bit), Bit(y, bit)), weight);
            bayer = bayer ? Op<FastNoise::Add>(bayer, term) : term;
        }

        const Node threshold = Op<FastNoise::Multiply>(bayer, 1.0f / cellCount);
        const Node input = Axis<FastNoise::Dim::Z>();
        return std::unique_ptr<FastNoiseModifierGraph>(
            new FastNoiseModifierGraph(MakeNodes(Step(Op<FastNoise::Subtract>(input, threshold)))));
    }

    float FastNoiseModifierGraph::GetValue(float input) const
    {
        return m_nodes->m_root->GenSingle2D(input, 0.0f, GraphSeed);
    }

    void FastNoiseModifierGraph::GetValues(float* inOutValues, size_t count) const
    {
        float yPositions[BatchSize] = {};
        float outValues[BatchSize];

        for (size_t batchStart = 0; batchStart < count; batchStart += BatchSize)
        {
            const size_t batchCount = std::min(BatchSize, count - batchStart);
            m_nodes->m_root->GenPositionArray2D(
                outValues, static_cast<int>(batchCount), inOutValues + batchStart, yPositions, 0.0f, 0.0f, GraphSeed);
            std::copy(outValues, outValues + batchCount, inOutValues + batchStart);
        }
    }

    float FastNoiseModifierGraph::GetDitherValue(float x, float y, float input) const
    {
        return m_nodes->m_root->GenSingle3D(x, y, input, GraphSeed);
    }

    void FastNoiseModifierGraph::GetDitherValues(const float* xPositions, const float* yPositions, float* inOutValues, size_t count) const
    {
        float outValues[BatchSize];

        for (size_t batchStart = 0; batchStart < count; batchStart += BatchSize)
        {
            const size_t batchCount = std::min(BatchSize, count - batchStart);
            m_nodes->m_root->GenPositionArray3D(
                outValues, static_cast<int>(batchCount), xPositions + batchStart, yPositions + batchStart, inOutValues + batchStart,
                0.0f, 0.0f, 0.0f, GraphSeed);
            std::copy(outValues, outValues + batchCount, inOutValues + batchStart);
        }
    }
} // namespace GradientSignal
