/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Editor/EditorFastNoiseCellularValueGradientComponent.h>

namespace GradientSignal
{
    void EditorFastNoiseCellularValueGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectFastNoiseEditorComponent<EditorFastNoiseCellularValueGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoiseCellularValueGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }
} // namespace GradientSignal
