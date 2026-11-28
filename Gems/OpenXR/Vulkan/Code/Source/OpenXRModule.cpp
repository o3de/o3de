/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Module/Module.h>
#include <OpenXR/Vulkan/OpenXRSystemComponent.h>

namespace OpenXR::Vulkan
{
    class Module final
        : public AZ::Module
    {
    public:
        AZ_RTTI(Module, "{8E478203-4D0B-444A-AF32-6375A006ABB7}", AZ::Module);
        AZ_CLASS_ALLOCATOR(Module, AZ::SystemAllocator);

        Module()
        {
            m_descriptors.push_back(SystemComponent::CreateDescriptor());
        }

        AZ::ComponentTypeList GetRequiredSystemComponents() const override
        {
            return { azrtti_typeid<SystemComponent>() };
        }
    };
}

AZ_DECLARE_MODULE_CLASS(Gem_OpenXR_Vulkan, OpenXR::Vulkan::Module)
