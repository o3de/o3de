/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/IO/ByteContainerStream.h>
#include <AzCore/IO/GenericStreams.h>
#include <AzCore/Serialization/ObjectStream.h>
#include <AzCore/Serialization/Utils.h>
#include <AzCore/std/base.h>
#include <AzCore/std/containers/array.h>
#include <AzCore/std/containers/vector.h>
#include <AzCore/std/limits.h>
#include <AzCore/std/string/string.h>
#include <AzCore/std/string/string_view.h>
#include <AzCore/std/utility/pair.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>
#include <AzCore/Symbol/Symbol.h>
#include <AzCore/Symbol/SymbolSerializer.h>
#include <AzCore/UnitTest/TestTypes.h>

namespace UnitTest
{
    namespace
    {
        constexpr char UppercaseHexDigits[] = "0123456789ABCDEF";

        struct SymbolFieldRecord
        {
            AZ_TYPE_INFO(SymbolFieldRecord, "{0FCDC4B4-1B77-41DA-8A8D-4B4A29D0F582}");

            AZ::Symbol m_symbol;
            AZ::u32 m_sibling = 0;
        };

        void AppendPercentEscape(
            AZStd::string& output,
            const AZ::u8 byte)
        {
            output.push_back('%');
            output.push_back(UppercaseHexDigits[byte >> 4]);
            output.push_back(UppercaseHexDigits[byte & 0x0F]);
        }

        AZStd::string MakeXmlUnsafeSymbolValue()
        {
            AZStd::string value{"Text<>&\"'%"};
            for (AZ::u8 control = 0x01; control <= 0x1F; ++control)
            {
                value.push_back(static_cast<char>(control));
            }
            value.append("\xEF\xBF\xBE", 3);
            value.append("\xEF\xBF\xBF", 3);
            value.append("\xF0\x9F\x99\x82", 4);
            return value;
        }

        AZStd::string MakeCanonicalXmlSafeText()
        {
            AZStd::string value{"Text<>&\"'%25"};
            for (AZ::u8 control = 0x01; control <= 0x1F; ++control)
            {
                AppendPercentEscape(value, control);
            }
            value.append("%EF%BF%BE%EF%BF%BF");
            value.append("\xF0\x9F\x99\x82", 4);
            return value;
        }

        AZStd::vector<AZStd::vector<AZStd::byte>> MakeInvalidBinaryValues()
        {
            using AZStd::byte;
            AZStd::vector<AZStd::vector<byte>> values{
                {},
                {byte{'n'}, byte{'o'}, byte{'m'}, byte{'a'}, byte{'r'}, byte{'k'}, byte{'e'}, byte{'r'}},
                {byte{'a'}, byte{0}, byte{'b'}, byte{0}},
                {byte{0xC0}, byte{0xAF}, byte{0}},
                AZStd::vector(65537 + 1, byte{'x'}),
            };
            values.back().back() = byte{0};
            values.back()[65536] = byte{0xFF};
            return values;
        }

        class ReportedLengthStream final
            : public AZ::IO::MemoryStream
        {
        public:
            explicit ReportedLengthStream(
                const AZ::IO::SizeType length)
                : MemoryStream("x", 2)
                , m_length{length}
            {
            }

            AZ::IO::SizeType GetLength() const override
            {
                return m_length;
            }

            AZ::IO::SizeType Read(
                const AZ::IO::SizeType bytes,
                void* output) override
            {
                m_readCalled = true;
                return MemoryStream::Read(bytes, output);
            }

            bool m_readCalled = false;

        private:
            AZ::IO::SizeType m_length;
        };

        class ShortReadStream final
            : public AZ::IO::GenericStream
        {
        public:
            ShortReadStream(
                const void* buffer,
                const size_t bufferSize)
                : m_stream{buffer, bufferSize}
            {
            }

            bool IsOpen() const override
            {
                return m_stream.IsOpen();
            }

            bool CanSeek() const override
            {
                return m_stream.CanSeek();
            }

            bool CanRead() const override
            {
                return m_stream.CanRead();
            }

            bool CanWrite() const override
            {
                return false;
            }

            void Seek(
                const AZ::IO::OffsetType bytes,
                const SeekMode mode) override
            {
                m_stream.Seek(bytes, mode);
            }

            AZ::IO::SizeType Read(
                AZ::IO::SizeType bytes,
                void* outputBuffer) override
            {
                if (!m_returnedShortRead && m_stream.GetCurPos() != 0 && bytes != 0)
                {
                    m_returnedShortRead = true;
                    --bytes;
                }
                return m_stream.Read(bytes, outputBuffer);
            }

            AZ::IO::SizeType Write(
                [[maybe_unused]] AZ::IO::SizeType bytes,
                [[maybe_unused]] const void* inputBuffer) override
            {
                return 0;
            }

            AZ::IO::SizeType GetCurPos() const override
            {
                return m_stream.GetCurPos();
            }

            AZ::IO::SizeType GetLength() const override
            {
                return m_stream.GetLength();
            }

        private:
            AZ::IO::MemoryStream m_stream;
            bool m_returnedShortRead = false;
        };
    } // namespace

