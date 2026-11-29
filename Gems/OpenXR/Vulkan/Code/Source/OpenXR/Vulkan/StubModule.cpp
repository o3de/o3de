/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Module/Module.h>

namespace OpenXR::Vulkan
{
    class Module final
        : public AZ::Module
    {
    public:
        AZ_RTTI(Module, "{958CB096-796C-42C7-9B29-17C6FE792C30}", AZ::Module);
        AZ_CLASS_ALLOCATOR(Module, AZ::SystemAllocator);
    };
}

AZ_DECLARE_MODULE_CLASS(Gem_OpenXR_Vulkan, OpenXR::Vulkan::Module)
