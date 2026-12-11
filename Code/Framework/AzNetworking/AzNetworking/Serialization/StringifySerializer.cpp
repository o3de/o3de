/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzNetworking/Serialization/StringifySerializer.h>

namespace AzNetworking
{
    StringifySerializer::StringifySerializer()
    {
        ;
    }

    StringifySerializer::~StringifySerializer()
    {
        ;
    }

    const StringifySerializer::ValueMap& StringifySerializer::GetValueMap() const
    {
        return m_valueMap;
    }

    SerializerMode StringifySerializer::GetSerializerMode() const
    {
        return SerializerMode::ReadFromObject;
    }

    bool StringifySerializer::Serialize(bool& value, const char* name)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(int8_t& value, const char* name, int8_t, int8_t)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(int16_t& value, const char* name, int16_t, int16_t)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(int32_t& value, const char* name, int32_t, int32_t)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(long& value, const char* name, long, long)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(AZ::s64& value, const char* name, AZ::s64, AZ::s64)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(uint8_t& value, const char* name, uint8_t, uint8_t)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(uint16_t& value, const char* name, uint16_t, uint16_t)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(uint32_t& value, const char* name, uint32_t, uint32_t)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(unsigned long& value, const char* name, unsigned long, unsigned long)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(AZ::u64& value, const char* name, AZ::u64, AZ::u64)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(float& value, const char* name, float, float)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::Serialize(double& value, const char* name, double, double)
    {
        return ProcessData(name, value);
    }

    bool StringifySerializer::SerializeBytes(
        uint8_t* buffer,
        uint32_t bufferCapacity,
        bool isString,
        uint32_t& outSize,
        const char* name)
    {
        if (!isString)
        {
            return false;
        }

        if (outSize > bufferCapacity || (outSize > 0 && buffer == nullptr))
        {
            Invalidate();
            return false;
        }

        const AZStd::string_view value{reinterpret_cast<const char*>(buffer), outSize};
        return ProcessString(name, value);
    }

    bool StringifySerializer::BeginObject(const char* name)
    {
        m_prefixSizeStack.push_back(m_prefix.size());
        m_prefix += name;
        m_prefix += ".";
        return true;
    }

    bool StringifySerializer::EndObject(const char*)
    {
        m_prefix.resize(m_prefixSizeStack.back());
        m_prefixSizeStack.pop_back();
        return true;
    }

    const uint8_t* StringifySerializer::GetBuffer() const
    {
        return nullptr;
    }

    uint32_t StringifySerializer::GetCapacity() const
    {
        return 0;
    }

    uint32_t StringifySerializer::GetSize() const
    {
        return 0;
    }

    template <typename T>
    bool StringifySerializer::ProcessData(const char* name, const T& value)
    {
        return ProcessString(name, AZ::ConsoleTypeHelpers::ValueToString(value));
    }

    bool StringifySerializer::ProcessString(const char* name, AZStd::string_view value)
    {
        const AZStd::string keyString = m_prefix + name;
        auto [entry, inserted] = m_valueMap.try_emplace(keyString, value);
        if (!inserted)
        {
            AZ_Assert(entry->second == value, "Value map contains '%s' with a different value.", keyString.c_str());
            entry->second = value;
        }
        return true;
    }
}
