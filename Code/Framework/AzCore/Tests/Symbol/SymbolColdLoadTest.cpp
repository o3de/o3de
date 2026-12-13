/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Module/DynamicModuleHandle.h>
#include <AzCore/Symbol/Symbol.h>

#include <cstdio>

int main()
{
    using LoadFlags = AZ::DynamicModuleHandle::LoadFlags;
    const auto producer = AZ::DynamicModuleHandle::Create("AzCoreTestDLL");
    if (producer->Load(LoadFlags::NoLoad))
    {
        std::fputs("Expected an unloaded producer after the residency probe.\n", stderr);
        return 1;
    }

    // Loading the producer must be the first use of Symbol in this process.
    if (!producer->Load(LoadFlags::InitFuncRequired))
    {
        std::fputs("Failed to load AzCoreTestDLL.\n", stderr);
        return 1;
    }
    if (!AZ::Symbol::Find("CrossModuleSymbol") || !AZ::Symbol::Find("CrossModuleDirectSymbol"))
    {
        std::fputs("The producer and host must share the same Symbol table.\n", stderr);
        return 1;
    }
    return 0;
}
