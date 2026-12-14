/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <OnDemandZeroPages.h>
#include <AzCore/PlatformIncl.h>

namespace MultiplayerCompressionTests
{
    char* AllocateOnDemandZeroPages(size_t size)
    {
        return static_cast<char*>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    }

    void FreeOnDemandZeroPages(char* data, [[maybe_unused]] size_t size)
    {
        VirtualFree(data, 0, MEM_RELEASE);
    }
} // namespace MultiplayerCompressionTests
