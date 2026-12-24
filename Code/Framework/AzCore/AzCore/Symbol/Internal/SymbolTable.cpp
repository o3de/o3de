/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Symbol/Internal/SymbolTable.h>

#include <AzCore/std/bit.h>
#include <AzCore/std/containers/fixed_vector.h>
#include <AzCore/std/createdestroy.h>
#include <AzCore/std/limits.h>
#include <AzCore/std/parallel/lock.h>
#include <AzCore/std/string/string_view.h>
#include <AzCore/Symbol/Internal/SymbolGroup.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>
#include <AzCore/Symbol/Symbol.h>
#include <AzCore/Utils/NoDestructor.h>

#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <intrin.h>
#endif

#include <xxhash.h>

namespace AZ::Internal
{
    namespace
    {
        constexpr size_t SymbolTableInvalidSlot = static_cast<size_t>(-1);
        constexpr size_t SymbolTableStorageAlignment = SymbolGroup::Width;

        static_assert(SymbolGroup::Width != 0 && (SymbolGroup::Width & (SymbolGroup::Width - 1)) == 0);
        static_assert(alignof(SymbolEntry*) <= SymbolGroup::Width);
        static_assert(SymbolGroup::Width % alignof(SymbolEntry*) == 0);

        [[nodiscard]]
        u64 HashSymbolValue(
            const AZStd::string_view value)
        {
            return XXH3_64bits(value.data(), value.size());
        }

        [[nodiscard]]
        bool EntriesMatch(
            const SymbolEntry& entry,
            const AZStd::string_view value,
            const u64 hash)
        {
            if (entry.m_hash != static_cast<u32>(hash) || entry.m_size != value.size())
            {
                return false;
            }
            return AZStd::char_traits<char>::compare(entry.GetData(), value.data(), value.size()) == 0;
        }

        // Steps 0, 1, 2, ... visit every group once when the group count is a power of two.
        [[nodiscard]]
        size_t NextProbeGroup(
            const size_t group,
            const size_t step,
            const size_t groupCount)
        {
            return (group + step) & (groupCount - 1);
        }

        [[nodiscard]]
        size_t FirstSetLane(
            const u16 mask)
        {
            AZ_Assert(mask != 0, "Cannot select a lane from an empty AZ::Symbol mask");
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
            unsigned long lane = 0;
            _BitScanForward(&lane, mask);
            // ReSharper disable once CppRedundantCastExpression
            return static_cast<size_t>(lane);
#else
            return static_cast<size_t>(AZStd::countr_zero(static_cast<unsigned int>(mask)));
#endif
        }
    } // namespace

    SymbolAllocator& SymbolAllocator::Instance()
    {
        static AZ::NoDestructor<SymbolAllocator> instance{SymbolStorageLimit};
        return instance.Get();
    }

    SymbolTable::SymbolTable(
        SymbolAllocator& allocator)
        : m_allocator{allocator}
    {
        for (Shard& shard : m_shards)
        {
            shard.m_arena.SetAllocator(m_allocator);
        }
    }

    SymbolTable::~SymbolTable()
    {
        for (Shard& shard : m_shards)
        {
            ReleaseTableStorage(shard.m_table);
        }
    }

    SymbolTable& SymbolTable::Instance()
    {
        static AZ::NoDestructor<SymbolTable> instance{SymbolAllocator::Instance()};
        return instance.Get();
    }

    const SymbolEntry* SymbolTable::Intern(
        const AZStd::string_view value)
    {
        if (value.empty())
        {
            return nullptr;
        }
        if (!IsSymbolValueSizeAllowed(value.size()))
        {
            return nullptr;
        }

        const u64 hash = HashSymbolValue(value);
        return TryInternWithHash(value, hash);
    }

    const SymbolEntry* SymbolTable::TryIntern(
        const AZStd::string_view value)
    {
        if (value.empty())
        {
            return nullptr;
        }
        if (!IsSymbolValueSizeAllowed(value.size()))
        {
            return nullptr;
        }

        const u64 hash = HashSymbolValue(value);
        const HashParts hashParts = SplitHash(hash);
        Shard& shard = m_shards[hashParts.m_shardIndex];
        {
            AZStd::lock_guard lock(shard.m_mutex);
            if (shard.m_table.m_controls)
            {
                if (const SymbolEntry* entry = Probe(shard.m_table, value, hash).m_entry)
                {
                    return entry;
                }
            }
        }

        // Validate outside the shard lock to avoid blocking lookups during the UTF-8 scan.
        // TryInternWithHash probes again under the lock because another thread may have inserted the value.
        if (!Symbol::IsValid(value))
        {
            return nullptr;
        }

        return TryInternWithHash(value, hash);
    }

    const SymbolEntry* SymbolTable::Find(
        const AZStd::string_view value) const
    {
        if (value.empty() || !IsSymbolValueSizeAllowed(value.size()))
        {
            return nullptr;
        }
        return FindWithHash(value, HashSymbolValue(value));
    }

