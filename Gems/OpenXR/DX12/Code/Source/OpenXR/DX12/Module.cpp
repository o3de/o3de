/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Module/Module.h>

namespace OpenXR::DX12
{
    class Module final
        : public AZ::Module
    {
    public:
        AZ_RTTI(Module, "{6F4FDE06-A682-4F08-AB0D-DBED7EB67ABE}", AZ::Module);
        AZ_CLASS_ALLOCATOR(Module, AZ::SystemAllocator);
    };
}

AZ_DECLARE_MODULE_CLASS(Gem_OpenXR_DX12, OpenXR::DX12::Module)
