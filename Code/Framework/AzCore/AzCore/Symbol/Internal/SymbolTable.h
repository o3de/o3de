/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/std/containers/array.h>
#include <AzCore/std/parallel/mutex.h>
#include <AzCore/std/string/string_view.h>
#include <AzCore/Symbol/Internal/SymbolAllocator.h>
#include <AzCore/Symbol/Internal/SymbolArena.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>

namespace AZ::Internal
{
    class SymbolTableAccess;

    //! Process-local concurrent canonical string table.
    class AZCORE_API SymbolTable final
    {
    public:
        AZ_DISABLE_COPY_MOVE(SymbolTable);

        //! The allocator must outlive the table.
        explicit SymbolTable(
            SymbolAllocator& allocator);

        ~SymbolTable();

        [[nodiscard]]
        static SymbolTable& Instance();

        //! Interns a value already checked by Symbol::IsValid.
        //! Returns null for an empty value, admission-policy rejection, or storage failure.
        [[nodiscard]]
        const SymbolEntry* Intern(
            AZStd::string_view value);

        //! Reuses existing entries without validation and validates new values before interning.
        [[nodiscard]]
        const SymbolEntry* TryIntern(
            AZStd::string_view value);

        [[nodiscard]]
        const SymbolEntry* Find(
            AZStd::string_view value) const;

        [[nodiscard]]
        SymbolStorageStats GetStorageStats() const;

        [[nodiscard]]
        size_t GetStorageSize() const
        {
            return m_allocator.NumAllocatedBytes();
        }

    private:
        friend class SymbolTableAccess;

        struct HashParts final
        {
            u8 m_h2;
            size_t m_shardIndex;
            u64 m_placement;
        };

        struct TableStorage final
        {
            u8* m_controls = nullptr;
            const SymbolEntry** m_slots = nullptr;
            size_t m_capacity = 0;
        };

        struct ProbeResult final
        {
            const SymbolEntry* m_entry = nullptr;
            size_t m_emptySlot{static_cast<size_t>(-1)};
        };

        // Isolate neighboring shards on platforms with cache lines up to 128 bytes.
        static constexpr size_t ShardAlignment = 128;

        struct alignas(ShardAlignment) Shard final
        {
            AZ_DISABLE_COPY_MOVE(Shard);

            Shard() = default;

            mutable AZStd::mutex m_mutex;
            SymbolArena m_arena;
            TableStorage m_table;
            size_t m_size = 0;
        };

        [[nodiscard]]
        static HashParts SplitHash(
            u64 hash);

        [[nodiscard]]
        static ProbeResult Probe(
            const TableStorage& table,
            AZStd::string_view value,
            u64 hash);

        //! The caller has already established that the entry is absent.
        [[nodiscard]]
        static size_t FindEmptySlot(
            const TableStorage& table,
            u64 placement);

        [[nodiscard]]
        const SymbolEntry* TryInternWithHash(
            AZStd::string_view value,
            u64 hash);

        [[nodiscard]]
        const SymbolEntry* FindWithHash(
            AZStd::string_view value,
            u64 hash) const;

        [[nodiscard]]
        bool AllocateTableStorage(
            size_t capacity,
            TableStorage& table);

        static void InitializeTableStorage(
            void* storage,
            size_t capacity,
            TableStorage& table);

        void ReleaseTableStorage(
            TableStorage& table);

        [[nodiscard]]
        bool InitializeShard(
            Shard& shard);

        [[nodiscard]]
        bool Resize(
            Shard& shard);

        [[nodiscard]]
        static u64 HashForReinsertion(
            const SymbolEntry& entry,
            size_t capacity);

        static void InsertExisting(
            TableStorage& table,
            const SymbolEntry* entry);

        [[nodiscard]]
        static bool CalculateTableStorageSize(
            size_t capacity,
            size_t& storageSize);

        static constexpr size_t ShardCount = 32;
        static constexpr size_t ShardIndexBitCount = 5;
        static constexpr size_t FingerprintBitCount = 7;
        static constexpr size_t PlacementBitCount = 64 - ShardIndexBitCount - FingerprintBitCount;
        static constexpr size_t InitialCapacity = 16;

        static_assert(ShardCount == (size_t{1} << ShardIndexBitCount));
        static_assert(alignof(Shard) == ShardAlignment);

        SymbolAllocator& m_allocator;
        AZStd::array<Shard, ShardCount> m_shards;
    };
} // namespace AZ::Internal
