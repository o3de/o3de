/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <OnDemandZeroPages.h>
#include <sys/mman.h>

namespace MultiplayerCompressionTests
{
    char* AllocateOnDemandZeroPages(size_t size)
    {
        void* data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        return data == MAP_FAILED ? nullptr : static_cast<char*>(data);
    }

    void FreeOnDemandZeroPages(char* data, size_t size)
    {
        munmap(data, size);
    }
} // namespace MultiplayerCompressionTests
