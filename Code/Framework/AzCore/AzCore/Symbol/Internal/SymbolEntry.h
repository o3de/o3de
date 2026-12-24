/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>

namespace AZ::Internal
{
    struct alignas(8) SymbolEntry final
    {
        [[nodiscard]]
        const char* GetData() const
        {
            return reinterpret_cast<const char*>(this + 1);
        }

        // The low bits select the probe group and fingerprint. Equality also compares the spelling.
        u32 m_hash;
        u32 m_size;
    };

    // The Natvis display reads the private entry layout from consumer modules.
    static_assert(offsetof(SymbolEntry, m_size) == sizeof(u32));
    static_assert(sizeof(SymbolEntry) == 2 * sizeof(u32));
} // namespace AZ::Internal
