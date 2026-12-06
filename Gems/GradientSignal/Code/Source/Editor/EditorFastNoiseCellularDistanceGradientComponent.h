/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <Editor/EditorFastNoiseGradientComponentBase.h>
#include <GradientSignal/Components/FastNoiseCellularDistanceGradientComponent.h>

namespace GradientSignal
{
    class EditorFastNoiseCellularDistanceGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoiseCellularDistanceGradientComponent, FastNoiseCellularDistanceGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoiseCellularDistanceGradientComponent, FastNoiseCellularDistanceGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoiseCellularDistanceGradientComponent, EditorFastNoiseCellularDistanceGradientComponentTypeId, BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise Cellular Distance Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient from the distance to the closest cells using FastNoise Cellular noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };
} // namespace GradientSignal
