/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <openxr/openxr.h>

#include <AzCore/Asset/AssetCommon.h>
#include <AzFramework/Asset/GenericAssetHandler.h>

namespace OpenXR
{
    //! A Component Path Descriptor identifies Inputs or Haptics
    //! available in a particular controller Like the 'X' or 'Y' Buttons
    //! or the ability to vibrate (Haptic)
    class InteractionComponentPathDescriptor final
    {
    public:
        AZ_RTTI(InteractionComponentPathDescriptor, "{E2038854-929D-484F-A34E-1C7390EE2CCB}");

        static void DeprecatedTypeNameVisitor(const AZ::DeprecatedTypeNameCallback& visitCallback)
        {
            visitCallback("OpenXRInteractionComponentPathDescriptor");
        }
        virtual ~InteractionComponentPathDescriptor() = default;

        static void Reflect(AZ::ReflectContext* reflection);

        static constexpr AZStd::string_view s_TypeBoolStr = "Boolean";
        static constexpr AZStd::string_view s_TypeFloatStr = "Float";
        static constexpr AZStd::string_view s_TypeVector2Str = "Vector2";
        static constexpr AZStd::string_view s_TypePoseStr = "Pose";
        static constexpr AZStd::string_view s_TypeVibrationStr = "Vibration";

        //! Helper method
        static XrActionType GetXrActionType(AZStd::string_view actionTypeStr);
        XrActionType GetXrActionType() const;

        //! A user friendly name.
        AZStd::string m_name;
        //! For OpenXR a Component Path string would look like:
        //! "/input/x/click", or "/input/trigger/value", etc
        AZStd::string m_path;
        //! Whether this is a boolean, float, vector2 or pose.
        //! The user will be presented with a combo box to avoid
        //! chances for error.
        AZStd::string m_actionTypeStr;

    private:
        AZStd::string GetEditorText();

    };

    //! A User Path descriptor describes the XrPath (as a string) that will be
    //! use to identify a Left or Right hand controller, or a Game pad controller. 
    class InteractionUserPathDescriptor final
    {
    public:
        AZ_RTTI(InteractionUserPathDescriptor, "{F3913A15-41FC-4EC9-A381-296C0AB6D6C6}");

        static void DeprecatedTypeNameVisitor(const AZ::DeprecatedTypeNameCallback& visitCallback)
        {
            visitCallback("OpenXRInteractionUserPathDescriptor");
        }
        virtual ~InteractionUserPathDescriptor() = default;

        static void Reflect(AZ::ReflectContext* reflection);
        const InteractionComponentPathDescriptor* GetComponentPathDescriptor(const AZStd::string& componentPathName) const;

        //! A user friendly name.
        AZStd::string m_name;
        //! For OpenXR a User Path string would look like:
        //! "/user/hand/left", or "/user/hand/right", etc
        AZStd::string m_path;
        //! Component Paths that are only supported under this User Path.
        //! This list can be empty. In case it is empty, it means that all component Paths
        //! are listed under the Interaction Profile Descriptor that owns this User Path Descriptor.
        AZStd::vector<InteractionComponentPathDescriptor> m_componentPathDescriptors;

    private:
        AZStd::string GetEditorText();

    };

    //! An Interaction Profile descriptor describes all the User Paths and Component Paths that
    //! a particular Vendor Equipment supports.  
    class InteractionProfileDescriptor final
    {
    public:
        AZ_RTTI(InteractionProfileDescriptor, "{BC73B4BC-4F15-4B1E-AEA9-B133FBB5AD16}");

        static void DeprecatedTypeNameVisitor(const AZ::DeprecatedTypeNameCallback& visitCallback)
        {
            visitCallback("OpenXRInteractionProfileDescriptor");
        }
        virtual ~InteractionProfileDescriptor() = default;

        static void Reflect(AZ::ReflectContext* reflection);

