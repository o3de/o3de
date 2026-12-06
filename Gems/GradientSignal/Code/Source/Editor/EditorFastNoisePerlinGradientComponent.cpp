/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Editor/EditorFastNoisePerlinGradientComponent.h>

namespace GradientSignal
{
    void EditorFastNoisePerlinGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectFastNoiseEditorComponent<EditorFastNoisePerlinGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoisePerlinGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }
} // namespace GradientSignal
