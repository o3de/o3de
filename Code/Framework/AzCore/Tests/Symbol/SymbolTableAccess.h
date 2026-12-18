/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Symbol/Internal/SymbolTable.h>

namespace AZ::Internal
{
    //! Access to hash placement and table storage for deterministic tests.
    class SymbolTableAccess final
    {
    public:
        struct HashParts final
        {
            u8 m_h2;
            size_t m_shardIndex;
            u64 m_placement;
        };

        struct TableStorageView final
        {
            const u8* m_controls;
            const SymbolEntry* const* m_slots;
            size_t m_capacity;
            size_t m_size;
        };

        [[nodiscard]]
        static HashParts SplitHash(
            const u64 hash)
        {
            const SymbolTable::HashParts parts = SymbolTable::SplitHash(hash);
            return HashParts{
                .m_h2 = parts.m_h2,
                .m_shardIndex = parts.m_shardIndex,
                .m_placement = parts.m_placement,
            };
        }

        [[nodiscard]]
        static const SymbolEntry* InternWithHash(
            SymbolTable& table,
            const AZStd::string_view value,
            const u64 hash)
        {
            return table.TryInternWithHash(value, hash);
        }

        [[nodiscard]]
        static const SymbolEntry* FindWithHash(
            const SymbolTable& table,
            const AZStd::string_view value,
            const u64 hash)
        {
            return table.FindWithHash(value, hash);
        }

        [[nodiscard]]
        static TableStorageView GetTableStorage(
            const SymbolTable& table,
            const size_t shardIndex)
        {
            AZ_Assert(shardIndex < SymbolTable::ShardCount, "Invalid AZ::Symbol shard index");
            const SymbolTable::Shard& shard = table.m_shards[shardIndex];
            return TableStorageView{
                .m_controls = shard.m_table.m_controls,
                .m_slots = shard.m_table.m_slots,
                .m_capacity = shard.m_table.m_capacity,
                .m_size = shard.m_size,
            };
        }

        static void InitializeTableStorage(
            void* storage,
            const size_t capacity)
        {
            SymbolTable::TableStorage table;
            SymbolTable::InitializeTableStorage(storage, capacity, table);
        }

        [[nodiscard]]
        static SymbolAllocator& GetAllocator(
            SymbolTable& table)
        {
            return table.m_allocator;
        }

        [[nodiscard]]
        static bool CalculateTableStorageSize(
            const size_t capacity,
            size_t& storageSize)
        {
            return SymbolTable::CalculateTableStorageSize(capacity, storageSize);
        }
    };
} // namespace AZ::Internal
