/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <OpenXR/InteractionProfilesAsset.h>
#include <OpenXR/AssetsValidator.h>

namespace OpenXR
{
    ///////////////////////////////////////////////////////////
    /// InteractionComponentPathDescriptor
    XrActionType InteractionComponentPathDescriptor::GetXrActionType(AZStd::string_view actionTypeStr)
    {
        if (actionTypeStr == s_TypeBoolStr)
        {
            return XR_ACTION_TYPE_BOOLEAN_INPUT;
        }
        else if (actionTypeStr == s_TypeFloatStr)
        {
            return XR_ACTION_TYPE_FLOAT_INPUT;
        }
        else if (actionTypeStr == s_TypeVector2Str)
        {
            return XR_ACTION_TYPE_VECTOR2F_INPUT;
        }
        else if (actionTypeStr == s_TypePoseStr)
        {
            return XR_ACTION_TYPE_POSE_INPUT;
        }
        else if (actionTypeStr == s_TypeVibrationStr)
        {
            return XR_ACTION_TYPE_VIBRATION_OUTPUT;
        }
        return XR_ACTION_TYPE_MAX_ENUM;
    }


    XrActionType InteractionComponentPathDescriptor::GetXrActionType() const
    {
        return GetXrActionType(m_actionTypeStr);
    }


    static AZStd::vector<AZStd::string> GetEditorXrActionTypeNames()
    {
        static AZStd::vector<AZStd::string> s_actionTypeNames = {
                {InteractionComponentPathDescriptor::s_TypeBoolStr   },
                {InteractionComponentPathDescriptor::s_TypeFloatStr  },
                {InteractionComponentPathDescriptor::s_TypeVector2Str},
                {InteractionComponentPathDescriptor::s_TypePoseStr   },
                {InteractionComponentPathDescriptor::s_TypeVibrationStr   },
        };
        return s_actionTypeNames;
    }


