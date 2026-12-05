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
#include <EditorFastNoisePerlinGradientComponent.h>
#include <EditorFastNoiseSimplexGradientComponent.h>
#include <EditorFastNoiseSuperSimplexGradientComponent.h>
#include <EditorFastNoiseValueGradientComponent.h>
#include <EditorFastNoiseWhiteGradientComponent.h>
#include <EditorFastNoiseCheckerboardGradientComponent.h>
#include <EditorFastNoiseConstantGradientComponent.h>
#include <EditorFastNoiseSineWaveGradientComponent.h>
#include <EditorFastNoiseCellularValueGradientComponent.h>
#include <EditorFastNoiseCellularDistanceGradientComponent.h>
#include <FastNoiseTest.h>


template<typename T>
class FastNoiseEditorTestApp : public ::testing::Test
{
};

using FastNoiseEditorComponentTypes = ::testing::Types<
    FastNoiseGem::EditorFastNoisePerlinGradientComponent,
    FastNoiseGem::EditorFastNoiseSimplexGradientComponent,
    FastNoiseGem::EditorFastNoiseSuperSimplexGradientComponent,
    FastNoiseGem::EditorFastNoiseValueGradientComponent,
    FastNoiseGem::EditorFastNoiseWhiteGradientComponent,
    FastNoiseGem::EditorFastNoiseCheckerboardGradientComponent,
    FastNoiseGem::EditorFastNoiseConstantGradientComponent,
    FastNoiseGem::EditorFastNoiseSineWaveGradientComponent,
    FastNoiseGem::EditorFastNoiseCellularValueGradientComponent,
    FastNoiseGem::EditorFastNoiseCellularDistanceGradientComponent>;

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

// This uses custom test / benchmark hooks so that we can load LmbrCentral and GradientSignal Gems.
AZ_UNIT_TEST_HOOK(new UnitTest::FastNoiseTestEnvironment, UnitTest::FastNoiseBenchmarkEnvironment);