    class SymbolSerializerTests
        : public LeakDetectionFixture
    {
    };

    TEST_F(SymbolSerializerTests, BinarySerializationPreservesLongValuesAndTerminalNul)
    {
        AZ::SymbolSerializer serializer;

        const AZ::Symbol empty;
        AZStd::vector<AZStd::byte> emptyBytes;
        AZ::IO::ByteContainerStream emptyStream(&emptyBytes);
        EXPECT_EQ(serializer.Save(&empty, emptyStream, false), 1);
        ASSERT_EQ(emptyBytes.size(), 1);
        EXPECT_EQ(emptyBytes.front(), AZStd::byte{0});

        const AZStd::string longValue(32768, 'm');
        const AZ::Symbol longSymbol{longValue};
        AZStd::vector<AZStd::byte> longBytes;
        AZ::IO::ByteContainerStream longStream(&longBytes);
        EXPECT_EQ(serializer.Save(&longSymbol, longStream, false), longValue.size() + 1);
        ASSERT_EQ(longBytes.size(), longValue.size() + 1);
        EXPECT_EQ(longBytes.back(), AZStd::byte{0});
        const AZStd::string_view serializedValue{
            reinterpret_cast<const char*>(longBytes.data()),
            longValue.size(),
        };
        EXPECT_EQ(serializedValue, longValue);

        AZ::Symbol loaded;
        AZ::IO::MemoryStream inputStream(longBytes.data(), longBytes.size());
        EXPECT_TRUE(serializer.Load(&loaded, inputStream, 0, false));
        EXPECT_EQ(loaded, longSymbol);
    }

    TEST_F(SymbolSerializerTests, BinaryLoadRejectsMalformedAndShortInputWithoutAssignment)
    {
        AZ::SymbolSerializer serializer;
        const AZ::Symbol existing{AZStd::string_view{"ExistingBinarySymbol"}};

        for (const AZStd::vector<AZStd::byte>& invalidValue : MakeInvalidBinaryValues())
        {
            AZ::Symbol output = existing;
            AZ::IO::MemoryStream inputStream(invalidValue.data(), invalidValue.size());
            EXPECT_FALSE(serializer.Load(&output, inputStream, 0, false));
            EXPECT_EQ(output, existing);
        }

        constexpr AZStd::array validBytes{AZStd::byte{'a'}, AZStd::byte{0}};
        AZ::IO::MemoryStream shortInput(validBytes.data(), validBytes.size());
        shortInput.Seek(1, AZ::IO::GenericStream::ST_SEEK_BEGIN);
        AZ::Symbol output = existing;
        EXPECT_FALSE(serializer.Load(&output, shortInput, 0, false));
        EXPECT_EQ(output, existing);
    }

    TEST_F(SymbolSerializerTests, ImpossibleStreamLengthsFailBeforeReadingOrAssigning)
    {
        constexpr AZ::IO::SizeType Lengths[] = {
            0,
            AZ::Internal::SymbolStorageLimit + 1,
            AZ::IO::SizeType{(AZStd::numeric_limits<AZ::u32>::max)()} + 1,
            (AZStd::numeric_limits<AZ::IO::SizeType>::max)(),
        };
        const AZ::Symbol original{"LengthRejectionPreservesValue"};
        AZ::SymbolSerializer serializer;
        for (const AZ::IO::SizeType length : Lengths)
        {
            SCOPED_TRACE(length);
            ReportedLengthStream input{length};
            AZ::Symbol output = original;
            EXPECT_FALSE(serializer.Load(&output, input, 0, false));
            EXPECT_EQ(output, original);
            EXPECT_FALSE(input.m_readCalled);
            AZStd::vector text{'x'};
            AZ::IO::ByteContainerStream textOutput{&text};
            EXPECT_EQ(serializer.DataToText(input, textOutput, false), 0);
            EXPECT_FALSE(input.m_readCalled);
            EXPECT_EQ(textOutput.GetCurPos(), 0);
            EXPECT_EQ(text, AZStd::vector{'x'});
        }
    }

