/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Editor/EditorFastNoiseGradientComponentBase.h>
#include <GradientSignal/Components/FastNoiseSimplexGradientComponent.h>

namespace GradientSignal
{
    class EditorFastNoiseSimplexGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoiseSimplexGradientComponent, FastNoiseGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoiseSimplexGradientComponent, FastNoiseGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoiseSimplexGradientComponent, EditorFastNoiseSimplexGradientComponentTypeId, BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise Simplex Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient by sampling FastNoise Simplex noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };
} // namespace GradientSignal
