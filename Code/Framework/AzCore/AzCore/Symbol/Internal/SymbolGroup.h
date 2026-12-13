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
    inline constexpr u8 SymbolGroupEmptyControl = 0x80;

    struct SymbolGroupMasks final
    {
        u16 m_matches;
        u16 m_empty;
    };

    //! Produces match and empty masks with bit i corresponding to control byte i.
    class AZCORE_API SymbolGroup final
    {
    public:
        static constexpr size_t Width = 16;

        [[nodiscard]]
        static SymbolGroupMasks Match(
            const u8* controls,
            u8 fingerprint);

        [[nodiscard]]
        static u16 MatchEmpty(
            const u8* controls);

        [[nodiscard]]
        static SymbolGroupMasks MatchScalar(
            const u8* controls,
            u8 fingerprint);
    };
} // namespace AZ::Internal
