/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */


#include <GradientSignalModule.h>
#include <GradientSignalSystemComponent.h>
#include <GradientSignal/Components/SmoothStepGradientComponent.h>
#include <GradientSignal/Components/SurfaceAltitudeGradientComponent.h>
#include <GradientSignal/Components/SurfaceSlopeGradientComponent.h>
#include <GradientSignal/Components/MixedGradientComponent.h>
#include <GradientSignal/Components/ImageGradientComponent.h>
#include <GradientSignal/Components/ConstantGradientComponent.h>
#include <GradientSignal/Components/ThresholdGradientComponent.h>
#include <GradientSignal/Components/LevelsGradientComponent.h>
#include <GradientSignal/Components/ReferenceGradientComponent.h>
#include <GradientSignal/Components/InvertGradientComponent.h>
#include <GradientSignal/Components/DitherGradientComponent.h>
#include <GradientSignal/Components/PosterizeGradientComponent.h>
#include <GradientSignal/Components/ShapeAreaFalloffGradientComponent.h>
#include <GradientSignal/Components/PerlinGradientComponent.h>
#include <GradientSignal/Components/RandomGradientComponent.h>
#include <GradientSignal/Components/GradientTransformComponent.h>
#include <GradientSignal/Components/SurfaceMaskGradientComponent.h>
#include <GradientSignal/Components/GradientSurfaceDataComponent.h>
#include <GradientSignal/Components/FastNoiseCellularDistanceGradientComponent.h>
#include <GradientSignal/Components/FastNoiseCellularValueGradientComponent.h>
#include <GradientSignal/Components/FastNoiseCheckerboardGradientComponent.h>
#include <GradientSignal/Components/FastNoiseConstantGradientComponent.h>
#include <GradientSignal/Components/FastNoisePerlinGradientComponent.h>
#include <GradientSignal/Components/FastNoiseSimplexGradientComponent.h>
#include <GradientSignal/Components/FastNoiseSineWaveGradientComponent.h>
#include <GradientSignal/Components/FastNoiseSuperSimplexGradientComponent.h>
#include <GradientSignal/Components/FastNoiseValueGradientComponent.h>
#include <GradientSignal/Components/FastNoiseWhiteGradientComponent.h>

namespace GradientSignal
{
    GradientSignalModule::GradientSignalModule()
    {
        m_descriptors.insert(m_descriptors.end(), {
            GradientSignalSystemComponent::CreateDescriptor(),

            SmoothStepGradientComponent::CreateDescriptor(),
            SurfaceAltitudeGradientComponent::CreateDescriptor(),
            SurfaceSlopeGradientComponent::CreateDescriptor(),
            MixedGradientComponent::CreateDescriptor(),
            ImageGradientComponent::CreateDescriptor(),
            ConstantGradientComponent::CreateDescriptor(),
            ThresholdGradientComponent::CreateDescriptor(),
            LevelsGradientComponent::CreateDescriptor(),
            ReferenceGradientComponent::CreateDescriptor(),
            InvertGradientComponent::CreateDescriptor(),
            DitherGradientComponent::CreateDescriptor(),
            PosterizeGradientComponent::CreateDescriptor(),
            ShapeAreaFalloffGradientComponent::CreateDescriptor(),
            PerlinGradientComponent::CreateDescriptor(),
            RandomGradientComponent::CreateDescriptor(),
            GradientTransformComponent::CreateDescriptor(),
            SurfaceMaskGradientComponent::CreateDescriptor(),
            GradientSurfaceDataComponent::CreateDescriptor(),
            FastNoiseCellularDistanceGradientComponent::CreateDescriptor(),
            FastNoiseCellularValueGradientComponent::CreateDescriptor(),
            FastNoiseCheckerboardGradientComponent::CreateDescriptor(),
            FastNoiseConstantGradientComponent::CreateDescriptor(),
            FastNoisePerlinGradientComponent::CreateDescriptor(),
            FastNoiseSimplexGradientComponent::CreateDescriptor(),
            FastNoiseSineWaveGradientComponent::CreateDescriptor(),
            FastNoiseSuperSimplexGradientComponent::CreateDescriptor(),
            FastNoiseValueGradientComponent::CreateDescriptor(),
            FastNoiseWhiteGradientComponent::CreateDescriptor(),
        });
    }

    AZ::ComponentTypeList GradientSignalModule::GetRequiredSystemComponents() const
    {
        return AZ::ComponentTypeList{
                azrtti_typeid<GradientSignalSystemComponent>(),
        };
    }
}

#if !defined(GRADIENTSIGNAL_EDITOR)
#if defined(O3DE_GEM_NAME)
AZ_DECLARE_MODULE_CLASS(AZ_JOIN(Gem_, O3DE_GEM_NAME), GradientSignal::GradientSignalModule)
#else
AZ_DECLARE_MODULE_CLASS(Gem_GradientSignal, GradientSignal::GradientSignalModule)
#endif
#endif
