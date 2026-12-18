/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Editor/EditorFastNoiseCheckerboardGradientComponent.h>

namespace GradientSignal
{
    void EditorFastNoiseCheckerboardGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectFastNoiseEditorComponent<EditorFastNoiseCheckerboardGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoiseCheckerboardGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }
} // namespace GradientSignal