    SymbolStorageStats SymbolTable::GetStorageStats() const
    {
        AZStd::fixed_vector<AZStd::unique_lock<AZStd::mutex>, ShardCount> locks;
        for (size_t shardIndex = 0; shardIndex < ShardCount; ++shardIndex)
        {
            locks.emplace_back(m_shards[shardIndex].m_mutex);
        }

        SymbolStorageStats stats{
            .m_used = m_allocator.NumAllocatedBytes(),
            .m_limit = m_allocator.max_size(),
        };
        for (const Shard& shard : m_shards)
        {
            stats.m_arenaSize += shard.m_arena.GetStorageSize();
            stats.m_entryCount += shard.m_size;
            if (shard.m_table.m_controls)
            {
                size_t storageSize = 0;
                AZ_Verify(
                    CalculateTableStorageSize(shard.m_table.m_capacity, storageSize),
                    "Invalid AZ::Symbol table storage size");
                stats.m_tableSize += storageSize;
            }
        }
        return stats;
    }

    SymbolTable::HashParts SymbolTable::SplitHash(
        const u64 hash)
    {
        constexpr u64 FingerprintMask = (u64{1} << FingerprintBitCount) - 1;
        constexpr u64 PlacementMask = (u64{1} << PlacementBitCount) - 1;
        const u64 h1 = hash >> FingerprintBitCount;
        return HashParts{
            .m_h2 = static_cast<u8>(hash & FingerprintMask),
            .m_shardIndex = static_cast<size_t>(h1 >> PlacementBitCount),
            .m_placement = h1 & PlacementMask,
        };
    }

    SymbolTable::ProbeResult SymbolTable::Probe(
        const TableStorage& table,
        const AZStd::string_view value,
        const u64 hash)
    {
        const HashParts hashParts = SplitHash(hash);
        const size_t groupCount = table.m_capacity / SymbolGroup::Width;
        size_t group = static_cast<size_t>(hashParts.m_placement);
        for (size_t step = 0; step < groupCount; ++step)
        {
            group = NextProbeGroup(group, step, groupCount);
            const size_t groupStart = group * SymbolGroup::Width;
            const SymbolGroupMasks masks = SymbolGroup::Match(table.m_controls + groupStart, hashParts.m_h2);

            u16 matchingLanes = masks.m_matches;
            while (matchingLanes != 0)
            {
                const size_t lane = FirstSetLane(matchingLanes);
                matchingLanes &= static_cast<u16>(matchingLanes - 1);

                const SymbolEntry* entry = table.m_slots[groupStart + lane];
                AZ_Assert(entry, "Occupied AZ::Symbol control has no entry");
                if (entry && EntriesMatch(*entry, value, hash))
                {
                    return ProbeResult{
                        .m_entry = entry,
                        .m_emptySlot = SymbolTableInvalidSlot,
                    };
                }
            }

            if (masks.m_empty != 0)
            {
                return ProbeResult{
                    .m_entry = nullptr,
                    .m_emptySlot = groupStart + FirstSetLane(masks.m_empty),
                };
            }
        }
        return ProbeResult{};
    }

    size_t SymbolTable::FindEmptySlot(
        const TableStorage& table,
        const u64 placement)
    {
        const size_t groupCount = table.m_capacity / SymbolGroup::Width;
        size_t group = static_cast<size_t>(placement);
        for (size_t step = 0; step < groupCount; ++step)
        {
            group = NextProbeGroup(group, step, groupCount);
            const size_t groupStart = group * SymbolGroup::Width;
            if (const u16 emptyLanes = SymbolGroup::MatchEmpty(table.m_controls + groupStart))
            {
                return groupStart + FirstSetLane(emptyLanes);
            }
        }
        return SymbolTableInvalidSlot;
    }

    const SymbolEntry* SymbolTable::TryInternWithHash(
        const AZStd::string_view value,
        const u64 hash)
    {
        const HashParts hashParts = SplitHash(hash);
        Shard& shard = m_shards[hashParts.m_shardIndex];

        AZStd::lock_guard lock(shard.m_mutex);
        ProbeResult result;
        if (shard.m_table.m_controls)
        {
            result = Probe(shard.m_table, value, hash);
            if (result.m_entry)
            {
                return result.m_entry;
            }
        }

        const SymbolArena::Checkpoint arenaCheckpoint = shard.m_arena.GetCheckpoint();
        const SymbolEntry* entry = shard.m_arena.AllocateEntry(value, hash);
        if (!entry)
        {
            return nullptr;
        }

        if (!shard.m_table.m_controls)
        {
            if (!InitializeShard(shard))
            {
                shard.m_arena.Rollback(arenaCheckpoint);
                return nullptr;
            }
            result.m_emptySlot = FindEmptySlot(shard.m_table, hashParts.m_placement);
        }

        if (shard.m_size >= shard.m_table.m_capacity - shard.m_table.m_capacity / 8)
        {
            if (!Resize(shard))
            {
                shard.m_arena.Rollback(arenaCheckpoint);
                return nullptr;
            }
            result.m_emptySlot = FindEmptySlot(shard.m_table, hashParts.m_placement);
        }

        if (result.m_emptySlot == SymbolTableInvalidSlot)
        {
            shard.m_arena.Rollback(arenaCheckpoint);
            return nullptr;
        }

        shard.m_table.m_slots[result.m_emptySlot] = entry;
        shard.m_table.m_controls[result.m_emptySlot] = hashParts.m_h2;
        ++shard.m_size;
        return entry;
    }

