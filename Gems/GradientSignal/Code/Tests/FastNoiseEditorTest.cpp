/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>

#include <AzCore/Component/Entity.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <Editor/EditorFastNoisePerlinGradientComponent.h>
#include <Editor/EditorFastNoiseSimplexGradientComponent.h>
#include <Editor/EditorFastNoiseSuperSimplexGradientComponent.h>
#include <Editor/EditorFastNoiseValueGradientComponent.h>
#include <Editor/EditorFastNoiseWhiteGradientComponent.h>
#include <Editor/EditorFastNoiseCheckerboardGradientComponent.h>
#include <Editor/EditorFastNoiseConstantGradientComponent.h>
#include <Editor/EditorFastNoiseSineWaveGradientComponent.h>
#include <Editor/EditorFastNoiseCellularValueGradientComponent.h>
#include <Editor/EditorFastNoiseCellularDistanceGradientComponent.h>


template<typename T>
class FastNoiseEditorTestApp : public ::testing::Test
{
};

using FastNoiseEditorComponentTypes = ::testing::Types<
    GradientSignal::EditorFastNoisePerlinGradientComponent,
    GradientSignal::EditorFastNoiseSimplexGradientComponent,
    GradientSignal::EditorFastNoiseSuperSimplexGradientComponent,
    GradientSignal::EditorFastNoiseValueGradientComponent,
    GradientSignal::EditorFastNoiseWhiteGradientComponent,
    GradientSignal::EditorFastNoiseCheckerboardGradientComponent,
    GradientSignal::EditorFastNoiseConstantGradientComponent,
    GradientSignal::EditorFastNoiseSineWaveGradientComponent,
    GradientSignal::EditorFastNoiseCellularValueGradientComponent,
    GradientSignal::EditorFastNoiseCellularDistanceGradientComponent>;

TYPED_TEST_SUITE(FastNoiseEditorTestApp, FastNoiseEditorComponentTypes);

template<typename TComponent, typename TConfiguration>
static void VerifyEditorCreatesDefaultGameComponent(GradientSignal::EditorGradientComponentBase<TComponent, TConfiguration>& editor)
{
    AZStd::unique_ptr<AZ::Entity> noiseEntity(aznew AZ::Entity("editor_noise_entity"));

    auto* editorBase = static_cast<AzToolsFramework::Components::EditorComponentBase*>(&editor);
    editorBase->BuildGameEntity(noiseEntity.get());

    TComponent* noiseComp = noiseEntity->FindComponent<TComponent>();
    ASSERT_TRUE(noiseComp != nullptr);

    TConfiguration defaultConfig;
    TConfiguration gameComponentConfig;
    gameComponentConfig.m_seed++;
    noiseComp->WriteOutConfig(&gameComponentConfig);
    EXPECT_EQ(defaultConfig, gameComponentConfig);
}

TYPED_TEST(FastNoiseEditorTestApp, FastNoise_EditorCreateGameEntity)
{
    TypeParam editor;
    VerifyEditorCreatesDefaultGameComponent(editor);
}
