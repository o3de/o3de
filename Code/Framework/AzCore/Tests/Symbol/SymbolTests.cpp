/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/IO/ByteContainerStream.h>
#include <AzCore/IO/GenericStreams.h>
#include <AzCore/Math/MathUtils.h>
#include <AzCore/Memory/AllocatorManager.h>
#include <AzCore/RTTI/BehaviorContext.h>
#include <AzCore/Script/ScriptContext.h>
#include <AzCore/Serialization/ObjectStream.h>
#include <AzCore/Serialization/Utils.h>
#include <AzCore/std/algorithm.h>
#include <AzCore/std/base.h>
#include <AzCore/std/containers/array.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/std/containers/vector.h>
#include <AzCore/std/createdestroy.h>
#include <AzCore/std/limits.h>
#include <AzCore/std/parallel/thread.h>
#include <AzCore/std/ranges/ranges_algorithm.h>
#include <AzCore/std/sort.h>
#include <AzCore/std/string/string.h>
#include <AzCore/std/typetraits/is_convertible.h>
#include <AzCore/std/typetraits/is_destructible.h>
#include <AzCore/std/typetraits/is_same.h>
#include <AzCore/std/typetraits/is_trivially_copyable.h>
#include <AzCore/Symbol/Internal/SymbolAllocator.h>
#include <AzCore/Symbol/Internal/SymbolGroup.h>
#include <AzCore/Symbol/Internal/SymbolSerializerBuffer.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>
#include <AzCore/Symbol/Internal/SymbolTable.h>
#include <AzCore/Symbol/Symbol.h>
#include <AzCore/Symbol/SymbolSerializer.h>
#include <AzCore/UnitTest/TestTypes.h>

#include <Tests/Symbol/SymbolTableAccess.h>
#include <Tests/Symbol/SymbolTestSupport.h>

#include <barrier>
#include <type_traits>

namespace UnitTest
{
    namespace
    {
        template<class T>
        concept HasPublicMaxStringSize = requires { T::MaxStringSize; };

        void* FailSymbolAllocation(
            size_t,
            size_t)
        {
            return nullptr;
        }

        void* UnexpectedSymbolAllocation(
            const size_t size,
            size_t)
        {
            ADD_FAILURE() << "Unexpected allocation of " << size << " bytes";
            return nullptr;
        }

        AZStd::string MakeUnusedSymbolValue()
        {
            static unsigned int sequence = 0;
            return AZStd::string::format("SymbolTests_Unused_%u", ++sequence);
        }
    } // namespace

    class SymbolTests
        : public LeakDetectionFixture
    {
    };

    TEST_F(SymbolTests, TraitsArePointerSizedAndTrivial)
    {
        static_assert(!HasPublicMaxStringSize<AZ::Symbol>);
        static_assert(AZ::Symbol::IsValid(""));
        static_assert(AZ::Symbol::IsValid("a"));
        static_assert(sizeof(AZ::Symbol) == sizeof(void*));
        static_assert(std::is_standard_layout_v<AZ::Symbol>);
        static_assert(AZStd::is_trivially_copyable_v<AZ::Symbol>);
        static_assert(AZStd::is_trivially_destructible_v<AZ::Symbol>);
        static_assert(!AZStd::is_convertible_v<AZStd::string_view, AZ::Symbol>);
        static_assert(!AZStd::is_convertible_v<AZ::Symbol, AZStd::string_view>);
        SUCCEED();
    }

    TEST_F(SymbolTests, SortsSymbolsByUtf8Spelling)
    {
        const AZ::Symbol accent{"\xC3\xA9"};
        const AZ::Symbol lower{"base"};
        const AZ::Symbol prefix{"Base"};
        const AZ::Symbol longer{"BaseColor"};
        const AZ::Symbol duplicate{"Base"};
        const AZ::Symbol empty;

        EXPECT_EQ(prefix <=> duplicate, std::strong_ordering::equal);
        EXPECT_EQ(empty <=> empty, std::strong_ordering::equal);
        EXPECT_EQ(longer <=> prefix, std::strong_ordering::greater);
        EXPECT_EQ(lower <=> accent, std::strong_ordering::less);

        AZStd::array symbols{accent, lower, longer, duplicate, empty, prefix};
        std::ranges::sort(symbols);
        const AZStd::array expected{empty, prefix, duplicate, longer, lower, accent};
        EXPECT_EQ(symbols, expected);
    }

    TEST_F(SymbolTests, BehaviorContextExposesDefaultAndStringViewConstructors)
    {
        AZ::BehaviorContext behaviorContext;
        AZ::Symbol::Reflect(&behaviorContext);
        const auto classIterator = behaviorContext.m_typeToClassMap.find(azrtti_typeid<AZ::Symbol>());
        ASSERT_NE(classIterator, behaviorContext.m_typeToClassMap.end());
        const AZ::BehaviorClass* behaviorClass = classIterator->second;
        ASSERT_NE(behaviorClass, nullptr);
        ASSERT_EQ(behaviorClass->m_constructors.size(), 2);

        bool foundDefaultConstructor = false;
        const AZ::BehaviorMethod* stringViewConstructor = nullptr;
        for (const AZ::BehaviorMethod* constructor : behaviorClass->m_constructors)
        {
            if (constructor->GetNumArguments() == 1)
            {
                foundDefaultConstructor = true;
            }
            if (constructor->GetNumArguments() == 2
                && constructor->GetArgument(1)->m_typeId == azrtti_typeid<AZStd::string_view>())
            {
                stringViewConstructor = constructor;
            }
        }

        EXPECT_TRUE(foundDefaultConstructor);
        ASSERT_NE(stringViewConstructor, nullptr);

        AZ::Symbol symbol;
        constexpr AZStd::string_view validValue{"ReflectedSymbol"};
        ASSERT_TRUE(stringViewConstructor->Invoke(&symbol, validValue));
        EXPECT_EQ(symbol.GetStringView(), validValue);

        constexpr AZStd::string_view embeddedNull{"a\0b", 3};
        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_TRUE(stringViewConstructor->Invoke(&symbol, embeddedNull));
        AZ_TEST_STOP_TRACE_SUPPRESSION(1);
        EXPECT_TRUE(symbol.IsEmpty());

        if constexpr (AZ::Internal::SymbolValueSizeLimit != 0)
        {
            const AZStd::string overLimit(AZ::Internal::SymbolValueSizeLimit + 1, 'a');
            AZ_TEST_START_TRACE_SUPPRESSION;
            EXPECT_TRUE(stringViewConstructor->Invoke(&symbol, AZStd::string_view{overLimit}));
            AZ_TEST_STOP_TRACE_SUPPRESSION(1);
            EXPECT_TRUE(symbol.IsEmpty());
        }
    }

