/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Editor/EditorFastNoiseGradientComponentBase.h>
#include <GradientSignal/Components/FastNoisePerlinGradientComponent.h>

namespace GradientSignal
{
    class EditorFastNoisePerlinGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoisePerlinGradientComponent, FastNoiseGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoisePerlinGradientComponent, FastNoiseGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoisePerlinGradientComponent, EditorFastNoisePerlinGradientComponentTypeId, BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise Perlin Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient by sampling FastNoise Perlin noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };
} // namespace GradientSignal
