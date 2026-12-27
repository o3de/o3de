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

namespace AZ
{
    class Symbol;
}

namespace AZ::Internal
{
    constexpr size_t SymbolStorageLimit = size_t{1024} * 1024 * 1024;

    //! Build-time admission policy in UTF-8 bytes, excluding the terminator.
    //! Zero disables this policy ceiling.
    constexpr size_t SymbolValueSizeLimit = size_t{32} * 1024;

    [[nodiscard]]
    constexpr bool IsSymbolValueSizeAllowed(
        [[maybe_unused]] const size_t size)
    {
        if constexpr (SymbolValueSizeLimit != 0)
        {
            return size <= SymbolValueSizeLimit;
        }
        else
        {
            return true;
        }
    }

    //! Prepares Symbols before a native load and guards failure diagnostics until it returns.
    class [[nodiscard]] ScopedSymbolModuleLoad final
    {
    public:
        AZ_DISABLE_COPY_MOVE(ScopedSymbolModuleLoad);

        ScopedSymbolModuleLoad();
        ~ScopedSymbolModuleLoad();
    };

    //! Read-only snapshot of requested storage owned by the process-local SymbolTable.
    struct AZCORE_API SymbolStorageStats final
    {
        size_t m_used = 0;
        size_t m_limit = 0;
        size_t m_arenaSize = 0;
        size_t m_tableSize = 0;
        size_t m_entryCount = 0;
    };

    [[nodiscard]]
    AZCORE_API SymbolStorageStats GetSymbolStorageStats();

    //! Validates and interns a value, preserving result on failure.
    [[nodiscard]]
    AZCORE_API bool TryCreateSymbol(
        Symbol& result,
        AZStd::string_view value);

    //! Looks up a value without creating permanent storage.
    //! Empty is always found as the valid empty Symbol.
    [[nodiscard]]
    AZCORE_API bool FindSymbol(
        Symbol& result,
        AZStd::string_view value);
} // namespace AZ::Internal