        static constexpr char LogName[] = "OpenXRInteractionProfileDescriptor";

        const InteractionUserPathDescriptor* GetUserPathDescriptor(const AZStd::string& userPathName) const;
        const InteractionComponentPathDescriptor* GetCommonComponentPathDescriptor(const AZStd::string& componentPathName) const;
        const InteractionComponentPathDescriptor* GetComponentPathDescriptor(const InteractionUserPathDescriptor& userPathDescriptor, const AZStd::string& componentPathName) const;
        AZStd::string GetComponentAbsolutePath(const InteractionUserPathDescriptor& userPathDescriptor, const AZStd::string& componentPathName) const;

        //! Unique name across all InteractionProfileDescriptor.
        //! It serves also as user friendly display name, and because
        //! it is unique it can be used in a dictionary.
        AZStd::string m_name;
        //! A string convertible to XrPath like:
        //! "/interaction_profiles/khr/simple_controller", or
        //! "/interaction_profiles/oculus/touch_controller"
        AZStd::string m_path;

        //! All the User Paths that this equipment supports.
        AZStd::vector<InteractionUserPathDescriptor> m_userPathDescriptors;

        //! Common Component Paths that are supported by all User Paths listed in @m_userPathDescriptors
        AZStd::vector<InteractionComponentPathDescriptor> m_commonComponentPathDescriptors;

    private:
        AZStd::string GetEditorText();
    };

    //! This asset defines a list of Interaction Profile Descriptors.
    //! The Engine only needs one of these assets, which is used to express
    //! all the different interaction profiles (aka XR Headset Devices) that
    //! are supported by OpenXR.
    //! Basically this asset contains data as listed here:
    //! https://registry.khronos.org/OpenXR/specs/1.0/html/xrspec.html#semantic-path-interaction-profiles
    class InteractionProfilesAsset final
        : public AZ::Data::AssetData
    {
    public:
        AZ_CLASS_ALLOCATOR(InteractionProfilesAsset, AZ::SystemAllocator);
        AZ_RTTI(InteractionProfilesAsset, "{02555DCD-E363-42FB-935C-4E67CC3A1699}", AZ::Data::AssetData);

        static void DeprecatedTypeNameVisitor(const AZ::DeprecatedTypeNameCallback& visitCallback)
        {
            visitCallback("OpenXRInteractionProfilesAsset");
        }
        static void Reflect(AZ::ReflectContext* context);

        static constexpr char s_assetTypeName[] = "OpenXR Interaction Profiles";
        static constexpr char s_assetExtension[] = "xrprofiles";

        const InteractionProfileDescriptor* GetInteractionProfileDescriptor(const AZStd::string& profileName) const;
        const AZStd::string& GetActionPathTypeStr(const AZStd::string& profileName, const AZStd::string& userPathName, const AZStd::string& componentPathName) const;

        //! The asset is just a list of Interaction Profile descriptors.
        AZStd::vector<InteractionProfileDescriptor> m_interactionProfileDescriptors;
    };

    //! Custom asset handler that helps validate the content of the asset before allowing
    //! it to be saved on disk.
    class InteractionProfilesAssetHandler final
        : public AzFramework::GenericAssetHandler<InteractionProfilesAsset>
    {
    public:
        AZ_RTTI(InteractionProfilesAssetHandler, "{1C4A27E9-6768-4C59-9582-2A01A0DEC1D0}", AzFramework::GenericAssetHandler<InteractionProfilesAsset>);
        AZ_CLASS_ALLOCATOR(InteractionProfilesAssetHandler, AZ::SystemAllocator);
    
        static constexpr char LogName[] = "OpenXRInteractionProfilesAssetHandler";
    
        InteractionProfilesAssetHandler();
    
        bool SaveAssetData(const AZ::Data::Asset<AZ::Data::AssetData>& asset, AZ::IO::GenericStream* stream) override;
    };


}// namespace OpenXR