    TEST_F(SymbolTests, LuaConstructsAndComparesSymbolsByValue)
    {
        AZ::BehaviorContext behavior;
        AZ::Symbol::Reflect(&behavior);
        AZ::ScriptContext script;
        script.BindTo(&behavior);

        EXPECT_TRUE(
            script.Execute(R"(
            local name = Symbol("material.roughness")
            assert(name == Symbol("material." .. "roughness"))
            assert(name:ToString() == "material.roughness")
            assert(Symbol():IsEmpty())
        )"));
    }

    TEST_F(SymbolTests, EmptySymbolHasStableNullState)
    {
        const AZ::Symbol symbol;

        EXPECT_TRUE(symbol.IsEmpty());
        const AZStd::string_view view = symbol.GetStringView();
        EXPECT_TRUE(view.empty());
        ASSERT_NE(view.data(), nullptr);
        EXPECT_EQ(AZStd::string::format("[" AZ_STRING_FORMAT "]", AZ_STRING_ARG(view)), "[]");
        EXPECT_STREQ(symbol.GetCStr(), "");
    }

    TEST_F(SymbolTests, EmptyValueHasIdenticalConstructionAndOptionalSemantics)
    {
        const AZ::Symbol defaultValue;
        const AZ::Symbol constructed{AZStd::string_view{}};
        const AZStd::optional<AZ::Symbol> tried = AZ::Symbol::TryCreate({});
        const AZStd::optional<AZ::Symbol> found = AZ::Symbol::Find({});

        ASSERT_TRUE(tried.has_value());
        ASSERT_TRUE(found.has_value());
        EXPECT_EQ(defaultValue, constructed);
        EXPECT_EQ(defaultValue, *tried);
        EXPECT_EQ(defaultValue, *found);
    }

    TEST_F(SymbolTests, TryCreateMatchesConstructorAndFindDoesNotAdmit)
    {
        const AZStd::string unknownValue = MakeUnusedSymbolValue();
        EXPECT_FALSE(AZ::Symbol::Find(unknownValue).has_value());
        EXPECT_FALSE(AZ::Symbol::Find(unknownValue).has_value());

        const AZStd::optional<AZ::Symbol> tried = AZ::Symbol::TryCreate(unknownValue);
        ASSERT_TRUE(tried.has_value());
        const AZ::Symbol constructed{unknownValue};
        const AZStd::optional<AZ::Symbol> found = AZ::Symbol::Find(unknownValue);

        ASSERT_TRUE(found.has_value());
        EXPECT_EQ(*tried, constructed);
        EXPECT_EQ(*tried, *found);
    }

    TEST_F(SymbolTests, TryCreateRejectsInvalidValuesWithoutProducingAnEmptySymbol)
    {
        constexpr char nullAtStart[] = {'\0', 'a'};
        constexpr char nullInMiddle[] = {'a', '\0', 'b'};
        constexpr char nullAtEnd[] = {'a', '\0'};
        constexpr char overlong[] = {static_cast<char>(0xC0), static_cast<char>(0x80)};
        constexpr char surrogate[] = {static_cast<char>(0xED), static_cast<char>(0xA0), static_cast<char>(0x80)};
        constexpr char aboveUnicode[] = {
            static_cast<char>(0xF4),
            static_cast<char>(0x90),
            static_cast<char>(0x80),
            static_cast<char>(0x80),
        };

        EXPECT_FALSE(AZ::Symbol::TryCreate(AZStd::string_view{nullAtStart, sizeof(nullAtStart)}).has_value());
        EXPECT_FALSE(AZ::Symbol::TryCreate(AZStd::string_view{nullInMiddle, sizeof(nullInMiddle)}).has_value());
        EXPECT_FALSE(AZ::Symbol::TryCreate(AZStd::string_view{nullAtEnd, sizeof(nullAtEnd)}).has_value());
        EXPECT_FALSE(AZ::Symbol::TryCreate(AZStd::string_view{overlong, sizeof(overlong)}).has_value());
        EXPECT_FALSE(AZ::Symbol::TryCreate(AZStd::string_view{surrogate, sizeof(surrogate)}).has_value());
        EXPECT_FALSE(AZ::Symbol::TryCreate(AZStd::string_view{aboveUnicode, sizeof(aboveUnicode)}).has_value());
        EXPECT_FALSE(AZ::Symbol::Find(AZStd::string_view{overlong, sizeof(overlong)}).has_value());
    }

    TEST_F(SymbolTests, ValidationClassifiesEverySingleByteAndAsciiBoundary)
    {
        static_assert(AZ::Symbol::IsValid("\x01\x7F"));
        static_assert(!AZ::Symbol::IsValid(AZStd::string_view{"\0", 1}));

        for (AZ::u32 value = 0; value <= 0xFF; ++value)
        {
            const bool expected = value >= 0x01 && value <= 0x7F;
            const AZStd::array text{'a', static_cast<char>(value), 'z'};
            EXPECT_EQ(AZ::Symbol::IsValid(AZStd::string_view{text.data() + 1, 1}), expected) << value;
            EXPECT_EQ(AZ::Symbol::IsValid(AZStd::string_view{text.data(), text.size()}), expected) << value;
        }
    }

    TEST_F(SymbolTests, ValidationHandlesUnalignedAsciiAndUtf8AcrossWordBoundaries)
    {
        static_assert(AZ::Symbol::IsValid("1234567\xE2\x82\xAC"));
        static_assert(!AZ::Symbol::IsValid(AZStd::string_view{"12345678\0", 9}));

        struct TestCase
        {
            AZStd::string_view m_suffix;
            bool m_valid;
        };
        constexpr TestCase cases[]{
            {"abcdefgh", true},
            {"\xE2\x82\xAC" "abcdefgh", true},
            {AZStd::string_view{"\0abcdefgh", 9}, false},
            {AZStd::string_view{"\0", 1}, false},
            {"\x80" "abcdefgh", false},
            {"\xE2\x82", false},
        };

        alignas(8) char storage[40]{};
        for (size_t startOffset = 0; startOffset < 8; ++startOffset)
        {
            char* value = storage + startOffset;
            for (size_t prefixSize = 0; prefixSize <= 16; ++prefixSize)
            {
                AZStd::fill_n(value, prefixSize, 'a');
                for (const TestCase& test : cases)
                {
                    test.m_suffix.copy(value + prefixSize, test.m_suffix.size());
                    EXPECT_EQ(AZ::Symbol::IsValid({value, prefixSize + test.m_suffix.size()}), test.m_valid)
                        << "start offset " << startOffset << ", ASCII prefix " << prefixSize
                        << ", suffix length " << test.m_suffix.size();
                }
            }
        }
    }

    TEST_F(SymbolTests, Utf8ValidationRejectsEveryMalformedSequenceCategory)
    {
        const AZStd::vector<AZStd::vector<char>> invalidValues{
            {static_cast<char>(0x80)},
            {static_cast<char>(0xBF)},
            {static_cast<char>(0xC0), static_cast<char>(0x80)},
            {static_cast<char>(0xC1), static_cast<char>(0xBF)},
            {static_cast<char>(0xC2)},
            {static_cast<char>(0xC2), 'a'},
            {static_cast<char>(0xE0), static_cast<char>(0x9F), static_cast<char>(0xBF)},
            {static_cast<char>(0xE0), static_cast<char>(0xA0)},
            {static_cast<char>(0xE1), 'a', static_cast<char>(0x80)},
            {static_cast<char>(0xE1), static_cast<char>(0x80), 'a'},
            {static_cast<char>(0xED), static_cast<char>(0xA0), static_cast<char>(0x80)},
            {static_cast<char>(0xF0), static_cast<char>(0x8F), static_cast<char>(0xBF), static_cast<char>(0xBF)},
            {static_cast<char>(0xF0), static_cast<char>(0x90), static_cast<char>(0x80)},
            {static_cast<char>(0xF1), 'a', static_cast<char>(0x80), static_cast<char>(0x80)},
            {static_cast<char>(0xF1), static_cast<char>(0x80), 'a', static_cast<char>(0x80)},
            {static_cast<char>(0xF1), static_cast<char>(0x80), static_cast<char>(0x80), 'a'},
            {static_cast<char>(0xF4), static_cast<char>(0x90), static_cast<char>(0x80), static_cast<char>(0x80)},
            {static_cast<char>(0xF5), static_cast<char>(0x80), static_cast<char>(0x80), static_cast<char>(0x80)},
            {static_cast<char>(0xFF)},
        };

        for (const AZStd::vector<char>& value : invalidValues)
        {
            const AZStd::string_view valueView{value.data(), value.size()};
            EXPECT_FALSE(AZ::Symbol::IsValid(valueView));
            EXPECT_FALSE(AZ::Symbol::TryCreate(valueView).has_value());
            EXPECT_FALSE(AZ::Symbol::Find(valueView).has_value());
        }
    }

    TEST_F(SymbolTests, ControlsAndUnicodeNoncharactersRemainValidSymbolValues)
    {
        constexpr char value[] = {
            '\x01',
            '\n',
            static_cast<char>(0xEF),
            static_cast<char>(0xBF),
            static_cast<char>(0xBE),
        };
        const AZStd::string_view valueView{value, sizeof(value)};

        EXPECT_TRUE(AZ::Symbol::IsValid(valueView));
        const AZStd::optional<AZ::Symbol> symbol = AZ::Symbol::TryCreate(valueView);
        ASSERT_TRUE(symbol.has_value());
        EXPECT_EQ(symbol->GetStringView(), valueView);
    }

    TEST_F(SymbolTests, XmlAndJsonObjectStreamsRoundTripXmlForbiddenCharacters)
    {
        constexpr char value[] = {'a', '\x01', 'b'};
        AZ::SerializeContext serializeContext;
        AZ::Symbol::Reflect(&serializeContext);
        const AZ::Symbol input{AZStd::string_view{value, sizeof(value)}};

        AZStd::vector<char> xmlBuffer;
        AZ::IO::ByteContainerStream xmlStream(&xmlBuffer);
        ASSERT_TRUE(AZ::Utils::SaveObjectToStream(xmlStream, AZ::ObjectStream::ST_XML, &input, &serializeContext));

        AZ::Symbol xmlOutput;
        AZ::IO::MemoryStream xmlInputStream(xmlBuffer.data(), xmlBuffer.size());
        EXPECT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(xmlInputStream, xmlOutput, &serializeContext));
        EXPECT_EQ(xmlOutput, input);

        AZStd::vector<char> jsonBuffer;
        AZ::IO::ByteContainerStream jsonOutputStream(&jsonBuffer);
        ASSERT_TRUE(AZ::Utils::SaveObjectToStream(jsonOutputStream, AZ::ObjectStream::ST_JSON, &input, &serializeContext));

        AZ::Symbol output;
        AZ::IO::MemoryStream jsonInputStream(jsonBuffer.data(), jsonBuffer.size());
        EXPECT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(jsonInputStream, output, &serializeContext));
        EXPECT_EQ(output, input);
    }

    TEST_F(SymbolTests, EqualValuesHaveCanonicalIdentity)
    {
        const AZ::Symbol first{AZStd::string_view{"CanonicalSymbol"}};
        const AZ::Symbol second{AZStd::string_view{"CanonicalSymbol"}};
        const AZ::Symbol literal = "CanonicalSymbol"_sym;

        EXPECT_EQ(first, second);
        EXPECT_EQ(first, literal);
        EXPECT_EQ(AZStd::hash<AZ::Symbol>{}(first), AZStd::hash<AZ::Symbol>{}(literal));
        EXPECT_EQ(first.GetStringView(), "CanonicalSymbol");
        EXPECT_STREQ(first.GetCStr(), "CanonicalSymbol");
    }

    TEST_F(SymbolTests, IdentityIsCaseSensitive)
    {
        const AZ::Symbol lower{AZStd::string_view{"player"}};
        const AZ::Symbol upper{AZStd::string_view{"Player"}};

        EXPECT_NE(lower, upper);
        EXPECT_TRUE(AZStd::equal_to<AZ::Symbol>{}(lower, lower));
        EXPECT_FALSE(AZStd::equal_to<AZ::Symbol>{}(lower, upper));
    }

    TEST_F(SymbolTests, UnorderedMapUsesDefaultHashAndEquality)
    {
        AZStd::unordered_map<AZ::Symbol, int> values;
        EXPECT_TRUE(values.emplace(AZ::Symbol{}, 0).second);
        EXPECT_TRUE(values.emplace(AZ::Symbol{"MapKey"}, 42).second);
        EXPECT_TRUE(values.emplace(AZ::Symbol{"mapkey"}, 99).second);
        EXPECT_FALSE(values.emplace("MapKey"_sym, 7).second);

        EXPECT_EQ(values.size(), 3);
        ASSERT_NE(values.find(AZ::Symbol{""}), values.end());
        ASSERT_NE(values.find("MapKey"_sym), values.end());
        ASSERT_NE(values.find(AZ::Symbol{"mapkey"}), values.end());
        EXPECT_EQ(values.at(AZ::Symbol{""}), 0);
        EXPECT_EQ(values.at("MapKey"_sym), 42);
        EXPECT_EQ(values.at(AZ::Symbol{"mapkey"}), 99);
        EXPECT_EQ(values.find(AZ::Symbol{"MissingMapKey"}), values.end());
    }

    TEST_F(SymbolTests, LiteralIsCanonicalAcrossTranslationUnits)
    {
        using namespace AZ::Literals;

        EXPECT_EQ("CrossTranslationUnitSymbol"_sym, GetCrossTranslationUnitSymbol());
    }

    TEST_F(SymbolTests, LongValuesAreCanonicalAndNullTerminated)
    {
        constexpr size_t Lengths[] = {0, 1, 1023, 1024, 1025, 32767, 32768, 32769, 65536, 1024 * 1024 + 1};
        for (const size_t length : Lengths)
        {
            SCOPED_TRACE(length);
            const AZStd::string value(length, 'm');
            ASSERT_TRUE(AZ::Symbol::IsValid(value));
            if (!AZ::Internal::IsSymbolValueSizeAllowed(length))
            {
                EXPECT_FALSE(AZ::Symbol::TryCreate(value));
                EXPECT_FALSE(AZ::Symbol::Find(value));
                continue;
            }
            const AZStd::optional<AZ::Symbol> tried = AZ::Symbol::TryCreate(value);
            ASSERT_TRUE(tried);
            const AZ::Symbol symbol{value};
            EXPECT_EQ(symbol, *tried);
            EXPECT_EQ(AZ::Symbol::Find(value), tried);
            EXPECT_EQ(symbol.GetStringView(), value);
            EXPECT_EQ(symbol.GetCStr()[length], '\0');
        }
    }

    TEST_F(SymbolTests, LongValuesStillRejectInvalidUtf8AndNulAtTheTail)
    {
        AZStd::string value(16384, 'v');
        value.append("\xF0\x9F\x99\x82", 4);
        ASSERT_TRUE(AZ::Symbol::TryCreate(value));
        value.pop_back();
        EXPECT_FALSE(AZ::Symbol::IsValid(value));
        EXPECT_FALSE(AZ::Symbol::TryCreate(value));
        EXPECT_FALSE(AZ::Symbol::Find(value));
        value.resize(16384);
        value.back() = '\0';
        EXPECT_FALSE(AZ::Symbol::IsValid(value));
        EXPECT_FALSE(AZ::Symbol::TryCreate(value));
    }

    TEST_F(SymbolTests, LongLiteralUsesTheSameCanonicalEntry)
    {
        constexpr auto literal = []() consteval
        {
            char value[2049]{};
            for (size_t index = 0; index < sizeof(value) - 1; ++index)
            {
                value[index] = 'L';
            }
            return AZ::Internal::SymbolLiteral{value};
        }();
        const AZ::Symbol symbol = AZ::Literals::operator""_sym<literal>();
        EXPECT_EQ(symbol.GetStringView().size(), 2048);
        EXPECT_EQ(symbol, AZ::Symbol{AZStd::string(2048, 'L')});
        EXPECT_EQ(symbol, AZ::Literals::operator""_sym<literal>());
    }

    TEST_F(SymbolTests, ValuePolicyRejectsNewStorageWithoutChangingTextValidity)
    {
        using EntrySize = decltype(AZ::Internal::SymbolEntry::m_size);
        static_assert(AZ::Internal::SymbolStorageLimit <= (AZStd::numeric_limits<EntrySize>::max)());
        static_assert(AZ::Internal::IsSymbolValueSizeAllowed(0));

        if constexpr (AZ::Internal::SymbolValueSizeLimit != 0)
        {
            const AZStd::string value(AZ::Internal::SymbolValueSizeLimit + 1, 'p');
            EXPECT_TRUE(AZ::Symbol::IsValid(value));
            EXPECT_FALSE(AZ::Symbol::TryCreate(value));

            AZ::Internal::SymbolAllocator allocator;
            AZ::Internal::SymbolTable table{allocator};
            EXPECT_EQ(table.TryIntern(value), nullptr);
            EXPECT_EQ(table.Intern(value), nullptr);
            EXPECT_EQ(table.Find(value), nullptr);
            EXPECT_EQ(table.GetStorageSize(), 0);

            const AZ::Symbol original{"PolicyRejectionPreservesDestination"};
            AZ::Symbol output = original;
            EXPECT_FALSE(AZ::Internal::TryCreateSymbol(output, value));
            EXPECT_EQ(output, original);
            EXPECT_FALSE(AZ::Internal::FindSymbol(output, value));
            EXPECT_EQ(output, original);

            const AZStd::string boundary(AZ::Internal::SymbolValueSizeLimit, 'p');
            EXPECT_TRUE(AZ::Symbol::TryCreate(boundary));
            EXPECT_DEATH((void)AZ::Symbol{value}, "configured limit");
            EXPECT_DEATH((void)AZ::Internal::CreateSymbolFromLiteral(value), "configured limit");
        }
        else
        {
            static_assert(
                AZ::Internal::SymbolValueSizeLimit != 0
                || AZ::Internal::IsSymbolValueSizeAllowed((AZStd::numeric_limits<size_t>::max)()));
            const AZStd::string value(1024 * 1024 + 1, 'p');
            const auto symbol = AZ::Symbol::TryCreate(value);
            ASSERT_TRUE(symbol);
            EXPECT_EQ(symbol->GetStringView(), value);
        }
    }

    TEST_F(SymbolTests, SerializerBufferIndexingSupportsMutableAndConstAccessAcrossGrowth)
    {
        AZ::Internal::SymbolSerializerBuffer buffer;
        const AZ::Internal::SymbolSerializerBuffer& constBuffer = buffer;
        static_assert(AZStd::is_same_v<decltype(buffer[0]), char&>);
        static_assert(AZStd::is_same_v<decltype(constBuffer[0]), const char&>);

        buffer[0] = 'a';
        buffer[buffer.GetCapacity() - 1] = 'z';
        EXPECT_EQ(constBuffer[0], 'a');
        EXPECT_EQ(constBuffer[buffer.GetCapacity() - 1], 'z');
        EXPECT_EQ(&buffer[0], buffer.GetData());
        const char* inlineData = buffer.GetData();

        ASSERT_TRUE(buffer.Reserve(2048, 1));
        EXPECT_EQ(constBuffer[0], 'a');
        buffer[0] = 'b';
        buffer[buffer.GetCapacity() - 1] = '\0';
        EXPECT_EQ(constBuffer[0], 'b');
        EXPECT_EQ(constBuffer[buffer.GetCapacity() - 1], '\0');
        EXPECT_EQ(&constBuffer[0], buffer.GetData());
        EXPECT_NE(buffer.GetData(), inlineData);
    }

    TEST_F(SymbolTests, SerializerBufferKeepsShortValuesInlineAndPreservesStateOnAllocationFailure)
    {
        {
            AZ::Internal::SymbolSerializerBuffer buffer;
            const size_t inlineCapacity = buffer.GetCapacity();
            ASSERT_EQ(inlineCapacity, 1024);
            ASSERT_TRUE(buffer.Reserve<UnexpectedSymbolAllocation>(inlineCapacity));
            AZStd::fill_n(buffer.GetData(), inlineCapacity, 'b');

            ASSERT_TRUE(buffer.Reserve(65537, inlineCapacity));
            const char* allocatedData = buffer.GetData();
            EXPECT_EQ(buffer.GetCapacity(), 65537);
            EXPECT_EQ(AZStd::string_view(buffer.GetData(), inlineCapacity), AZStd::string(inlineCapacity, 'b'));
            EXPECT_TRUE(buffer.Reserve<UnexpectedSymbolAllocation>(32768));

            EXPECT_FALSE(buffer.Reserve<FailSymbolAllocation>(131072, inlineCapacity));
            EXPECT_EQ(buffer.GetData(), allocatedData);
            EXPECT_EQ(buffer.GetCapacity(), 65537);
            EXPECT_EQ(AZStd::string_view(buffer.GetData(), inlineCapacity), AZStd::string(inlineCapacity, 'b'));
            EXPECT_FALSE(buffer.Reserve<UnexpectedSymbolAllocation>(AZ::Internal::SymbolStorageLimit + 1));
            EXPECT_FALSE(buffer.Reserve<UnexpectedSymbolAllocation>(131072, 65538));
            ASSERT_TRUE(buffer.Reserve(131072, inlineCapacity));
            EXPECT_EQ(AZStd::string_view(buffer.GetData(), inlineCapacity), AZStd::string(inlineCapacity, 'b'));
        }

        AZ::Internal::SymbolSerializerBuffer buffer;
        char* inlineData = buffer.GetData();
        EXPECT_FALSE(buffer.Reserve<FailSymbolAllocation>(1025));
        EXPECT_EQ(buffer.GetData(), inlineData);
        EXPECT_EQ(buffer.GetCapacity(), 1024);
        EXPECT_TRUE(buffer.Reserve(1024));
    }

    TEST_F(SymbolTests, LongCollidingValuesRemainDistinctAndFindDoesNotAllocate)
    {
        AZ::Internal::SymbolAllocator allocator;
        AZ::Internal::SymbolTable table{allocator};
        const AZStd::string first(65536, 'c');
        AZStd::string second = first;
        second.back() = 'd';
        constexpr AZ::u64 Hash = 7;
        const auto* firstEntry = AZ::Internal::SymbolTableAccess::InternWithHash(table, first, Hash);
        const auto* secondEntry = AZ::Internal::SymbolTableAccess::InternWithHash(table, second, Hash);
        ASSERT_NE(firstEntry, nullptr);
        ASSERT_NE(secondEntry, nullptr);
        EXPECT_NE(firstEntry, secondEntry);
        const size_t storageSize = table.GetStorageSize();
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, first, Hash), firstEntry);
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::InternWithHash(table, first, Hash), firstEntry);
        second.back() = 'e';
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, second, Hash), nullptr);
        EXPECT_EQ(table.GetStorageSize(), storageSize);
    }

    TEST_F(SymbolTests, LongValueRollsBackIfOnlyTheArenaFitsInTheBudget)
    {
        const AZStd::string value(16384, 'f');
        AZ::Internal::SymbolAllocator referenceAllocator;
        AZ::Internal::SymbolTable reference{referenceAllocator};
        ASSERT_NE(reference.TryIntern(value), nullptr);
        const size_t arenaSize = reference.GetStorageStats().m_arenaSize;
        ASSERT_GT(arenaSize, 0);

        for (const size_t budget : {arenaSize - 1, arenaSize})
        {
            AZ::Internal::SymbolAllocator allocator{budget};
            AZ::Internal::SymbolTable table{allocator};
            EXPECT_EQ(table.TryIntern(value), nullptr);
            EXPECT_EQ(table.Find(value), nullptr);
            EXPECT_EQ(table.GetStorageSize(), 0);
            const AZ::Internal::SymbolStorageStats stats = table.GetStorageStats();
            EXPECT_EQ(stats.m_arenaSize, 0);
            EXPECT_EQ(stats.m_tableSize, 0);
        }
    }

    TEST_F(SymbolTests, InvalidDirectConstructionTerminates)
    {
        constexpr char embeddedNull[] = {'a', '\0', 'b'};
        constexpr char malformed[] = {static_cast<char>(0xC0), static_cast<char>(0xAF)};
        const AZStd::string_view embeddedNullView{embeddedNull, sizeof(embeddedNull)};
        const AZStd::string_view malformedView{malformed, sizeof(malformed)};

        EXPECT_DEATH((void)AZ::Symbol{embeddedNullView}, "");
        EXPECT_DEATH((void)AZ::Symbol{malformedView}, "");
    }

    TEST_F(SymbolTests, Utf8ValidationAcceptsValidBoundarySequences)
    {
        constexpr char valid[] = {
            static_cast<char>(0xC2),
            static_cast<char>(0x80),
            static_cast<char>(0xE0),
            static_cast<char>(0xA0),
            static_cast<char>(0x80),
            static_cast<char>(0xF4),
            static_cast<char>(0x8F),
            static_cast<char>(0xBF),
            static_cast<char>(0xBF),
        };

        EXPECT_TRUE(AZ::Symbol::IsValid(AZStd::string_view{valid, sizeof(valid)}));
        const AZ::Symbol symbol{AZStd::string_view{valid, sizeof(valid)}};
        EXPECT_FALSE(symbol.IsEmpty());
    }

    TEST_F(SymbolTests, FindDoesNotCreateMissingSymbol)
    {
        const AZStd::string value = MakeUnusedSymbolValue();
        AZ::Symbol found;

        EXPECT_FALSE(AZ::Internal::FindSymbol(found, value));
        const AZ::Symbol inserted{value};
        EXPECT_TRUE(AZ::Internal::FindSymbol(found, value));
        EXPECT_EQ(found, inserted);
    }

    TEST_F(SymbolTests, FindDoesNotAllocateOrInitializeAShard)
    {
        AZ::Internal::SymbolAllocator allocator;
        const AZ::Internal::SymbolTable table{allocator};

        EXPECT_EQ(table.Find("UnknownValue"), nullptr);
        EXPECT_EQ(table.GetStorageSize(), 0);
    }

    TEST_F(SymbolTests, HashBitSplitUsesDisjointFingerprintPlacementAndShardBits)
    {
        constexpr AZ::u64 H2 = 0x55;
        constexpr AZ::u64 Placement = 0x000A123456789ABCull;
        constexpr size_t ShardIndex = 0x1B;
        constexpr AZ::u64 Hash = (static_cast<AZ::u64>(ShardIndex) << 59) | (Placement << 7) | H2;
        const AZ::Internal::SymbolTableAccess::HashParts parts = AZ::Internal::SymbolTableAccess::SplitHash(Hash);

        EXPECT_EQ(parts.m_h2, H2);
        EXPECT_EQ(parts.m_placement, Placement);
        EXPECT_EQ(parts.m_shardIndex, ShardIndex);

        const auto changedH2 = AZ::Internal::SymbolTableAccess::SplitHash(Hash ^ 0x7F);
        EXPECT_NE(changedH2.m_h2, parts.m_h2);
        EXPECT_EQ(changedH2.m_placement, parts.m_placement);
        EXPECT_EQ(changedH2.m_shardIndex, parts.m_shardIndex);

        const auto changedPlacement = AZ::Internal::SymbolTableAccess::SplitHash(Hash ^ (AZ::u64{1} << 30));
        EXPECT_EQ(changedPlacement.m_h2, parts.m_h2);
        EXPECT_NE(changedPlacement.m_placement, parts.m_placement);
        EXPECT_EQ(changedPlacement.m_shardIndex, parts.m_shardIndex);

        const auto changedShard = AZ::Internal::SymbolTableAccess::SplitHash(Hash ^ (AZ::u64{1} << 62));
        EXPECT_EQ(changedShard.m_h2, parts.m_h2);
        EXPECT_EQ(changedShard.m_placement, parts.m_placement);
        EXPECT_NE(changedShard.m_shardIndex, parts.m_shardIndex);
    }

    TEST_F(SymbolTests, HashCollisionStillUsesExactBytes)
    {
        AZ::Internal::SymbolAllocator allocator;
        AZ::Internal::SymbolTable table{allocator};
        constexpr AZ::u64 hash = 0xDEADBEEF;
        constexpr size_t ValueCount = 40;
        AZStd::array<AZStd::string, ValueCount> values;
        AZStd::array<const AZ::Internal::SymbolEntry*, ValueCount> entries{};

        for (size_t index = 0; index < ValueCount; ++index)
        {
            values[index] = AZStd::string::format("CollisionValue%zu", index);
            entries[index] = AZ::Internal::SymbolTableAccess::InternWithHash(table, values[index], hash);
            ASSERT_NE(entries[index], nullptr);
        }

        for (size_t index = 0; index < ValueCount; ++index)
        {
            EXPECT_EQ(AZ::Internal::SymbolTableAccess::InternWithHash(table, values[index], hash), entries[index]);
            EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, values[index], hash), entries[index]);
        }
    }

    TEST_F(SymbolTests, FullHashCollisionChainsRemainCanonicalAcrossResizeBoundaries)
    {
        AZ::Internal::SymbolAllocator allocator;
        AZ::Internal::SymbolTable table{allocator};
        constexpr AZ::u64 Hash = 0x6FFFFFFFFFFFFFB7;
        constexpr size_t ValueCount = 1024;
        AZStd::array<AZStd::string, ValueCount> values;
        AZStd::array<const AZ::Internal::SymbolEntry*, ValueCount> entries{};
        const size_t shardIndex = AZ::Internal::SymbolTableAccess::SplitHash(Hash).m_shardIndex;
        size_t previousCapacity = 0;

        for (size_t index = 0; index < ValueCount; ++index)
        {
            values[index] = AZStd::string::format("CollisionChainValue%04zu", index);
            entries[index] = AZ::Internal::SymbolTableAccess::InternWithHash(table, values[index], Hash);
            ASSERT_NE(entries[index], nullptr);
            const auto storage = AZ::Internal::SymbolTableAccess::GetTableStorage(table, shardIndex);
            if (storage.m_capacity != previousCapacity)
            {
                for (size_t existingIndex = 0; existingIndex <= index; ++existingIndex)
                {
                    EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, values[existingIndex], Hash), entries[existingIndex]);
                }
                previousCapacity = storage.m_capacity;
            }
        }

        const size_t storageSize = table.GetStorageSize();
        for (size_t index = 0; index < ValueCount; ++index)
        {
            EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, values[index], Hash), entries[index]);
            EXPECT_EQ(AZ::Internal::SymbolTableAccess::InternWithHash(table, values[index], Hash), entries[index]);
        }
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, "CollisionChainValue9999", Hash), nullptr);
        EXPECT_EQ(table.GetStorageSize(), storageSize);
    }

    TEST_F(SymbolTests, KnownHitReturnsBeforeValidation)
    {
        constexpr char InvalidValue[] = {'a', '\0', 'b'};
        const AZStd::string_view invalidView{InvalidValue, sizeof(InvalidValue)};
        AZ::Internal::SymbolAllocator allocator;
        AZ::Internal::SymbolTable table{allocator};
        // Seed an otherwise invalid spelling so a successful hit proves validation was skipped.
        const AZ::Internal::SymbolEntry* inserted = table.Intern(invalidView);
        ASSERT_NE(inserted, nullptr);

        EXPECT_EQ(table.TryIntern(invalidView), inserted);
    }

    TEST_F(SymbolTests, CombinedTableAllocationIsAlignedExactAndDoesNotZeroEmptySlots)
    {
        using Access = AZ::Internal::SymbolTableAccess;
        AZ::Internal::SymbolAllocator allocator;
        AZ::Internal::SymbolTable table{allocator};
        ASSERT_NE(Access::InternWithHash(table, "CombinedAllocation", 0), nullptr);
        const Access::TableStorageView storage = Access::GetTableStorage(table, 0);
        constexpr size_t capacity = 16;
        constexpr size_t tableSize = capacity + capacity * sizeof(AZ::Internal::SymbolEntry*);
        ASSERT_EQ(storage.m_capacity, capacity);
        EXPECT_EQ(table.GetStorageStats().m_tableSize, tableSize);
        EXPECT_TRUE(AZ::IsAligned<16>(storage.m_controls));
        EXPECT_EQ(static_cast<const void*>(storage.m_slots), static_cast<const void*>(storage.m_controls + capacity));
        EXPECT_TRUE(AZ::IsAligned<16>(storage.m_slots));
        EXPECT_EQ(Access::FindWithHash(table, "EmptySlotProbe", 1), nullptr);

        // Fill the storage first so a zeroed page from the OS cannot hide writes to empty slots.
        alignas(16) AZStd::byte bytes[tableSize];
        AZStd::fill_n(bytes, tableSize, AZStd::byte{0xCD});
        Access::InitializeTableStorage(bytes, capacity);
        for (size_t index = 0; index < capacity; ++index)
        {
            EXPECT_EQ(bytes[index], AZStd::byte{AZ::Internal::SymbolGroupEmptyControl});
        }
        for (size_t index = capacity; index < tableSize; ++index)
        {
            EXPECT_EQ(bytes[index], AZStd::byte{0xCD});
        }
    }

    TEST_F(SymbolTests, SymbolAllocatorIsRegisteredOnce)
    {
        using AllocatorStats = AZ::AllocatorManager::AllocatorStats;
        size_t allocatedBytes = 0;
        size_t capacityBytes = 0;
        AZStd::vector<AllocatorStats> stats;
        AZ::AllocatorManager::Instance().GetAllocatorStats(allocatedBytes, capacityBytes, &stats);

        EXPECT_EQ(AZStd::ranges::count(stats, AZStd::string{"SymbolAllocator"}, &AllocatorStats::m_name), 1);
    }

    TEST_F(SymbolTests, TableDestructionReturnsArenaAndIndexStorageToAllocator)
    {
        AZ::Internal::SymbolAllocator allocator;
        {
            AZ::Internal::SymbolTable table{allocator};
            ASSERT_NE(table.TryIntern("TemporaryTable"), nullptr);

            const AZ::Internal::SymbolStorageStats storage = table.GetStorageStats();
            EXPECT_GT(storage.m_arenaSize, 0);
            EXPECT_GT(storage.m_tableSize, 0);
            EXPECT_EQ(allocator.NumAllocatedBytes(), storage.m_arenaSize + storage.m_tableSize);
        }
        EXPECT_EQ(allocator.NumAllocatedBytes(), 0);
    }

    TEST_F(SymbolTests, StructuralStatsDoNotChangeOnKnownHit)
    {
        constexpr size_t Budget = 8192;
        AZ::Internal::SymbolAllocator allocator{Budget};
        AZ::Internal::SymbolTable table{allocator};
        const AZ::Internal::SymbolStorageStats emptyStats = table.GetStorageStats();
        EXPECT_EQ(emptyStats.m_used, 0);
        EXPECT_EQ(emptyStats.m_limit, Budget);
        EXPECT_EQ(emptyStats.m_arenaSize, 0);
        EXPECT_EQ(emptyStats.m_tableSize, 0);
        EXPECT_EQ(emptyStats.m_entryCount, 0);

        constexpr AZ::u64 Hash = 0x42;
        const AZ::Internal::SymbolEntry* entry = AZ::Internal::SymbolTableAccess::InternWithHash(table, "StatsValue", Hash);
        ASSERT_NE(entry, nullptr);
        const AZ::Internal::SymbolStorageStats insertedStats = table.GetStorageStats();
        EXPECT_EQ(insertedStats.m_used, insertedStats.m_arenaSize + insertedStats.m_tableSize);
        EXPECT_EQ(insertedStats.m_tableSize, 16 + 16 * sizeof(AZ::Internal::SymbolEntry*));
        EXPECT_EQ(insertedStats.m_entryCount, 1);

        EXPECT_EQ(AZ::Internal::SymbolTableAccess::InternWithHash(table, "StatsValue", Hash), entry);
        const AZ::Internal::SymbolStorageStats hitStats = table.GetStorageStats();
        EXPECT_EQ(hitStats.m_used, insertedStats.m_used);
        EXPECT_EQ(hitStats.m_arenaSize, insertedStats.m_arenaSize);
        EXPECT_EQ(hitStats.m_tableSize, insertedStats.m_tableSize);
        EXPECT_EQ(hitStats.m_entryCount, insertedStats.m_entryCount);
    }

    TEST_F(SymbolTests, StorageBudgetRejectsArithmeticOverflowWithoutMutation)
    {
        constexpr size_t maxSize = (AZStd::numeric_limits<size_t>::max)();
        AZ::Internal::SymbolAllocator allocator{maxSize};
        void* first = allocator.Allocate(1, alignof(void*));
        ASSERT_NE(first, nullptr);

        EXPECT_EQ(allocator.Allocate<UnexpectedSymbolAllocation>(maxSize, alignof(void*)), nullptr);
        EXPECT_EQ(allocator.NumAllocatedBytes(), 1);
        allocator.Deallocate(first, 1);
        EXPECT_EQ(allocator.NumAllocatedBytes(), 0);
    }

    TEST_F(SymbolTests, FailedAllocationRefundsOnlyItsOwnReservation)
    {
        AZ::Internal::SymbolAllocator allocator{64};
        void* first = allocator.Allocate(16, alignof(void*));
        ASSERT_NE(first, nullptr);
        EXPECT_EQ(allocator.NumAllocatedBytes(), 16);
        EXPECT_EQ(allocator.Allocate<FailSymbolAllocation>(48, alignof(void*)), nullptr);
        EXPECT_EQ(allocator.NumAllocatedBytes(), 16);
        EXPECT_EQ(allocator.Allocate<UnexpectedSymbolAllocation>(49, alignof(void*)), nullptr);

        void* retry = allocator.Allocate(48, alignof(void*));
        EXPECT_NE(retry, nullptr);
        if (retry)
        {
            EXPECT_EQ(allocator.NumAllocatedBytes(), 64);
            allocator.Deallocate(retry, 48);
        }
        allocator.Deallocate(first, 16);
        EXPECT_EQ(allocator.NumAllocatedBytes(), 0);
    }

    TEST_F(SymbolTests, FailedResizeReleasesNewArenaBlockAndPreservesAllEntries)
    {
        using Access = AZ::Internal::SymbolTableAccess;
        constexpr AZ::u64 Hash = 1;
        AZ::Internal::SymbolAllocator referenceAllocator;
        AZ::Internal::SymbolTable reference{referenceAllocator};
        ASSERT_NE(Access::InternWithHash(reference, "ResizeFailure0", Hash), nullptr);
        const AZ::Internal::SymbolStorageStats initial = reference.GetStorageStats();
        const AZStd::string largeValue(initial.m_arenaSize, 'x');
        ASSERT_NE(Access::InternWithHash(reference, largeValue, Hash), nullptr);

        // The next block fits exactly, leaving no room for a replacement index.
        AZ::Internal::SymbolAllocator allocator{reference.GetStorageSize()};
        AZ::Internal::SymbolTable table{allocator};
        AZStd::array<const AZ::Internal::SymbolEntry*, 14> entries{};
        for (size_t index = 0; index < entries.size(); ++index)
        {
            const AZStd::string value = AZStd::string::format("ResizeFailure%zu", index);
            entries[index] = Access::InternWithHash(table, value, Hash);
            ASSERT_NE(entries[index], nullptr);
        }
        ASSERT_EQ(table.GetStorageSize(), initial.m_used);
        EXPECT_EQ(Access::InternWithHash(table, largeValue, Hash), nullptr);
        EXPECT_EQ(Access::FindWithHash(table, largeValue, Hash), nullptr);
        const AZ::Internal::SymbolStorageStats after = table.GetStorageStats();
        EXPECT_EQ(after.m_used, initial.m_used);
        EXPECT_EQ(after.m_arenaSize, initial.m_arenaSize);
        EXPECT_EQ(after.m_entryCount, entries.size());
        for (size_t index = 0; index < entries.size(); ++index)
        {
            const AZStd::string value = AZStd::string::format("ResizeFailure%zu", index);
            EXPECT_EQ(Access::FindWithHash(table, value, Hash), entries[index]);
        }
    }

    TEST_F(SymbolTests, BudgetExhaustionBeforeFirstInsertionLeavesNoStorage)
    {
        AZ::Internal::SymbolAllocator allocator{128};
        AZ::Internal::SymbolTable table{allocator};

        EXPECT_EQ(table.TryIntern("BudgetFailure"), nullptr);
        EXPECT_EQ(table.GetStorageSize(), 0);
        EXPECT_EQ(table.Find("BudgetFailure"), nullptr);
    }

    TEST_F(SymbolTests, ResizeBudgetIncludesOldAndReplacementIndexUntilPublication)
    {
        using Access = AZ::Internal::SymbolTableAccess;
        constexpr AZ::u64 Hash = 0;
        AZ::Internal::SymbolAllocator referenceAllocator;
        AZ::Internal::SymbolTable reference{referenceAllocator};
        ASSERT_NE(Access::InternWithHash(reference, "BudgetAnchor", Hash), nullptr);
        const auto initial = reference.GetStorageStats();
        const size_t replacementSize = initial.m_tableSize * 2;
        const size_t peakSize = initial.m_used + replacementSize;

        for (const size_t budget : {peakSize - 1, peakSize})
        {
            AZ::Internal::SymbolAllocator allocator{budget};
            AZ::Internal::SymbolTable table{allocator};
            for (size_t index = 0; index < 14; ++index)
            {
                const auto spelling = AZStd::string::format("ResizeBudget%zu", index);
                ASSERT_NE(Access::InternWithHash(table, spelling, Hash), nullptr);
            }
            const auto* anchor = Access::FindWithHash(table, "ResizeBudget0", Hash);
            ASSERT_NE(anchor, nullptr);
            const auto* added = Access::InternWithHash(table, "TriggersResize", Hash);
            if (budget < peakSize)
            {
                EXPECT_EQ(added, nullptr);
                EXPECT_EQ(table.GetStorageSize(), initial.m_used);
            }
            else
            {
                EXPECT_NE(added, nullptr);
                EXPECT_EQ(table.GetStorageSize(), initial.m_arenaSize + replacementSize);
            }
            EXPECT_EQ(Access::FindWithHash(table, "TriggersResize", Hash), added);
            EXPECT_EQ(Access::FindWithHash(table, "ResizeBudget0", Hash), anchor);
        }
    }

    TEST_F(SymbolTests, ArenaGrowthFailureRollsBackThePendingEntry)
    {
        using Access = AZ::Internal::SymbolTableAccess;
        constexpr AZ::u64 Hash = 7;
        constexpr AZStd::string_view anchorName = "RetainedAcrossArenaGrowth";
        AZ::Internal::SymbolAllocator referenceAllocator;
        AZ::Internal::SymbolTable reference{referenceAllocator};
        ASSERT_NE(Access::InternWithHash(reference, anchorName, Hash), nullptr);
        const AZStd::string nextName(reference.GetStorageStats().m_arenaSize, 'a');
        ASSERT_NE(Access::InternWithHash(reference, nextName, Hash), nullptr);

        // Leave the table one byte short of the next block until the retry.
        AZ::Internal::SymbolAllocator allocator{reference.GetStorageSize()};
        AZ::Internal::SymbolTable table{allocator};
        const auto* anchor = Access::InternWithHash(table, anchorName, Hash);
        ASSERT_NE(anchor, nullptr);
        void* reservation = allocator.Allocate(1, alignof(void*));
        ASSERT_NE(reservation, nullptr);
        const size_t storageSize = table.GetStorageSize();

        std::barrier start{2};
        AZStd::thread writer([&]()
        {
            start.arrive_and_wait();
            EXPECT_EQ(Access::InternWithHash(table, nextName, Hash), nullptr);
        });
        start.arrive_and_wait();
        EXPECT_EQ(Access::FindWithHash(table, anchorName, Hash), anchor);
        writer.join();
        EXPECT_EQ(table.GetStorageSize(), storageSize);
        EXPECT_EQ(Access::FindWithHash(table, nextName, Hash), nullptr);
        EXPECT_EQ(Access::FindWithHash(table, anchorName, Hash), anchor);
        allocator.Deallocate(reservation, 1);
        const auto* retried = Access::InternWithHash(table, nextName, Hash);
        ASSERT_NE(retried, nullptr);
        EXPECT_EQ(Access::FindWithHash(table, nextName, Hash), retried);
    }

    TEST_F(SymbolTests, BudgetExhaustionRejectsNewStorageButPreservesExistingValues)
    {
        constexpr AZ::u64 ExistingHash = 0;
        constexpr AZ::u64 NewShardHash = AZ::u64{1} << 59;
        AZ::Internal::SymbolAllocator referenceAllocator;
        AZ::Internal::SymbolTable reference{referenceAllocator};
        ASSERT_NE(AZ::Internal::SymbolTableAccess::InternWithHash(reference, "BudgetKnown", ExistingHash), nullptr);
        AZ::Internal::SymbolAllocator allocator{reference.GetStorageSize()};
        AZ::Internal::SymbolTable table{allocator};
        const AZ::Internal::SymbolEntry* existing = AZ::Internal::SymbolTableAccess::InternWithHash(table, "BudgetKnown", ExistingHash);
        ASSERT_NE(existing, nullptr);

        EXPECT_EQ(AZ::Internal::SymbolTableAccess::InternWithHash(table, "BudgetUnknown", NewShardHash), nullptr);
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, "BudgetUnknown", NewShardHash), nullptr);
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::InternWithHash(table, "BudgetKnown", ExistingHash), existing);
        EXPECT_EQ(AZ::Internal::SymbolTableAccess::FindWithHash(table, "BudgetKnown", ExistingHash), existing);
    }

    TEST_F(SymbolTests, ConcurrentInterningReturnsOneCanonicalIdentity)
    {
        constexpr size_t ThreadCount = 16;
        AZStd::string value{"ConcurrentCanonicalSymbol"};
        while (AZ::Symbol::Find(value))
        {
            value += 'x';
        }
        std::barrier start{ThreadCount};
        AZStd::vector<AZ::Symbol> results(ThreadCount);
        AZStd::vector<AZStd::thread> threads;
        threads.reserve(ThreadCount);

        for (size_t index = 0; index < ThreadCount; ++index)
        {
            threads.emplace_back([index, &results, &start, &value]()
            {
                start.arrive_and_wait();
                results[index] = AZ::Symbol{value};
            });
        }
        for (AZStd::thread& thread : threads)
        {
            thread.join();
        }

        for (const AZ::Symbol symbol : results)
        {
            EXPECT_EQ(symbol, results.front());
        }
        EXPECT_EQ(results.front().GetStringView(), value);
    }

    TEST_F(SymbolTests, ReadersRetainPublishedEntriesAcrossConcurrentSameShardResizes)
    {
        using Access = AZ::Internal::SymbolTableAccess;
        constexpr AZ::u64 Hash = 7;
        constexpr AZStd::string_view FirstValue{"RetainedAcrossGrowth"};
        AZ::Internal::SymbolAllocator allocator;
        AZ::Internal::SymbolTable table{allocator};
        const auto* first = Access::InternWithHash(table, FirstValue, Hash);
        ASSERT_NE(first, nullptr);
        const AZStd::string_view retained{first->GetData(), first->m_size};

        AZStd::array<AZStd::string, 128> values;
        for (size_t index = 0; index < values.size(); ++index)
        {
            values[index] = AZStd::string::format("CollidingEntry%zu", index);
        }

        std::barrier nextInsert{2};
        const auto insertCollidingValues = [&]()
        {
            for (const auto& value : values)
            {
                nextInsert.arrive_and_wait();
                EXPECT_NE(Access::InternWithHash(table, value, Hash), nullptr);
            }
        };
        AZStd::thread writer(insertCollidingValues);
        for (size_t index = 0; index < values.size(); ++index)
        {
            nextInsert.arrive_and_wait();
            EXPECT_EQ(Access::FindWithHash(table, FirstValue, Hash), first);
            EXPECT_EQ(retained, FirstValue);
            if (index > 0)
            {
                EXPECT_NE(Access::FindWithHash(table, values[index - 1], Hash), nullptr);
            }
        }
        writer.join();
        EXPECT_EQ(retained, FirstValue);
        EXPECT_EQ(table.GetStorageStats().m_entryCount, values.size() + 1);
    }

    TEST_F(SymbolTests, ConcurrentDistinctValuesRemainDiscoverableAndCanonical)
    {
        constexpr size_t ThreadCount = 16;
        AZStd::array<AZStd::string, ThreadCount> values;
        AZStd::array<AZ::Symbol, ThreadCount> results;
        AZStd::vector<AZStd::thread> threads;
        threads.reserve(ThreadCount);

        for (size_t index = 0; index < ThreadCount; ++index)
        {
            values[index] = AZStd::string::format("ConcurrentDistinctSymbol%zu_%p", index, this);
            threads.emplace_back([index, &results, &values]()
            {
                results[index] = AZ::Symbol{values[index]};
            });
        }
        for (AZStd::thread& thread : threads)
        {
            thread.join();
        }

        for (size_t index = 0; index < ThreadCount; ++index)
        {
            const AZStd::optional<AZ::Symbol> found = AZ::Symbol::Find(values[index]);
            ASSERT_TRUE(found.has_value());
            EXPECT_EQ(*found, results[index]);
        }
    }

    TEST_F(SymbolTests, ConcurrentFirstLiteralUseReturnsOneCanonicalIdentity)
    {
        constexpr size_t ThreadCount = 16;
        std::barrier start{ThreadCount};
        AZStd::array<AZ::Symbol, ThreadCount> results{};
        AZStd::array<bool, ThreadCount> spellingMatches{};
        AZStd::vector<AZStd::thread> threads;
        threads.reserve(ThreadCount);

        for (size_t index = 0; index < ThreadCount; ++index)
        {
            const auto readLiteral = [index, &results, &spellingMatches, &start]()
            {
                start.arrive_and_wait();
                results[index] = "ConcurrentFirstUseLiteral"_sym;
                spellingMatches[index] = results[index].GetStringView() == "ConcurrentFirstUseLiteral";
            };
            threads.emplace_back(readLiteral);
        }
        for (AZStd::thread& thread : threads)
        {
            thread.join();
        }

        const AZStd::optional<AZ::Symbol> found = AZ::Symbol::Find("ConcurrentFirstUseLiteral");
        ASSERT_TRUE(found.has_value());
        for (size_t index = 0; index < ThreadCount; ++index)
        {
            EXPECT_TRUE(spellingMatches[index]);
            EXPECT_EQ(results[index], *found);
        }
        EXPECT_EQ("ConcurrentFirstUseLiteral"_sym, *found);
    }

    TEST_F(SymbolTests, BinaryEncodingAlwaysIncludesOneMarker)
    {
        AZ::SymbolSerializer serializer;
        const AZ::Symbol empty;
        const AZ::Symbol value{AZStd::string_view{"PersistentSymbol"}};
        AZStd::vector<AZStd::byte> buffer;
        AZ::IO::ByteContainerStream stream(&buffer);

        EXPECT_EQ(serializer.Save(&empty, stream, false), 1);
        ASSERT_EQ(buffer.size(), 1);
        EXPECT_EQ(buffer[0], AZStd::byte{0});

        buffer.clear();
        stream.Seek(0, AZ::IO::GenericStream::ST_SEEK_BEGIN);
        EXPECT_EQ(serializer.Save(&value, stream, false), value.GetStringView().size() + 1);
        ASSERT_EQ(buffer.size(), value.GetStringView().size() + 1);
        EXPECT_EQ(buffer.back(), AZStd::byte{0});
    }

    TEST_F(SymbolTests, BinaryLoadIsTransactionalAndRequiresExactMarker)
    {
        AZ::SymbolSerializer serializer;
        const AZ::Symbol existing{AZStd::string_view{"ExistingSymbol"}};
        AZ::Symbol output = existing;

        using AZStd::byte;
        const AZStd::vector<byte> invalidValues[]{
            {},
            {byte{'n'}, byte{'o'}, byte{'m'}, byte{'a'}, byte{'r'}, byte{'k'}, byte{'e'}, byte{'r'}},
            {byte{'a'}, byte{0}, byte{'b'}, byte{0}},
            {byte{0xC0}, byte{0xAF}, byte{0}},
        };

        for (const AZStd::vector<byte>& bytes : invalidValues)
        {
            AZ::IO::MemoryStream stream(bytes.data(), bytes.size());
            EXPECT_FALSE(serializer.Load(&output, stream, 0, false));
            EXPECT_EQ(output, existing);
        }
    }

    TEST_F(SymbolTests, OneKiBBinaryEncodingRemainsCompatible)
    {
        AZ::SymbolSerializer serializer;
        const AZStd::string value(1023, 'p');
        const AZ::Symbol input{value};
        AZStd::vector<AZStd::byte> buffer;
        AZ::IO::ByteContainerStream outputStream(&buffer);

        EXPECT_EQ(serializer.Save(&input, outputStream, false), 1024);
        ASSERT_EQ(buffer.size(), 1024);

        AZ::Symbol output;
        AZ::IO::MemoryStream inputStream(buffer.data(), buffer.size());
        EXPECT_TRUE(serializer.Load(&output, inputStream, 0, false));
        EXPECT_EQ(output, input);
    }

    TEST_F(SymbolTests, ObjectStreamRoundTripsEveryFormat)
    {
        AZ::SerializeContext serializeContext;
        AZ::Symbol::Reflect(&serializeContext);
        const AZ::Symbol input{AZStd::string_view{"ObjectStreamSymbol"}};

        for (const AZ::ObjectStream::StreamType streamType :
            {AZ::ObjectStream::ST_BINARY, AZ::ObjectStream::ST_XML, AZ::ObjectStream::ST_JSON})
        {
            AZStd::vector<char> buffer;
            AZ::IO::ByteContainerStream outputStream(&buffer);
            ASSERT_TRUE(AZ::Utils::SaveObjectToStream(outputStream, streamType, &input, &serializeContext));

            AZ::Symbol output;
            AZ::IO::MemoryStream inputStream(buffer.data(), buffer.size());
            EXPECT_TRUE(AZ::Utils::LoadObjectFromStreamInPlace(inputStream, output, &serializeContext));
            EXPECT_EQ(output, input);
        }
    }
} // namespace UnitTest