    void InteractionComponentPathDescriptor::Reflect(AZ::ReflectContext* context)
    {
        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<InteractionComponentPathDescriptor>()
                ->Version(1)
                ->Field("Name", &InteractionComponentPathDescriptor::m_name)
                ->Field("Path", &InteractionComponentPathDescriptor::m_path)
                ->Field("ActionType", &InteractionComponentPathDescriptor::m_actionTypeStr)
                ;

            AZ::EditContext* edit = serialize->GetEditContext();
            if (edit)
            {
                edit->Class<InteractionComponentPathDescriptor>("Component Path", "An OpenXR Component Path that is supported by an OpenXR User Path")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::NameLabelOverride, &InteractionComponentPathDescriptor::GetEditorText)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionComponentPathDescriptor::m_name, "Name", "User friendly name.")
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::AttributesAndValues)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionComponentPathDescriptor::m_path, "Path", "An OpenXR Path string that starts with '/' BUT is relative to a User Path.")
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &InteractionComponentPathDescriptor::m_actionTypeStr, "Action Type", "Data type of this action.")
                    ->Attribute(AZ::Edit::Attributes::StringList, &GetEditorXrActionTypeNames)
                    ;
            }
        }
    }


    AZStd::string InteractionComponentPathDescriptor::GetEditorText()
    {
        if (m_name.empty())
        {
            return "<Unknown Component Path>";
        }
        return m_name;
    }

    /// InteractionComponentPathDescriptor
    ///////////////////////////////////////////////////////////


    ///////////////////////////////////////////////////////////
    /// InteractionUserPathDescriptor
    void InteractionUserPathDescriptor::Reflect(AZ::ReflectContext* context)
    {
        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<InteractionUserPathDescriptor>()
                ->Version(1)
                ->Field("Name", &InteractionUserPathDescriptor::m_name)
                ->Field("Path", &InteractionUserPathDescriptor::m_path)
                ->Field("ComponentPaths", &InteractionUserPathDescriptor::m_componentPathDescriptors)
                ;

            AZ::EditContext* edit = serialize->GetEditContext();
            if (edit)
            {
                edit->Class<InteractionUserPathDescriptor>("User Path", "Represents a User Path supported by an Interaction Profile")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::NameLabelOverride, &InteractionUserPathDescriptor::GetEditorText)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionUserPathDescriptor::m_name, "Name", "User friendly name.")
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::AttributesAndValues)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionUserPathDescriptor::m_path, "Path", "An OpenXR Path string that starts with '/'.")
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionUserPathDescriptor::m_componentPathDescriptors, "Component Paths", "List of component paths supported by this User Path")
                    ;
            }
        }
    }


    AZStd::string InteractionUserPathDescriptor::GetEditorText()
    {
        if (m_name.empty())
        {
            return "<Unknown User Path>";
        }
        return m_name;
    }


    const InteractionComponentPathDescriptor* InteractionUserPathDescriptor::GetComponentPathDescriptor(const AZStd::string& componentPathName) const
    {
        for (const auto& componentPathDescriptor : m_componentPathDescriptors)
        {
            if (componentPathDescriptor.m_name == componentPathName)
            {
                return &componentPathDescriptor;
            }
        }
        return nullptr;
    }

    /// InteractionUserPathDescriptor
    ///////////////////////////////////////////////////////////


    ///////////////////////////////////////////////////////////
    /// InteractionProfileDescriptor
    void InteractionProfileDescriptor::Reflect(AZ::ReflectContext* context)
    {
        InteractionComponentPathDescriptor::Reflect(context);
        InteractionUserPathDescriptor::Reflect(context);

        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<InteractionProfileDescriptor>()
                ->Version(1)
                ->Field("UniqueName", &InteractionProfileDescriptor::m_name)
                ->Field("Path", &InteractionProfileDescriptor::m_path)
                ->Field("UserPathDescriptors", &InteractionProfileDescriptor::m_userPathDescriptors)
                ->Field("CommonComponentPathDescriptors", &InteractionProfileDescriptor::m_commonComponentPathDescriptors)
                ;

            AZ::EditContext* edit = serialize->GetEditContext();
            if (edit)
            {
                edit->Class<InteractionProfileDescriptor>(
                    "Interaction Profile", "Defines an OpenXR Interaction Profile Supported by O3DE.")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::NameLabelOverride, &InteractionProfileDescriptor::GetEditorText)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionProfileDescriptor::m_name, "Unique Name", "Unique name across all interaction profiles")
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::AttributesAndValues)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionProfileDescriptor::m_path, "Path", "OpenXR Canonical Path for this interation profile.")
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionProfileDescriptor::m_userPathDescriptors, "User Paths", "List of user paths")
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionProfileDescriptor::m_commonComponentPathDescriptors, "Common Component Paths", "List of component paths supported by all User Paths")
                    ;
            }
        }
    }


    AZStd::string InteractionProfileDescriptor::GetEditorText()
    {
        if (m_name.empty())
        {
            return "<Unknown Profile>";
        }
        return m_name;
    }


    const InteractionUserPathDescriptor* InteractionProfileDescriptor::GetUserPathDescriptor(const AZStd::string& userPathName) const
    {
        for (const auto& userPathDescriptor : m_userPathDescriptors)
        {
            if (userPathDescriptor.m_name == userPathName)
            {
                return &userPathDescriptor;
            }
        }
        return nullptr;
    }


    const InteractionComponentPathDescriptor* InteractionProfileDescriptor::GetCommonComponentPathDescriptor(const AZStd::string& componentPathName) const
    {
        for (const auto& componentPathDescriptor : m_commonComponentPathDescriptors)
        {
            if (componentPathDescriptor.m_name == componentPathName)
            {
                return &componentPathDescriptor;
            }
        }
        return nullptr;
    }


    const InteractionComponentPathDescriptor* InteractionProfileDescriptor::GetComponentPathDescriptor(const InteractionUserPathDescriptor& userPathDescriptor,
        const AZStd::string& componentPathName) const
    {
        auto componentPathDescriptor = userPathDescriptor.GetComponentPathDescriptor(componentPathName);
        if (!componentPathDescriptor)
        {
            // Look in common paths
            return GetCommonComponentPathDescriptor(componentPathName);
        }
        return componentPathDescriptor;
    }


    AZStd::string InteractionProfileDescriptor::GetComponentAbsolutePath(const InteractionUserPathDescriptor& userPathDescriptor,
        const AZStd::string& componentPathName) const
    {
        // First check if the user path owns the component path, if not, search in the common components list.
        auto componentPathDescriptor = GetComponentPathDescriptor(userPathDescriptor, componentPathName);
        if (!componentPathDescriptor)
        {
            return {};
        }
        return userPathDescriptor.m_path + componentPathDescriptor->m_path;
    }
    /// InteractionProfileDescriptor
    ///////////////////////////////////////////////////////////


    ///////////////////////////////////////////////////////////
    /// InteractionProfilesAsset
    void InteractionProfilesAsset::Reflect(AZ::ReflectContext* context)
    {
        InteractionProfileDescriptor::Reflect(context);

        AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context);
        if (serialize)
        {
            serialize->Class<InteractionProfilesAsset, AZ::Data::AssetData>()
                ->Version(1)
                ->Attribute(AZ::Edit::Attributes::EnableForAssetEditor, true)
                ->Field("InteractionProfiles", &InteractionProfilesAsset::m_interactionProfileDescriptors)
                ;

            AZ::EditContext* edit = serialize->GetEditContext();
            if (edit)
            {
                edit->Class<InteractionProfilesAsset>(
                    s_assetTypeName, "Defines the OpenXR Interaction Profiles supported by O3DE.")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &InteractionProfilesAsset::m_interactionProfileDescriptors, "Interaction Profiles", "List of interaction profile descriptors.")
                    ;
            }
        }
    }


    const InteractionProfileDescriptor* InteractionProfilesAsset::GetInteractionProfileDescriptor(const AZStd::string& profileName) const
    {
        for (const auto& profileDescriptor : m_interactionProfileDescriptors)
        {
            if (profileName == profileDescriptor.m_name)
            {
                return &profileDescriptor;
            }
        }
        return nullptr;
    }


    const AZStd::string& InteractionProfilesAsset::GetActionPathTypeStr(const AZStd::string& profileName, const AZStd::string& userPathName, const AZStd::string& componentPathName) const
    {
        static const AZStd::string emptyStr;
        const auto profileDescriptor = GetInteractionProfileDescriptor(profileName);
        if (!profileDescriptor)
        {
            return emptyStr;
        }
        const auto userPathDescriptor = profileDescriptor->GetUserPathDescriptor(userPathName);
        if (!userPathDescriptor)
        {
            return emptyStr;
        }
        const auto componentPathDescriptor = profileDescriptor->GetComponentPathDescriptor(*userPathDescriptor, componentPathName);
        if (!componentPathDescriptor)
        {
            return emptyStr;
        }
        return componentPathDescriptor->m_actionTypeStr;
    }

    /// InteractionProfilesAsset
    ///////////////////////////////////////////////////////////


    ///////////////////////////////////////////////////////////
    /// InteractionProfilesAssetHandler
    InteractionProfilesAssetHandler::InteractionProfilesAssetHandler()
        : AzFramework::GenericAssetHandler<InteractionProfilesAsset>(
            InteractionProfilesAsset::s_assetTypeName,
            "Other",
            InteractionProfilesAsset::s_assetExtension)
    {
    }
    
    bool InteractionProfilesAssetHandler::SaveAssetData(const AZ::Data::Asset<AZ::Data::AssetData>& asset, AZ::IO::GenericStream* stream)
    {
        auto profileAsset = asset.GetAs<InteractionProfilesAsset>();
        if (!profileAsset)
        {
            AZ_Error(LogName, false, "This should be an OpenXR Interaction Profile Asset, as this is the only type this handler can process.");
            return false;
        }
        
        auto outcome = OpenXR::AssetsValidator::ValidateInteractionProfilesAsset(*profileAsset);
        if (!outcome.IsSuccess())
        {
            AZ_Error(LogName, false, "Can't save this interaction profiles asset. Reason:\n%s\n", outcome.GetError().c_str());
            return false;
        }
    
        if (!m_serializeContext)
        {
            AZ_Error(LogName, false, "Can't save the OpenXR Interaction Profile Asset without a serialize context.");
            return false;
        }
    
        return AZ::Utils::SaveObjectToStream(*stream, AZ::ObjectStream::ST_JSON, profileAsset,
            asset->RTTI_GetType(), m_serializeContext);
    }
    /// InteractionProfilesAssetHandler
    ///////////////////////////////////////////////////////////

} // namespace OpenXR
