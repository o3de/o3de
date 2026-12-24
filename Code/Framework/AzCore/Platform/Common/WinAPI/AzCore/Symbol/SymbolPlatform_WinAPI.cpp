/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Symbol/Internal/SymbolPlatform.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>
#include <AzCore/Symbol/Internal/SymbolValidation.h>
#include <AzCore/PlatformIncl.h>

#include <intrin.h>

namespace AZ::Internal
{
    void* AllocateSymbolStorage(
        size_t size,
        size_t alignment)
    {
        if (alignment > MEMORY_ALLOCATION_ALIGNMENT)
        {
            return nullptr;
        }
        return HeapAlloc(GetProcessHeap(), 0, size);
    }

    void FreeSymbolStorage(
        void* address)
    {
        if (address)
        {
            HeapFree(GetProcessHeap(), 0, address);
        }
    }

    [[noreturn]] void TerminateSymbolModuleLoad(
        AZStd::string_view value)
    {
        const char* reason = "AZ::Symbol could not allocate storage";
        if (!IsSymbolValueSizeAllowed(value.size()))
        {
            reason = "AZ::Symbol value exceeds the configured limit";
        }
        else if (!IsValidSymbolValue(value))
        {
            reason = InvalidSymbolValueMessage;
        }
        // Keep the diagnosis in the crashing thread's dump without taking any logging or CRT locks.
        [[maybe_unused]] const char* volatile failureReason = reason;
        [[maybe_unused]] volatile size_t valueBytes = value.size();
        __fastfail(FAST_FAIL_FATAL_APP_EXIT);
    }
} // namespace AZ::Internal