    TEST_F(SymbolSerializerTests, TextAndBinaryRoundTripAcrossInlineAndLongValueBoundaries)
    {
        constexpr size_t Lengths[] = {1022, 1023, 1024, 1025, 32767, 32768};
        AZ::SymbolSerializer serializer;
        for (const size_t length : Lengths)
        {
            for (const char fill : {'v', '%'})
            {
                SCOPED_TRACE(length);
                SCOPED_TRACE(fill);
                AZStd::string value(length, fill);
                size_t utf8Offset = 1021;
                if (utf8Offset > length - 4)
                {
                    utf8Offset = length - 4;
                }
                value.replace(utf8Offset, 4, "\xF0\x9F\x99\x82", 4);
                const AZ::Symbol input{value};
                AZStd::vector<AZStd::byte> binary;
                AZ::IO::ByteContainerStream binaryOutput{&binary};
                ASSERT_EQ(serializer.Save(&input, binaryOutput, false), value.size() + 1);
                AZ::IO::MemoryStream binaryInput{binary.data(), binary.size()};
                AZStd::vector<char> text;
                AZ::IO::ByteContainerStream textOutput{&text};
                ASSERT_GT(serializer.DataToText(binaryInput, textOutput, false), 0);
                text.push_back('\0');
                AZStd::vector<AZStd::byte> decoded;
                AZ::IO::ByteContainerStream decodedOutput{&decoded};
                ASSERT_EQ(serializer.TextToData(text.data(), 0, decodedOutput, false), value.size() + 1);
                EXPECT_EQ(decoded, binary);
                AZ::IO::MemoryStream decodedInput{decoded.data(), decoded.size()};
                AZ::Symbol output;
                ASSERT_TRUE(serializer.Load(&output, decodedInput, 0, false));
                EXPECT_EQ(output, input);
            }
        }
    }

    TEST_F(SymbolSerializerTests, BinaryLoadPreservesDestinationWhenValueExceedsPolicy)
    {
        if constexpr (AZ::Internal::SymbolValueSizeLimit != 0)
        {
            const AZStd::string value(AZ::Internal::SymbolValueSizeLimit + 1, 'p');
            const AZ::Symbol original{"BinaryPolicyOriginal"};
            AZ::Symbol output = original;
            ReportedLengthStream stream{value.size() + 1};
            AZ::SymbolSerializer serializer;
            EXPECT_FALSE(serializer.Load(&output, stream, 0, false));
            EXPECT_FALSE(stream.m_readCalled);
            EXPECT_EQ(output, original);
            EXPECT_FALSE(AZ::Symbol::Find(value));
        }
    }

    TEST_F(SymbolSerializerTests, TextEncodingIsCanonicalForEveryXmlUnsafeValue)
    {
        AZ::SymbolSerializer serializer;
        const AZStd::string value = MakeXmlUnsafeSymbolValue();
        const AZ::Symbol symbol{value};

        AZStd::vector<AZStd::byte> binary;
        AZ::IO::ByteContainerStream binaryOutput(&binary);
        ASSERT_EQ(serializer.Save(&symbol, binaryOutput, false), value.size() + 1);

        AZ::IO::MemoryStream binaryInput(binary.data(), binary.size());
        AZStd::vector<char> text;
        AZ::IO::ByteContainerStream textOutput(&text);
        const size_t encodedSize = serializer.DataToText(binaryInput, textOutput, false);
        const AZStd::string expected = MakeCanonicalXmlSafeText();

        EXPECT_EQ(encodedSize, expected.size());
        const AZStd::string_view encodedText{text.data(), text.size()};
        EXPECT_EQ(encodedText, expected);
    }

    TEST_F(SymbolSerializerTests, TextDecodingAcceptsLowercaseAndRedundantEscapesAndIsOnePass)
    {
        AZ::SymbolSerializer serializer;
        constexpr char EncodedValue[] = "%2f%41%25%01%ef%bf%be%EF%BF%BF";

        AZStd::vector<AZStd::byte> binary;
        AZ::IO::ByteContainerStream binaryOutput(&binary);
        ASSERT_NE(serializer.TextToData(EncodedValue, 0, binaryOutput, false), 0);

        AZStd::string expected{"/A%"};
        expected.push_back('\x01');
        expected.append("\xEF\xBF\xBE", 3);
        expected.append("\xEF\xBF\xBF", 3);

        AZ::Symbol decoded;
        AZ::IO::MemoryStream binaryInput(binary.data(), binary.size());
        ASSERT_TRUE(serializer.Load(&decoded, binaryInput, 0, false));
        EXPECT_EQ(decoded.GetStringView(), expected);

        AZStd::vector<AZStd::byte> onePassBinary;
        AZ::IO::ByteContainerStream onePassOutput(&onePassBinary);
        ASSERT_EQ(serializer.TextToData("%2525", 0, onePassOutput, false), 4);

        AZ::Symbol onePassDecoded;
        AZ::IO::MemoryStream onePassInput(onePassBinary.data(), onePassBinary.size());
        ASSERT_TRUE(serializer.Load(&onePassDecoded, onePassInput, 0, false));
        EXPECT_EQ(onePassDecoded.GetStringView(), "%25");

        AZ::IO::MemoryStream reencodeInput(onePassBinary.data(), onePassBinary.size());
        AZStd::vector<char> reencoded;
        AZ::IO::ByteContainerStream reencodeOutput(&reencoded);
        ASSERT_EQ(serializer.DataToText(reencodeInput, reencodeOutput, false), 5);
        const AZStd::string_view reencodedText{reencoded.data(), reencoded.size()};
        EXPECT_EQ(reencodedText, "%2525");
    }

