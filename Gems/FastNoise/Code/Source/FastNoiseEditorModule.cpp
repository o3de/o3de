/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <FastNoiseEditorModule.h>
#include <FastNoiseSystemComponent.h>
#include <EditorFastNoisePerlinGradientComponent.h>
#include <EditorFastNoiseSimplexGradientComponent.h>
#include <EditorFastNoiseSuperSimplexGradientComponent.h>
#include <EditorFastNoiseValueGradientComponent.h>
#include <EditorFastNoiseWhiteGradientComponent.h>
#include <EditorFastNoiseCheckerboardGradientComponent.h>
#include <EditorFastNoiseSineWaveGradientComponent.h>
#include <EditorFastNoiseCellularValueGradientComponent.h>
#include <EditorFastNoiseConstantGradientComponent.h>
#include <EditorFastNoiseCellularDistanceGradientComponent.h>

namespace FastNoiseGem
{
    FastNoiseEditorModule::FastNoiseEditorModule()
    {
        m_descriptors.insert(m_descriptors.end(), {
            EditorFastNoisePerlinGradientComponent::CreateDescriptor(),
            EditorFastNoiseSimplexGradientComponent::CreateDescriptor(),
            EditorFastNoiseSuperSimplexGradientComponent::CreateDescriptor(),
            EditorFastNoiseValueGradientComponent::CreateDescriptor(),
            EditorFastNoiseWhiteGradientComponent::CreateDescriptor(),
            EditorFastNoiseCheckerboardGradientComponent::CreateDescriptor(),
            EditorFastNoiseSineWaveGradientComponent::CreateDescriptor(),
            EditorFastNoiseCellularValueGradientComponent::CreateDescriptor(),
            EditorFastNoiseConstantGradientComponent::CreateDescriptor(),
            EditorFastNoiseCellularDistanceGradientComponent::CreateDescriptor(),
        });
    }

    AZ::ComponentTypeList FastNoiseEditorModule::GetRequiredSystemComponents() const
    {
        AZ::ComponentTypeList requiredComponents = FastNoiseModule::GetRequiredSystemComponents();

        return requiredComponents;
    }
}

#if defined(O3DE_GEM_NAME)
AZ_DECLARE_MODULE_CLASS(AZ_JOIN(Gem_, O3DE_GEM_NAME, _Editor), FastNoiseGem::FastNoiseEditorModule)
#else
AZ_DECLARE_MODULE_CLASS(Gem_FastNoise_Editor, FastNoiseGem::FastNoiseEditorModule)
#endif
