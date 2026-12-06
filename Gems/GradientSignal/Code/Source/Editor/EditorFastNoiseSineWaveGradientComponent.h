/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Editor/EditorFastNoiseGradientComponentBase.h>
#include <Components/FastNoiseSineWaveGradientComponent.h>

namespace GradientSignal
{
    class EditorFastNoiseSineWaveGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoiseSineWaveGradientComponent, FastNoiseGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoiseSineWaveGradientComponent, FastNoiseGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoiseSineWaveGradientComponent, "{7BBC0BE2-09F9-49BA-A892-306EB72F6D15}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise Sine Wave Gradient";
        static constexpr const char* const s_componentDescription = "Generates a sine wave pattern gradient using FastNoise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };
} // namespace GradientSignal
