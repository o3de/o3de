/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Symbol/SymbolSerializer.h>

#include <AzCore/IO/GenericStreams.h>
#include <AzCore/std/algorithm.h>
#include <AzCore/std/containers/array.h>
#include <AzCore/std/string/string_view.h>
#include <AzCore/Symbol/Internal/SymbolSerializerBuffer.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>

namespace AZ
{
    namespace
    {
        constexpr size_t MaxBinarySize = []
        {
            if constexpr (Internal::SymbolValueSizeLimit != 0 && Internal::SymbolValueSizeLimit < Internal::SymbolStorageLimit)
            {
                return Internal::SymbolValueSizeLimit + 1;
            }
            return Internal::SymbolStorageLimit;
        }();
        constexpr size_t MaxEncodedTextSize = (MaxBinarySize - 1) * 3;
        constexpr size_t TextOutputChunkSize = 256;
        constexpr char UppercaseHexDigits[] = "0123456789ABCDEF";

        [[nodiscard]]
        constexpr bool TryDecodeHexDigit(
            const char digit,
            u8& value)
        {
            if (digit >= '0' && digit <= '9')
            {
                value = static_cast<u8>(digit - '0');
                return true;
            }
            if (digit >= 'A' && digit <= 'F')
            {
                value = static_cast<u8>(digit - 'A' + 10);
                return true;
            }
            if (digit >= 'a' && digit <= 'f')
            {
                value = static_cast<u8>(digit - 'a' + 10);
                return true;
            }
            return false;
        }
    } // namespace

    static size_t WriteSymbolText(
        const AZStd::string_view value,
        IO::GenericStream& output)
    {
        AZStd::array<char, TextOutputChunkSize> textOutput;
        size_t bufferedSize = 0;
        size_t encodedSize = 0;

        const auto flushOutput = [&output, &textOutput, &bufferedSize]() -> bool
        {
            if (bufferedSize == 0)
            {
                return true;
            }
            if (output.Write(bufferedSize, textOutput.data()) != bufferedSize)
            {
                return false;
            }
            bufferedSize = 0;
            return true;
        };

        const auto appendRawByte = [&flushOutput, &textOutput, &bufferedSize, &encodedSize](const char byte) -> bool
        {
            if (bufferedSize == textOutput.size() && !flushOutput())
            {
                return false;
            }
            textOutput[bufferedSize++] = byte;
            ++encodedSize;
            return true;
        };

        const auto appendEscapedByte = [&flushOutput, &textOutput, &bufferedSize, &encodedSize](const u8 byte) -> bool
        {
            constexpr size_t EscapeSize = 3;
            if (textOutput.size() - bufferedSize < EscapeSize && !flushOutput())
            {
                return false;
            }
            textOutput[bufferedSize++] = '%';
            textOutput[bufferedSize++] = UppercaseHexDigits[byte >> 4];
            textOutput[bufferedSize++] = UppercaseHexDigits[byte & 0x0F];
            encodedSize += EscapeSize;
            return true;
        };

        size_t index = 0;
        while (index < value.size())
        {
            const u8 byte = static_cast<u8>(value[index]);
            size_t escapeByteCount = 0;
            if (byte == '%' || (byte >= 0x01 && byte <= 0x1F))
            {
                escapeByteCount = 1;
            }
            else if (byte == 0xEF
                && index + 2 < value.size()
                && static_cast<u8>(value[index + 1]) == 0xBF
                && (static_cast<u8>(value[index + 2]) == 0xBE
                    || static_cast<u8>(value[index + 2]) == 0xBF))
            {
                escapeByteCount = 3;
            }

            if (escapeByteCount > 0)
            {
                for (size_t escapedIndex = 0; escapedIndex < escapeByteCount; ++escapedIndex)
                {
                    if (!appendEscapedByte(static_cast<u8>(value[index + escapedIndex])))
                    {
                        return 0;
                    }
                }
                index += escapeByteCount;
            }
            else
            {
                if (!appendRawByte(value[index]))
                {
                    return 0;
                }
                ++index;
            }
        }

        if (!flushOutput())
        {
            return 0;
        }
        return encodedSize;
    }

