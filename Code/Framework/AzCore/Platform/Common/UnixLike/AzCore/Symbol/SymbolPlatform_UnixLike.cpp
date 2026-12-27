/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Symbol/Internal/SymbolPlatform.h>

#include <cstdlib>
#include <unistd.h>

namespace AZ::Internal
{
    void* AllocateSymbolStorage(
        size_t size,
        size_t alignment)
    {
        if (alignment < sizeof(void*))
        {
            alignment = sizeof(void*);
        }
        void* address = nullptr;
        if (::posix_memalign(&address, alignment, size) != 0)
        {
            return nullptr;
        }
        return address;
    }

    void FreeSymbolStorage(
        void* address)
    {
        std::free(address);
    }

    [[noreturn]] void TerminateSymbolModuleLoad(
        [[maybe_unused]] AZStd::string_view value)
    {
        // The engine's signal handlers log and symbolize stack frames.
        _exit(EXIT_FAILURE);
    }
} // namespace AZ::Internal