    const SymbolEntry* SymbolTable::FindWithHash(
        const AZStd::string_view value,
        const u64 hash) const
    {
        const HashParts hashParts = SplitHash(hash);
        const Shard& shard = m_shards[hashParts.m_shardIndex];

        AZStd::lock_guard lock(shard.m_mutex);
        if (!shard.m_table.m_controls)
        {
            return nullptr;
        }
        return Probe(shard.m_table, value, hash).m_entry;
    }

    bool SymbolTable::AllocateTableStorage(
        const size_t capacity,
        TableStorage& table)
    {
        size_t storageSize = 0;
        if (capacity < SymbolGroup::Width
            || capacity % SymbolGroup::Width != 0
            || !CalculateTableStorageSize(capacity, storageSize))
        {
            return false;
        }

        if (void* storage = m_allocator.Allocate(storageSize, SymbolTableStorageAlignment))
        {
            InitializeTableStorage(storage, capacity, table);
            return true;
        }
        return false;
    }

    void SymbolTable::InitializeTableStorage(
        void* storage,
        const size_t capacity,
        TableStorage& table)
    {
        u8* controls = static_cast<u8*>(storage);
        const SymbolEntry** slots = reinterpret_cast<const SymbolEntry**>(controls + capacity);
        AZStd::fill_n(controls, capacity, SymbolGroupEmptyControl);
        AZStd::uninitialized_default_construct_n(slots, capacity);
        table = TableStorage{
            .m_controls = controls,
            .m_slots = slots,
            .m_capacity = capacity,
        };
    }

    void SymbolTable::ReleaseTableStorage(
        TableStorage& table)
    {
        if (!table.m_controls)
        {
            return;
        }

        size_t storageSize = 0;
        AZ_Verify(CalculateTableStorageSize(table.m_capacity, storageSize), "Invalid AZ::Symbol table storage size");
        m_allocator.Deallocate(table.m_controls, storageSize);
        table = {};
    }

    bool SymbolTable::InitializeShard(
        Shard& shard)
    {
        return AllocateTableStorage(InitialCapacity, shard.m_table);
    }

    bool SymbolTable::Resize(
        Shard& shard)
    {
        const size_t oldCapacity = shard.m_table.m_capacity;
        if (oldCapacity > (AZStd::numeric_limits<size_t>::max)() / 2)
        {
            return false;
        }

        TableStorage replacement;
        if (!AllocateTableStorage(oldCapacity * 2, replacement))
        {
            return false;
        }

        for (size_t slot = 0; slot < oldCapacity; ++slot)
        {
            if (shard.m_table.m_controls[slot] != SymbolGroupEmptyControl)
            {
                InsertExisting(replacement, shard.m_table.m_slots[slot]);
            }
        }

        TableStorage oldTable = shard.m_table;
        shard.m_table = replacement;
        ReleaseTableStorage(oldTable);
        return true;
    }

    u64 SymbolTable::HashForReinsertion(
        const SymbolEntry& entry,
        const size_t capacity)
    {
        constexpr u64 CachedGroupCount = u64{1} << (AZStd::numeric_limits<u32>::digits - FingerprintBitCount);
        if (capacity / SymbolGroup::Width > CachedGroupCount)
        {
            // An unbounded private table can address groups beyond the cached placement bits.
            return HashSymbolValue({entry.GetData(), entry.m_size});
        }
        return entry.m_hash;
    }

    void SymbolTable::InsertExisting(
        TableStorage& table,
        const SymbolEntry* entry)
    {
        const u64 hash = HashForReinsertion(*entry, table.m_capacity);
        const HashParts hashParts = SplitHash(hash);
        // Each entry is unique and moves exactly once into the replacement table.
        const size_t slot = FindEmptySlot(table, hashParts.m_placement);
        AZ_Assert(
            slot < table.m_capacity && table.m_controls[slot] == SymbolGroupEmptyControl,
            "Invalid AZ::Symbol rehash result");
        table.m_slots[slot] = entry;
        table.m_controls[slot] = hashParts.m_h2;
    }

    bool SymbolTable::CalculateTableStorageSize(
        const size_t capacity,
        size_t& storageSize)
    {
        if (capacity > (AZStd::numeric_limits<size_t>::max)() / sizeof(SymbolEntry*))
        {
            return false;
        }

        const size_t slotsSize = capacity * sizeof(SymbolEntry*);
        if (capacity > (AZStd::numeric_limits<size_t>::max)() - slotsSize)
        {
            return false;
        }

        storageSize = capacity + slotsSize;
        return true;
    }

    SymbolStorageStats GetSymbolStorageStats()
    {
        return SymbolTable::Instance().GetStorageStats();
    }
} // namespace AZ::Internal
