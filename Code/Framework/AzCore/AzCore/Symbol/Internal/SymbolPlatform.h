/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>
#include <AzCore/std/string/string_view.h>

namespace AZ::Internal
{
    // These operations can run under the module loader lock and must avoid trace and allocator callbacks.
    [[nodiscard]] AZCORE_API void* AllocateSymbolStorage(
        size_t size,
        size_t alignment);

    AZCORE_API void FreeSymbolStorage(
        void* address);

    [[noreturn]] void TerminateSymbolModuleLoad(
        AZStd::string_view value);
} // namespace AZ::Internal
