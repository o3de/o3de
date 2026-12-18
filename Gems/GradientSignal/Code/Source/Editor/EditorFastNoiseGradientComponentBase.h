/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzFramework/Translation/TranslationDef.h>
#include <GradientSignal/Editor/EditorGradientComponentBase.h>


namespace GradientSignal
{
    //! Shared editor reflection for the FastNoise noise components. The editor component for a noise type only needs to
    //! derive from EditorGradientComponentBase and call ReflectFastNoiseEditorComponent<TEditorComponent>(context) from
    //! its Reflect implementation.
    template<typename TEditorComponent>
    void ReflectFastNoiseEditorComponent(AZ::ReflectContext* context)
    {
        TEditorComponent::BaseClassType::Reflect(context);

        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<TEditorComponent, typename TEditorComponent::BaseClassType>()
                ->Version(0)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<TEditorComponent>(TEditorComponent::s_componentName, TEditorComponent::s_componentDescription)
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Icon, TEditorComponent::s_icon)
                    ->Attribute(AZ::Edit::Attributes::ViewportIcon, TEditorComponent::s_viewportIcon)
                    ->Attribute(AZ::Edit::Attributes::HelpPageURL, TEditorComponent::s_helpUrl)
                    ->Attribute(AZ::Edit::Attributes::Category, TEditorComponent::s_categoryName)
                    ->Attribute(AZ::Edit::Attributes::AppearsInAddComponentMenu, AZ_CRC_CE("Game"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->UIElement(AZ::Edit::UIHandlers::Button, QT_TRANSLATE_NOOP("GradientSignal", "GenerateRandomSeed"), QT_TRANSLATE_NOOP("GradientSignal", "Generate a new random seed"))
                    ->Attribute(AZ::Edit::Attributes::NameLabelOverride, "")
                    ->Attribute(AZ::Edit::Attributes::ButtonText, QT_TRANSLATE_NOOP("GradientSignal", "Generate Random Seed"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, &TEditorComponent::OnGenerateRandomSeed)
                    ;
            }
        }
    }

} // namespace GradientSignal