    TEST_F(SymbolSerializerTests, TextCodecRoundTripsLongValues)
    {
        AZ::SymbolSerializer serializer;
        const AZStd::string longValue(32768, '%');
        const AZ::Symbol longSymbol{longValue};

        AZStd::vector<AZStd::byte> binary;
        AZ::IO::ByteContainerStream binaryOutput(&binary);
        ASSERT_EQ(serializer.Save(&longSymbol, binaryOutput, false), longValue.size() + 1);

        AZ::IO::MemoryStream binaryInput(binary.data(), binary.size());
        AZStd::vector<char> encoded;
        AZ::IO::ByteContainerStream textOutput(&encoded);
        constexpr size_t EncodedTextSize = 32768 * 3;
        ASSERT_EQ(serializer.DataToText(binaryInput, textOutput, false), EncodedTextSize);
        ASSERT_EQ(encoded.size(), EncodedTextSize);
        for (size_t index = 0; index < encoded.size(); index += 3)
        {
            EXPECT_EQ(encoded[index], '%');
            EXPECT_EQ(encoded[index + 1], '2');
            EXPECT_EQ(encoded[index + 2], '5');
        }

        encoded.push_back('\0');
        AZStd::vector<AZStd::byte> decodedBinary;
        AZ::IO::ByteContainerStream decodedOutput(&decodedBinary);
        EXPECT_EQ(serializer.TextToData(encoded.data(), 0, decodedOutput, false), longValue.size() + 1);

        AZ::Symbol decoded;
        AZ::IO::MemoryStream decodedInput(decodedBinary.data(), decodedBinary.size());
        ASSERT_TRUE(serializer.Load(&decoded, decodedInput, 0, false));
        EXPECT_EQ(decoded, longSymbol);

        AZStd::string invalidEncoded(EncodedTextSize + 1, 'e');
        invalidEncoded.append("%GG");
        AZStd::vector<AZStd::byte> invalidEncodedOutput;
        AZ::IO::ByteContainerStream invalidEncodedStream(&invalidEncodedOutput);
        EXPECT_EQ(serializer.TextToData(invalidEncoded.c_str(), 0, invalidEncodedStream, false), 0);
        EXPECT_EQ(invalidEncodedStream.GetCurPos(), 0);

        AZStd::string invalidDecoded(65536 + 1, 'd');
        invalidDecoded.append("%00");
        AZStd::vector<AZStd::byte> invalidDecodedOutput;
        AZ::IO::ByteContainerStream invalidDecodedStream(&invalidDecodedOutput);
        EXPECT_EQ(serializer.TextToData(invalidDecoded.c_str(), 0, invalidDecodedStream, false), 0);
        EXPECT_EQ(invalidDecodedStream.GetCurPos(), 0);
    }

    TEST_F(SymbolSerializerTests, LongTextEncodesWholeUtf8SequencesAcrossBlockBoundaries)
    {
        AZ::SymbolSerializer serializer;
        constexpr AZStd::pair<AZStd::string_view, AZStd::string_view> sequences[] = {
            {"\xC3\xA9", "\xC3\xA9"},
            {"\xE2\x82\xAC", "\xE2\x82\xAC"},
            {"\xEF\xBF\xBF", "%EF%BF%BF"},
            {"\xF0\x9F\x99\x82", "\xF0\x9F\x99\x82"},
        };
        for (const auto& [sequence, encoded] : sequences)
        {
            for (const size_t boundary : {1024, 2048})
            {
                for (size_t offset = 0; offset <= sequence.size(); ++offset)
                {
                    AZStd::string binary(boundary - offset, 'x');
                    AZStd::string expected = binary;
                    binary.append(sequence).append("%\x01");
                    expected.append(encoded).append("%25%01");
                    AZ::IO::MemoryStream input(binary.c_str(), binary.size() + 1);
                    AZStd::string text;
                    AZ::IO::ByteContainerStream output(&text);
                    EXPECT_EQ(serializer.DataToText(input, output, false), expected.size());
                    EXPECT_EQ(text, expected);
                }
            }
        }
    }

    TEST_F(SymbolSerializerTests, LongTextValidatesThroughTheTerminatorBeforeWriting)
    {
        AZ::SymbolSerializer serializer;
        const AZStd::string value(2048, 'x');
        ShortReadStream shortInput(value.c_str(), value.size() + 1);
        AZ::IO::MemoryStream unterminated(value.data(), value.size());
        AZStd::string text;
        AZ::IO::ByteContainerStream output(&text);
        EXPECT_EQ(serializer.DataToText(shortInput, output, false), 0);
        EXPECT_EQ(serializer.DataToText(unterminated, output, false), 0);
        EXPECT_TRUE(text.empty());
    }

