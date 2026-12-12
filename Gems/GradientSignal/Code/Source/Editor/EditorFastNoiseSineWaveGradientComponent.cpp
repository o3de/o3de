/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Editor/EditorFastNoiseSineWaveGradientComponent.h>

namespace GradientSignal
{
    void EditorFastNoiseSineWaveGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectFastNoiseEditorComponent<EditorFastNoiseSineWaveGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoiseSineWaveGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }
} // namespace GradientSignal
