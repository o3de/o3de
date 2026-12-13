/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>
#include <AzCore/RTTI/TypeInfoSimple.h>
#include <AzCore/std/hash.h>
#include <AzCore/std/optional.h>
#include <AzCore/std/parallel/atomic.h>
#include <AzCore/std/string/string_view.h>
#include <AzCore/Symbol/Internal/SymbolValidation.h>

#include <compare>

namespace AZ
{
    class ReflectContext;
    class ScriptDataContext;
    class Symbol;

    namespace Internal
    {
        struct SymbolEntry;
        struct SymbolAccess;
    } // namespace Internal

    //! An interned UTF-8 identifier with constant-time equality.
    //! Equality is case-sensitive and uses the original spelling without Unicode normalization.
    //! A default-constructed Symbol represents the empty string.
    //!
    //! Use Symbol for identifiers drawn from a bounded set.
    //! Interned spellings share a storage budget and are retained until the owning AzCore module unloads.
    //! Views and C strings share that lifetime and can outlive the Symbol they came from.
    //!
    //! Symbols can be interned and looked up concurrently.
    //! The handle and its hash are process-local.
    //! Persist or transmit the UTF-8 spelling.
    //!
    //! Gems loaded through a handle returned by AZ::DynamicModuleHandle::Create can initialize Symbols at namespace scope.
    //! With other native loaders, defer interning until after module initialization.
    class AZCORE_API Symbol final
    {
    public:
        AZ_TYPE_INFO(Symbol, "{AEF1422B-7C39-4F96-BE22-33D69A8021C7}");

        constexpr Symbol() = default;
        Symbol(const Symbol&) = default;
        Symbol(Symbol&&) = default;

        //! Interns the spelling.
        //! Terminates the process if the spelling is invalid or cannot be stored.
        explicit Symbol(AZStd::string_view value);

        Symbol& operator=(const Symbol&) = default;
        Symbol& operator=(Symbol&&) = default;

        ~Symbol() = default;

        static void Reflect(
            ReflectContext* context);

        //! Returns true for well-formed UTF-8 with no embedded NUL, regardless of storage limits.
        [[nodiscard]]
        static constexpr bool IsValid(
            const AZStd::string_view value)
        {
            return Internal::IsValidSymbolValue(value);
        }

        //! Interns the spelling.
        //! Returns AZStd::nullopt if the spelling is invalid or cannot be stored.
        //! Rejected spellings are silent.
        //! An empty string succeeds and returns the empty Symbol.
        [[nodiscard]]
        static AZStd::optional<Symbol> TryCreate(
            AZStd::string_view value);

        //! Looks up a spelling without interning it.
        //! Returns AZStd::nullopt for an unknown spelling.
        //! The empty string is always found.
        [[nodiscard]]
        static AZStd::optional<Symbol> Find(
            AZStd::string_view value);

        [[nodiscard]]
        AZStd::string_view GetStringView() const;

        //! Returns a NUL-terminated spelling.
        //! For an empty Symbol, returns a pointer to an empty string.
        [[nodiscard]]
        const char* GetCStr() const;

        [[nodiscard]]
        constexpr bool IsEmpty() const
        {
            return !m_entry;
        }

        friend constexpr bool operator==(
            const Symbol lhs,
            const Symbol rhs)
        {
            return lhs.m_entry == rhs.m_entry;
        }

        //! Orders spellings lexicographically by unsigned UTF-8 byte value, independent of locale.
        friend AZCORE_API std::strong_ordering operator<=>(
            Symbol lhs,
            Symbol rhs) noexcept;

    private:
        explicit constexpr Symbol(
            const Internal::SymbolEntry* entry)
            : m_entry{entry}
        {
        }

        static void ScriptConstructor(
            Symbol* thisPtr,
            const ScriptDataContext& dataContext);

        const Internal::SymbolEntry* m_entry = nullptr;

        friend struct Internal::SymbolAccess;
        friend struct AZStd::hash<Symbol>;
    };
} // namespace AZ

namespace AZ::Internal
{
    //! Creates a symbol from a literal checked at compile time.
    //! Admission-policy, allocation, or budget failure terminates.
    [[nodiscard]]
    AZCORE_API Symbol CreateSymbolFromLiteral(
        AZStd::string_view value);

    template<size_t Size>
    struct SymbolLiteral final
    {
        char m_value[Size];

        consteval SymbolLiteral(
            const char (&value)[Size])
        {
            for (size_t index = 0; index < Size; ++index)
            {
                m_value[index] = value[index];
            }
        }

        [[nodiscard]]
        static consteval size_t GetSize()
        {
            return Size - 1;
        }
    };

    // Keep string_view construction and cache publication out of each inlined literal use.
    [[nodiscard]]
    AZ_NO_INLINE inline Symbol CacheSymbolLiteral(
        AZStd::atomic<Symbol>& cached,
        const char* text,
        size_t size)
    {
        const Symbol symbol = CreateSymbolFromLiteral({text, size});
        cached.store(symbol, AZStd::memory_order_release);
        return symbol;
    }
} // namespace AZ::Internal

namespace AZ::Literals
{
    //! Checks the spelling at compile time and reuses the Symbol after first use.
    //! First use terminates if the spelling cannot be stored.
    //! @code
    //! auto label = "BaseColor"_sym;
    //! @endcode
    template<Internal::SymbolLiteral Literal>
    [[nodiscard]]
    AZ_FORCE_INLINE Symbol operator""_sym()
    {
        constexpr AZStd::string_view value{Literal.m_value, Literal.GetSize()};
        static_assert(Symbol::IsValid(value), "AZ::Symbol literals require valid UTF-8 without embedded null characters");

        if constexpr (Literal.GetSize() == 0)
        {
            return Symbol{};
        }

        // Racing first uses intern the same canonical handle. No caller waits on another literal initializer.
        static_assert(AZStd::atomic<Symbol>::is_always_lock_free);
        static constinit AZStd::atomic<Symbol> cached{};
        Symbol symbol = cached.load(AZStd::memory_order_acquire);
        if (symbol.IsEmpty())
        {
            symbol = Internal::CacheSymbolLiteral(cached, value.data(), value.size());
        }
        return symbol;
    }
} // namespace AZ::Literals

using AZ::Literals::operator""_sym;

template<>
struct AZStd::hash<AZ::Symbol>
{
    [[nodiscard]]
    size_t operator()(
        const AZ::Symbol value) const
    {
        return AZStd::hash<const AZ::Internal::SymbolEntry*>{}(value.m_entry);
    }
};