    TEST_F(SymbolSerializerTests, LongTextCanEncodeFromANonSeekableInput)
    {
        class NonSeekableInput final
            : public AZ::IO::MemoryStream
        {
        public:
            using MemoryStream::MemoryStream;

            bool CanSeek() const override
            {
                return false;
            }

            void Seek(
                AZ::IO::OffsetType,
                SeekMode) override
            {
                ADD_FAILURE();
            }
        };

        AZ::SymbolSerializer serializer;
        AZStd::string value(2048, 'x');
        value.append("%\x01");
        NonSeekableInput input(value.c_str(), value.size() + 1);
        AZStd::string text;
        AZ::IO::ByteContainerStream output(&text);
        const AZStd::string expected = AZStd::string(2048, 'x') + "%25%01";
        EXPECT_EQ(serializer.DataToText(input, output, false), expected.size());
        EXPECT_EQ(text, expected);
    }

    TEST_F(SymbolSerializerTests, TextCodecRejectsMalformedInputBeforeWriting)
    {
        AZ::SymbolSerializer serializer;

        AZStd::vector nullOutput{AZStd::byte{0xA5}, AZStd::byte{0x5A}};
        AZ::IO::ByteContainerStream nullOutputStream(&nullOutput);
        EXPECT_EQ(serializer.TextToData(nullptr, 0, nullOutputStream, false), 0);
        EXPECT_EQ(nullOutputStream.GetCurPos(), 0);

        AZStd::vector<AZStd::string> invalidValues{
            "%",
            "%0",
            "%GG",
            "%00",
            "%C0%AF",
            "%ED%A0%80",
            AZStd::string(1024, 'v') + "%",
            AZStd::string(1024, 'v') + "%0",
            AZStd::string(1024, 'v') + "%GG",
            AZStd::string(1024, 'v') + "%C0%AF",
        };
        AZStd::string malformedUtf8;
        malformedUtf8.push_back(static_cast<char>(0xC0));
        malformedUtf8.push_back(static_cast<char>(0xAF));
        invalidValues.push_back(malformedUtf8);

        for (const AZStd::string& invalidValue : invalidValues)
        {
            AZStd::vector output{AZStd::byte{0xA5}, AZStd::byte{0x5A}};
            AZ::IO::ByteContainerStream outputStream(&output);
            EXPECT_EQ(serializer.TextToData(invalidValue.c_str(), 0, outputStream, false), 0);
            EXPECT_EQ(outputStream.GetCurPos(), 0);
            ASSERT_EQ(output.size(), 2);
            EXPECT_EQ(output[0], AZStd::byte{0xA5});
            EXPECT_EQ(output[1], AZStd::byte{0x5A});
        }

        for (const AZStd::vector<AZStd::byte>& invalidValue : MakeInvalidBinaryValues())
        {
            AZ::IO::MemoryStream inputStream(invalidValue.data(), invalidValue.size());
            AZStd::vector output{'x'};
            AZ::IO::ByteContainerStream outputStream(&output);
            EXPECT_EQ(serializer.DataToText(inputStream, outputStream, false), 0);
            EXPECT_EQ(outputStream.GetCurPos(), 0);
            ASSERT_EQ(output.size(), 1);
            EXPECT_EQ(output.front(), 'x');
        }
    }