    size_t SymbolSerializer::DataToText(
        IO::GenericStream& input,
        IO::GenericStream& output,
        bool)
    {
        const AZ::u64 inputSize = input.GetLength();
        if (inputSize == 0 || inputSize > MaxBinarySize)
        {
            return 0;
        }

        const size_t binarySize = static_cast<size_t>(inputSize);
        Internal::SymbolSerializerBuffer buffer;
        if (binarySize <= buffer.GetCapacity() || !input.CanSeek())
        {
            if (!buffer.Reserve(binarySize) || input.Read(binarySize, buffer.GetData()) != binarySize || buffer[binarySize - 1] != '\0')
            {
                return 0;
            }
            const AZStd::string_view value{buffer.GetData(), binarySize - 1};
            if (!Symbol::IsValid(value))
            {
                return 0;
            }
            return WriteSymbolText(value, output);
        }

        // ObjectStream supplies seekable resident bytes. Validate the whole value before writing, keeping only one block at a time.
        const auto visitChunks = [&](auto visit)
        {
            size_t carry = 0;
            size_t remaining = binarySize;
            while (remaining > 0)
            {
                const size_t readSize = AZStd::min(remaining, buffer.GetCapacity() - carry);
                if (input.Read(readSize, buffer.GetData() + carry) != readSize)
                {
                    return false;
                }
                remaining -= readSize;
                const size_t size = carry + readSize;
                size_t end = size;
                if (remaining == 0)
                {
                    if (buffer[--end] != '\0')
                    {
                        return false;
                    }
                }
                else if (static_cast<u8>(buffer[size - 1]) >= 0x80)
                {
                    // Keep the last UTF-8 sequence together even when the read ends inside it.
                    --end;
                    while (end > 0 && Internal::IsUtf8Continuation(static_cast<u8>(buffer[end])))
                    {
                        --end;
                    }
                    if (size - end > 4)
                    {
                        return false;
                    }
                }
                const AZStd::string_view part{buffer.GetData(), end};
                if (!Symbol::IsValid(part) || !visit(part))
                {
                    return false;
                }
                carry = size - end;
                if (remaining > 0 && carry != 0)
                {
                    AZStd::char_traits<char>::move(buffer.GetData(), buffer.GetData() + end, carry);
                }
            }
            return true;
        };

        const auto validateOnly = [](AZStd::string_view)
        {
            return true;
        };

        if (!visitChunks(validateOnly))
        {
            return 0;
        }
        input.Seek(0, IO::GenericStream::ST_SEEK_BEGIN);
        size_t encodedSize = 0;
        const auto writeChunk = [&encodedSize, &output](const AZStd::string_view part)
        {
            const size_t count = WriteSymbolText(part, output);
            encodedSize += count;
            return count != 0 || part.empty();
        };

        if (input.GetCurPos() != 0 || !visitChunks(writeChunk))
        {
            return 0;
        }
        return encodedSize;
    }

    size_t SymbolSerializer::TextToData(
        const char* text,
        unsigned int,
        IO::GenericStream& stream,
        bool)
    {
        if (!text)
        {
            return 0;
        }

        const size_t encodedSize = strnlen(text, MaxEncodedTextSize + 1);
        if (encodedSize > MaxEncodedTextSize)
        {
            return 0;
        }

        Internal::SymbolSerializerBuffer decodedValue;
        if (encodedSize >= decodedValue.GetCapacity())
        {
            // Size for decoded bytes so escaped values can still use inline storage.
            size_t capacity = encodedSize + 1;
            for (size_t textIndex = 0; textIndex < encodedSize; ++textIndex)
            {
                if (text[textIndex] == '%')
                {
                    if (encodedSize - textIndex < 3)
                    {
                        return 0;
                    }
                    capacity -= 2;
                    textIndex += 2;
                }
            }
            if (capacity > MaxBinarySize || !decodedValue.Reserve(capacity))
            {
                return 0;
            }
        }

        char* decodedData = decodedValue.GetData();
        size_t decodedSize = 0;
        size_t index = 0;
        while (index < encodedSize)
        {
            u8 decodedByte;
            if (text[index] == '%')
            {
                if (index + 2 >= encodedSize)
                {
                    return 0;
                }

                u8 highNibble = 0;
                u8 lowNibble = 0;
                if (!TryDecodeHexDigit(text[index + 1], highNibble)
                    || !TryDecodeHexDigit(text[index + 2], lowNibble))
                {
                    return 0;
                }
                decodedByte = static_cast<u8>((highNibble << 4) | lowNibble);
                index += 3;
            }
            else
            {
                decodedByte = static_cast<u8>(text[index]);
                ++index;
            }

            if (decodedByte == 0)
            {
                return 0;
            }
            decodedData[decodedSize++] = static_cast<char>(decodedByte);
        }

        const AZStd::string_view value{decodedValue.GetData(), decodedSize};
        if (decodedSize >= MaxBinarySize || !Symbol::IsValid(value))
        {
            return 0;
        }

        decodedValue[decodedSize] = '\0';
        const size_t serializedSize = decodedSize + 1;
        if (stream.Write(serializedSize, decodedValue.GetData()) != serializedSize)
        {
            return 0;
        }
        return serializedSize;
    }

    size_t SymbolSerializer::Save(
        const void* classPtr,
        IO::GenericStream& stream,
        bool)
    {
        const Symbol* symbol = static_cast<const Symbol*>(classPtr);
        const AZStd::string_view value = symbol->GetStringView();
        const size_t serializedSize = value.size() + 1;
        if (stream.Write(serializedSize, symbol->GetCStr()) != serializedSize)
        {
            return 0;
        }
        return serializedSize;
    }

    bool SymbolSerializer::Load(
        void* classPtr,
        IO::GenericStream& stream,
        unsigned int,
        bool)
    {
        const AZ::u64 inputSize = stream.GetLength();
        if (inputSize == 0 || inputSize > MaxBinarySize)
        {
            return false;
        }

        const size_t size = static_cast<size_t>(inputSize);
        Internal::SymbolSerializerBuffer encodedValue;
        if (!encodedValue.Reserve(size)
            || stream.Read(size, encodedValue.GetData()) != size
            || encodedValue[size - 1] != '\0')
        {
            return false;
        }

        const AZStd::string_view value{encodedValue.GetData(), size - 1};
        const AZStd::optional<Symbol> symbol = Symbol::TryCreate(value);
        if (!symbol)
        {
            return false;
        }

        Symbol* output = static_cast<Symbol*>(classPtr);
        *output = *symbol;
        return true;
    }

    bool SymbolSerializer::CompareValueData(
        const void* lhs,
        const void* rhs)
    {
        const Symbol* lhsSymbol = static_cast<const Symbol*>(lhs);
        const Symbol* rhsSymbol = static_cast<const Symbol*>(rhs);
        return *lhsSymbol == *rhsSymbol;
    }
} // namespace AZ
