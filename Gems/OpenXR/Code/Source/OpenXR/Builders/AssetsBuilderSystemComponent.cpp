/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AssetBuilderSDK/AssetBuilderSDK.h>
#include <AssetBuilderSDK/AssetBuilderBusses.h>

#include <OpenXR/InteractionProfilesAsset.h>
#include <OpenXR/ActionSetsAsset.h>

#include "AssetsBuilderSystemComponent.h"

namespace OpenXR::Builders
{
    void AssetsBuilderSystemComponent::Reflect(AZ::ReflectContext* context)
    {
        if (AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serialize->Class<AssetsBuilderSystemComponent, Component>()
                ->Version(1)
                ->Attribute(AZ::Edit::Attributes::SystemComponentTags, AZStd::vector<AZ::Crc32>({ AssetBuilderSDK::ComponentTags::AssetBuilder }))
                ;
        }
    }
    
    void AssetsBuilderSystemComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided)
    {
        provided.push_back(AZ_CRC("OpenXRAssetsBuilderService"));
    }
    
    void AssetsBuilderSystemComponent::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& incompatible)
    {
        incompatible.push_back(AZ_CRC("OpenXRAssetsBuilderService"));
    }
    
    void AssetsBuilderSystemComponent::GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& required)
    {
        (void)required;
    }
    
    void AssetsBuilderSystemComponent::GetDependentServices(AZ::ComponentDescriptor::DependencyArrayType& dependent)
    {
        dependent.push_back(AZ_CRC("AssetCatalogService"));
    }
    
    void AssetsBuilderSystemComponent::Init()
    {
    }
    
    void AssetsBuilderSystemComponent::Activate()
    {    
        // Register Shader Asset Builder
        AssetBuilderSDK::AssetBuilderDesc assetBuilderDescriptor;
        assetBuilderDescriptor.m_name = "OpenXR Assets Builder";
        assetBuilderDescriptor.m_version = 1; // First versuib
        assetBuilderDescriptor.m_patterns.push_back(AssetBuilderSDK::AssetBuilderPattern(AZStd::string::format("*.%s", OpenXR::InteractionProfilesAsset::s_assetExtension), AssetBuilderSDK::AssetBuilderPattern::PatternType::Wildcard));
        assetBuilderDescriptor.m_patterns.push_back(AssetBuilderSDK::AssetBuilderPattern(AZStd::string::format("*.%s", OpenXR::ActionSetsAsset::s_assetExtension), AssetBuilderSDK::AssetBuilderPattern::PatternType::Wildcard));
        assetBuilderDescriptor.m_busId = azrtti_typeid<AssetsBuilder>();
        assetBuilderDescriptor.m_createJobFunction = AZStd::bind(&AssetsBuilder::CreateJobs, &m_actionSetsAssetBuilder, AZStd::placeholders::_1, AZStd::placeholders::_2);
        assetBuilderDescriptor.m_processJobFunction = AZStd::bind(&AssetsBuilder::ProcessJob, &m_actionSetsAssetBuilder, AZStd::placeholders::_1, AZStd::placeholders::_2);
    
        m_actionSetsAssetBuilder.BusConnect(assetBuilderDescriptor.m_busId);
        AssetBuilderSDK::AssetBuilderBus::Broadcast(&AssetBuilderSDK::AssetBuilderBus::Handler::RegisterBuilderInformation, assetBuilderDescriptor);
    }
    
    void AssetsBuilderSystemComponent::Deactivate()
    {
        m_actionSetsAssetBuilder.BusDisconnect();
    }

} // namespace OpenXR::Builders