    TEST_F(SymbolSerializerTests, ShortWritesReturnFailureAfterLeavingBoundedPartialOutput)
    {
        AZ::SymbolSerializer serializer;
        const AZ::Symbol symbol{AZStd::string_view{"ShortWrite"}};

        AZStd::array<char, 5> shortBinaryBuffer{};
        AZ::IO::MemoryStream shortBinaryOutput(shortBinaryBuffer.data(), shortBinaryBuffer.size(), 0);
        EXPECT_EQ(serializer.Save(&symbol, shortBinaryOutput, false), 0);
        EXPECT_EQ(shortBinaryOutput.GetCurPos(), shortBinaryBuffer.size());
        const AZStd::string_view shortBinaryPrefix{shortBinaryBuffer.data(), shortBinaryBuffer.size()};
        EXPECT_EQ(shortBinaryPrefix, "Short");

        constexpr AZStd::array validBinary{AZStd::byte{'a'}, AZStd::byte{0}};
        AZ::IO::MemoryStream shortTextInput(validBinary.data(), validBinary.size());
        shortTextInput.Seek(1, AZ::IO::GenericStream::ST_SEEK_BEGIN);
        AZStd::array<char, 4> untouchedText{};
        AZ::IO::MemoryStream untouchedTextOutput(untouchedText.data(), untouchedText.size(), 0);
        EXPECT_EQ(serializer.DataToText(shortTextInput, untouchedTextOutput, false), 0);
        EXPECT_EQ(untouchedTextOutput.GetCurPos(), 0);

        AZStd::vector longBinary(1800, AZStd::byte{'x'});
        longBinary.back() = AZStd::byte{0};
        AZ::IO::MemoryStream longBinaryInput(longBinary.data(), longBinary.size());
        AZStd::array<char, 10> shortTextBuffer{};
        AZ::IO::MemoryStream shortTextOutput(shortTextBuffer.data(), shortTextBuffer.size(), 0);
        EXPECT_EQ(serializer.DataToText(longBinaryInput, shortTextOutput, false), 0);
        EXPECT_EQ(shortTextOutput.GetCurPos(), shortTextBuffer.size());
        const AZStd::string_view shortTextPrefix{shortTextBuffer.data(), shortTextBuffer.size()};
        EXPECT_EQ(shortTextPrefix, "xxxxxxxxxx");

        AZStd::array<char, 4> shortDecodedBuffer{};
        AZ::IO::MemoryStream shortDecodedOutput(shortDecodedBuffer.data(), shortDecodedBuffer.size(), 0);
        EXPECT_EQ(serializer.TextToData("four", 0, shortDecodedOutput, false), 0);
        EXPECT_EQ(shortDecodedOutput.GetCurPos(), shortDecodedBuffer.size());
        const AZStd::string_view shortDecodedPrefix{shortDecodedBuffer.data(), shortDecodedBuffer.size()};
        EXPECT_EQ(shortDecodedPrefix, "four");
    }

    TEST_F(SymbolSerializerTests, EmptyTextRepresentationRoundTripsThroughBinaryFormat)
    {
        AZ::SymbolSerializer serializer;
        const AZ::Symbol empty;

        AZStd::vector<AZStd::byte> binary;
        AZ::IO::ByteContainerStream binaryOutput(&binary);
        ASSERT_EQ(serializer.Save(&empty, binaryOutput, false), 1);

        AZ::IO::MemoryStream binaryInput(binary.data(), binary.size());
        AZStd::vector<char> text;
        AZ::IO::ByteContainerStream textOutput(&text);
        EXPECT_EQ(serializer.DataToText(binaryInput, textOutput, false), 0);
        EXPECT_TRUE(text.empty());

        AZStd::vector<AZStd::byte> decodedBinary;
        AZ::IO::ByteContainerStream decodedOutput(&decodedBinary);
        EXPECT_EQ(serializer.TextToData("", 0, decodedOutput, false), 1);
        ASSERT_EQ(decodedBinary.size(), 1);
        EXPECT_EQ(decodedBinary.front(), AZStd::byte{0});
    }

