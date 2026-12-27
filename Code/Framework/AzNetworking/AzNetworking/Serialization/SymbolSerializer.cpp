/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzNetworking/Serialization/ISerializer.h>

#include <AzCore/Symbol/Symbol.h>
#include <AzCore/std/containers/array.h>
#include <AzCore/std/string/string_view.h>

namespace AzNetworking
{
    static AZ_NO_INLINE bool DeserializeSymbol(
        ISerializer& serializer,
        AZ::Symbol& symbol,
        AZStd::string_view currentValue)
    {
        AZStd::array<char, SerializeObjectHelper<AZ::Symbol>::MaxStringSize> valueBuffer;
        AZ::u32 valueSize = static_cast<AZ::u32>(currentValue.size());
        if (!currentValue.empty())
        {
            currentValue.copy(valueBuffer.data(), currentValue.size());
        }

        if (!serializer.SerializeBytes(reinterpret_cast<AZ::u8*>(valueBuffer.data()), static_cast<AZ::u32>(valueBuffer.size()), true, valueSize, "Value"))
        {
            return false;
        }

        if (!serializer.IsValid())
        {
            return false;
        }

        if (valueSize > static_cast<AZ::u32>(valueBuffer.size()))
        {
            serializer.Invalidate();
            return false;
        }

        const AZStd::string_view value{valueBuffer.data(), valueSize};
        if (value == currentValue)
        {
            return true;
        }

        if (const AZStd::optional<AZ::Symbol> decodedSymbol = AZ::Symbol::TryCreate(value))
        {
            symbol = *decodedSymbol;
            return true;
        }

        serializer.Invalidate();
        return false;
    }

    bool SerializeObjectHelper<AZ::Symbol>::SerializeObject(
        ISerializer& serializer,
        AZ::Symbol& symbol)
    {
        const AZStd::string_view currentValue = symbol.GetStringView();
        if (currentValue.size() > MaxStringSize)
        {
            serializer.Invalidate();
            return false;
        }
        if (serializer.GetSerializerMode() != SerializerMode::ReadFromObject)
        {
            return DeserializeSymbol(serializer, symbol, currentValue);
        }

        AZ::u32 valueSize = static_cast<AZ::u32>(currentValue.size());
        AZ::u8* valueData = const_cast<AZ::u8*>(reinterpret_cast<const AZ::u8*>(symbol.GetCStr()));
        return serializer.SerializeBytes(valueData, MaxStringSize, true, valueSize, "Value");
    }
} // namespace AzNetworking
