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

#include <cstring>

namespace AZ::Internal
{
    inline constexpr char InvalidSymbolValueMessage[] = "AZ::Symbol requires valid UTF-8 without embedded null characters";

    [[nodiscard]]
    constexpr bool IsUtf8Continuation(
        const u8 value)
    {
        return (value & 0xC0) == 0x80;
    }

    //! Validates UTF-8 without normalization or case folding.
    //! U+0000 is excluded so every value has a faithful C-string view.
    [[nodiscard]]
    constexpr bool IsValidSymbolValue(
        const AZStd::string_view value)
    {
        const char* const data = value.data();
        const size_t size = value.size();
        size_t offset = 0;
        while (offset < size)
        {
            const u8 first = static_cast<u8>(data[offset]);
            if (first >= 0x01 && first <= 0x7F)
            {
                if (!az_builtin_is_constant_evaluated() && size - offset >= sizeof(u64))
                {
                    u64 bytes;
                    std::memcpy(&bytes, data + offset, sizeof(bytes));
                    constexpr u64 highBits = 0x8080808080808080ULL;
                    constexpr u64 ones = 0x0101010101010101ULL;
                    // Non-ASCII bytes already have their high bit set. Subtraction sets it for zero bytes.
                    if (((bytes | (bytes - ones)) & highBits) == 0)
                    {
                        offset += sizeof(bytes);
                        continue;
                    }
                }
                ++offset;
                continue;
            }

            if (first >= 0xC2 && first <= 0xDF)
            {
                if (size - offset < 2 || !IsUtf8Continuation(static_cast<u8>(data[offset + 1])))
                {
                    return false;
                }
                offset += 2;
                continue;
            }

            if (first >= 0xE0 && first <= 0xEF)
            {
                if (size - offset < 3)
                {
                    return false;
                }

                const u8 second = static_cast<u8>(data[offset + 1]);
                const u8 third = static_cast<u8>(data[offset + 2]);
                const bool secondIsValid =
                    (first == 0xE0 && second >= 0xA0 && second <= 0xBF)
                    || (first == 0xED && second >= 0x80 && second <= 0x9F)
                    || ((first >= 0xE1 && first <= 0xEC) && IsUtf8Continuation(second))
                    || ((first >= 0xEE && first <= 0xEF) && IsUtf8Continuation(second));
                if (!secondIsValid || !IsUtf8Continuation(third))
                {
                    return false;
                }
                offset += 3;
                continue;
            }

            if (first >= 0xF0 && first <= 0xF4)
            {
                if (size - offset < 4)
                {
                    return false;
                }

                const u8 second = static_cast<u8>(data[offset + 1]);
                const u8 third = static_cast<u8>(data[offset + 2]);
                const u8 fourth = static_cast<u8>(data[offset + 3]);
                const bool secondIsValid =
                    (first == 0xF0 && second >= 0x90 && second <= 0xBF)
                    || ((first >= 0xF1 && first <= 0xF3) && IsUtf8Continuation(second))
                    || (first == 0xF4 && second >= 0x80 && second <= 0x8F);
                if (!secondIsValid || !IsUtf8Continuation(third) || !IsUtf8Continuation(fourth))
                {
                    return false;
                }
                offset += 4;
                continue;
            }

            return false;
        }

        return true;
    }
} // namespace AZ::Internal