    TEST_F(SymbolSerializerTests, EmptySymbolRoundTripsThroughXmlObjectStream)
    {
        AZ::SerializeContext serializeContext;
        AZ::Symbol::Reflect(&serializeContext);
        const AZ::Symbol input;

        AZStd::vector<char> buffer;
        AZ::IO::ByteContainerStream outputStream(&buffer);
        ASSERT_TRUE(AZ::Utils::SaveObjectToStream(outputStream, AZ::ObjectStream::ST_XML, &input, &serializeContext));

        AZ::Symbol output{AZStd::string_view{"ExistingXmlSymbol"}};
        AZ::IO::MemoryStream inputStream(buffer.data(), buffer.size());
        EXPECT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(inputStream, output, &serializeContext));
        EXPECT_TRUE(output.IsEmpty());
    }

    TEST_F(SymbolSerializerTests, XmlObjectStreamRejectsEmbeddedNulCharacterReferencesWithoutAssignment)
    {
        AZ::SerializeContext serializeContext;
        AZ::Symbol::Reflect(&serializeContext);
        const AZ::Symbol input{AZStd::string_view{"good"}};
        AZStd::vector<char> buffer;
        AZ::IO::ByteContainerStream outputStream(&buffer);
        ASSERT_TRUE(AZ::Utils::SaveObjectToStream(outputStream, AZ::ObjectStream::ST_XML, &input, &serializeContext));

        const AZStd::string validXml(buffer.begin(), buffer.end());
        const size_t valuePosition = validXml.find("value=\"good\"");
        ASSERT_NE(valuePosition, AZStd::string::npos);
        AZ::ObjectStream::FilterDescriptor strictFilter;
        strictFilter.m_flags = AZ::ObjectStream::FILTERFLAG_STRICT;

        for (const char* invalidValue : {"good&#0;evil", "good&#x0;evil"})
        {
            AZStd::string invalidXml = validXml;
            invalidXml.replace(valuePosition + 7, 4, invalidValue);
            AZ::Symbol output{AZStd::string_view{"unchanged"}};
            AZ::IO::MemoryStream inputStream(invalidXml.data(), invalidXml.size());
            AZ_TEST_START_TRACE_SUPPRESSION;
            EXPECT_FALSE(AZ::Utils::LoadObjectFromStreamInPlace(inputStream, output, &serializeContext, strictFilter));
            AZ_TEST_STOP_TRACE_SUPPRESSION(1);
            EXPECT_EQ(output.GetStringView(), "unchanged");
        }
    }

    TEST_F(SymbolSerializerTests, ObjectStreamFormatsRoundTripCanonicalTextCodec)
    {
        AZ::SerializeContext serializeContext;
        AZ::Symbol::Reflect(&serializeContext);
        AZStd::string value(16384, 's');
        value.append(MakeXmlUnsafeSymbolValue());
        const AZ::Symbol input{value};

        constexpr AZ::ObjectStream::StreamType StreamTypes[] = {
            AZ::ObjectStream::ST_BINARY,
            AZ::ObjectStream::ST_XML,
            AZ::ObjectStream::ST_JSON,
        };
        for (const AZ::ObjectStream::StreamType streamType : StreamTypes)
        {
            AZStd::vector<char> buffer;
            AZ::IO::ByteContainerStream outputStream(&buffer);
            ASSERT_TRUE(AZ::Utils::SaveObjectToStream(outputStream, streamType, &input, &serializeContext));

            if (streamType != AZ::ObjectStream::ST_BINARY)
            {
                const AZStd::string serialized(buffer.begin(), buffer.end());
                EXPECT_NE(serialized.find("%25"), AZStd::string::npos);
                EXPECT_NE(serialized.find("%01"), AZStd::string::npos);
                EXPECT_NE(serialized.find("%09"), AZStd::string::npos);
                EXPECT_NE(serialized.find("%0A"), AZStd::string::npos);
                EXPECT_NE(serialized.find("%0D"), AZStd::string::npos);
                EXPECT_NE(serialized.find("%EF%BF%BE"), AZStd::string::npos);
                EXPECT_NE(serialized.find("%EF%BF%BF"), AZStd::string::npos);
                EXPECT_EQ(serialized.find('\x01'), AZStd::string::npos);
                EXPECT_EQ(serialized.find("\xEF\xBF\xBE"), AZStd::string::npos);
                EXPECT_EQ(serialized.find("\xEF\xBF\xBF"), AZStd::string::npos);
            }

            AZ::Symbol output;
            AZ::IO::MemoryStream inputStream(buffer.data(), buffer.size());
            EXPECT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(inputStream, output, &serializeContext));
            EXPECT_EQ(output, input);
        }
    }

    TEST_F(SymbolSerializerTests, ReflectedVectorAndSiblingRoundTripInEveryObjectStreamFormat)
    {
        using Record = AZStd::pair<AZStd::vector<AZ::Symbol>, AZ::u32>;
        AZ::SerializeContext context;
        AZ::Symbol::Reflect(&context);
        context.RegisterGenericType<Record>();
        const Record input{{AZ::Symbol{"Render/Pass"}, AZ::Symbol{}, AZ::Symbol{"100%"}, AZ::Symbol{"Render/Pass"}}, 42};

        for (const auto format : {AZ::ObjectStream::ST_BINARY, AZ::ObjectStream::ST_XML, AZ::ObjectStream::ST_JSON})
        {
            AZStd::vector<char> buffer;
            AZ::IO::ByteContainerStream writer(&buffer);
            ASSERT_TRUE(AZ::Utils::SaveObjectToStream(writer, format, &input, &context));
            AZ::IO::MemoryStream reader(buffer.data(), buffer.size());
            Record output;
            ASSERT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(reader, output, &context));
            EXPECT_EQ(output, input);
        }
    }

    TEST_F(SymbolSerializerTests, VersionConverterCanRecoverFromMalformedSymbolText)
    {
        AZ::SerializeContext oldContext;
        AZ::Symbol::Reflect(&oldContext);
        oldContext.Class<SymbolFieldRecord>()->Field("Symbol", &SymbolFieldRecord::m_symbol);

        auto converter = [](AZ::SerializeContext& context, AZ::SerializeContext::DataElementNode& record)
        {
            AZ::SerializeContext::DataElementNode& field = record.GetSubElement(0);
            AZ::Symbol value;
            if (!field.GetData(value))
            {
                return field.SetData(context, "fallback"_sym);
            }
            return true;
        };

        AZ::SerializeContext newContext;
        AZ::Symbol::Reflect(&newContext);
        newContext.Class<SymbolFieldRecord>()
            ->Version(1, converter)
            ->Field("Symbol", &SymbolFieldRecord::m_symbol);

        const SymbolFieldRecord input{"SymbolMarker"_sym};
        for (const AZ::ObjectStream::StreamType format : {AZ::ObjectStream::ST_XML, AZ::ObjectStream::ST_JSON})
        {
            AZStd::string document;
            AZ::IO::ByteContainerStream writer(&document);
            ASSERT_TRUE(AZ::Utils::SaveObjectToStream(writer, format, &input, &oldContext));
            const size_t offset = document.find(input.m_symbol.GetStringView());
            ASSERT_NE(offset, AZStd::string::npos);
            document.replace(offset, input.m_symbol.GetStringView().size(), "%GG");

            AZ::IO::MemoryStream reader(document.data(), document.size());
            SymbolFieldRecord output;
            ASSERT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(reader, output, &newContext));
            EXPECT_EQ(output.m_symbol, "fallback"_sym);
        }
    }

    TEST_F(SymbolSerializerTests, RejectedFieldPreservesItsValueAndReadyCallbackObservesLoadedSibling)
    {
        AZ::SerializeContext context;
        AZ::Symbol::Reflect(&context);
        context.Class<SymbolFieldRecord>()
            ->Field("Symbol", &SymbolFieldRecord::m_symbol)
            ->Field("Sibling", &SymbolFieldRecord::m_sibling);
        const SymbolFieldRecord input{AZ::Symbol{"SymbolFieldMarker"}, 42};

        for (const auto format : {AZ::ObjectStream::ST_BINARY, AZ::ObjectStream::ST_XML, AZ::ObjectStream::ST_JSON})
        {
            AZStd::string bytes;
            AZ::IO::ByteContainerStream writer(&bytes);
            ASSERT_TRUE(AZ::Utils::SaveObjectToStream(writer, format, &input, &context));
            const size_t index = bytes.find(input.m_symbol.GetStringView());
            ASSERT_NE(index, AZStd::string::npos);
            if (format == AZ::ObjectStream::ST_BINARY)
            {
                bytes[index] = static_cast<char>(0xff);
            }
            else
            {
                bytes[index] = '%';
            }

            for (const bool strict : {false, true})
            {
                SCOPED_TRACE(::testing::Message() << "format=" << format << " strict=" << strict);
                AZ::ObjectStream::FilterDescriptor filter;
                if (strict)
                {
                    filter.m_flags = AZ::ObjectStream::FILTERFLAG_STRICT;
                }
                SymbolFieldRecord output{AZ::Symbol{"original"}, 7};
                auto place = [&](void** address, const AZ::SerializeContext::ClassData**, const AZ::Uuid&, AZ::SerializeContext*)
                {
                    if (address)
                    {
                        *address = &output;
                    }
                };
                size_t readyCount = 0;
                auto ready = [&](void* address, const AZ::Uuid&, AZ::SerializeContext*)
                {
                    ++readyCount;
                    EXPECT_EQ(address, &output);
                    EXPECT_EQ(output.m_symbol.GetStringView(), "original");
                    EXPECT_EQ(output.m_sibling, input.m_sibling);
                };
                AZ::IO::MemoryStream reader(bytes.data(), bytes.size());
                AZ_TEST_START_TRACE_SUPPRESSION;
                EXPECT_EQ(AZ::ObjectStream::LoadBlocking(&reader, context, ready, filter, place), !strict);
                AZ_TEST_STOP_TRACE_SUPPRESSION(1);
                EXPECT_EQ(readyCount, 1);
            }
        }
    }

    TEST_F(SymbolSerializerTests, TextObjectStreamsRejectShortReadsWithoutAssignment)
    {
        AZ::SerializeContext serializeContext;
        AZ::Symbol::Reflect(&serializeContext);
        const AZ::Symbol input{AZStd::string_view{"ShortReadInput"}};

        constexpr AZ::ObjectStream::StreamType StreamTypes[] = {
            AZ::ObjectStream::ST_XML,
            AZ::ObjectStream::ST_JSON,
        };
        for (const AZ::ObjectStream::StreamType streamType : StreamTypes)
        {
            AZStd::vector<char> buffer;
            AZ::IO::ByteContainerStream outputStream(&buffer);
            ASSERT_TRUE(AZ::Utils::SaveObjectToStream(outputStream, streamType, &input, &serializeContext));

            AZ::Symbol output{AZStd::string_view{"UnchangedShortReadSymbol"}};
            ShortReadStream inputStream(buffer.data(), buffer.size());
            AZ_TEST_START_TRACE_SUPPRESSION;
            EXPECT_FALSE(AZ::Utils::LoadObjectFromStreamInPlace(inputStream, output, &serializeContext));
            AZ_TEST_STOP_TRACE_SUPPRESSION(1);
            EXPECT_EQ(output.GetStringView(), "UnchangedShortReadSymbol");
        }
    }
} // namespace UnitTest
