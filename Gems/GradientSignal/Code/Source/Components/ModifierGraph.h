/*
 * Copyright (c) Contributors to the Open 3D Engine Project. For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <cstddef>
#include <memory>

namespace GradientSignal
{
    struct FastNoiseModifierGraphNodes;

    //! A FastNoise2 node graph that implements the math of a gradient modifier.
    //! The input gradient values are fed into the graph as positions, so this class keeps the FastNoise2 types out of
    //! the modifier component headers and only depends on the FastNoise2 library.
    class FastNoiseModifierGraph
    {
    public:
        enum class PosterizeMode
        {
            Floor,
            Round,
            Ceiling,
            Ps
        };

        //! Output = 1 - clamp(input, 0, 1)
        static std::unique_ptr<FastNoiseModifierGraph> CreateInvert();
        //! Output = (input <= threshold) ? 0 : 1
        static std::unique_ptr<FastNoiseModifierGraph> CreateThreshold(float threshold);
        //! Output = lerp(outputMin, outputMax, pow(remap(clamp(input, 0, 1), inputMin, inputMax), 1 / inputMid))
        static std::unique_ptr<FastNoiseModifierGraph> CreateLevels(
            float inputMid, float inputMin, float inputMax, float outputMin, float outputMax);
        //! Quantizes clamp(input, 0, 1) into max(bands, 2) bands.
        static std::unique_ptr<FastNoiseModifierGraph> CreatePosterize(int bands, PosterizeMode mode);
        //! Applies a smooth-step falloff on both sides of the [midpoint - range / 2, midpoint + range / 2] range.
        static std::unique_ptr<FastNoiseModifierGraph> CreateSmoothStep(float falloffMidpoint, float falloffRange, float falloffStrength);
        //! Output = (input > bayer(floor(x), floor(y))) ? 1 : 0, using a 4x4 or 8x8 Bayer matrix.
        static std::unique_ptr<FastNoiseModifierGraph> CreateDither(int patternSize);

        ~FastNoiseModifierGraph();

        //! Applies the graph to a single input value.
        float GetValue(float input) const;
        //! Applies the graph to each value in place.
        void GetValues(float* inOutValues, size_t count) const;

        //! Dither graphs only: applies the graph to an input value at a scaled pattern position.
        float GetDitherValue(float x, float y, float input) const;
        //! Dither graphs only: applies the graph to each value in place, using the matching scaled pattern positions.
        void GetDitherValues(const float* xPositions, const float* yPositions, float* inOutValues, size_t count) const;

    private:
        explicit FastNoiseModifierGraph(std::unique_ptr<FastNoiseModifierGraphNodes> nodes);

        std::unique_ptr<FastNoiseModifierGraphNodes> m_nodes;
    };
} // namespace GradientSignal
