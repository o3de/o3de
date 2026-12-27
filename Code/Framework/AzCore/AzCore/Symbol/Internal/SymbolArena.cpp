/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Symbol/Internal/SymbolArena.h>

#include <AzCore/std/algorithm.h>
#include <AzCore/std/createdestroy.h>
#include <AzCore/std/limits.h>

namespace AZ::Internal
{
    SymbolArena::~SymbolArena()
    {
        while (m_currentBlock)
        {
            Block* previousBlock = m_currentBlock->m_previous;
            const size_t blockSize = BlockDataOffset + m_currentBlock->m_capacity;
            m_allocator->Deallocate(m_currentBlock, blockSize);
            m_currentBlock = previousBlock;
        }
    }

    SymbolEntry* SymbolArena::AllocateEntry(
        const AZStd::string_view value,
        const u64 hash)
    {
        if (value.size() > (AZStd::numeric_limits<u32>::max)()
            || value.size() > (AZStd::numeric_limits<size_t>::max)() - sizeof(SymbolEntry) - EntryAlignment)
        {
            return nullptr;
        }

        const size_t entrySize = AlignUp(sizeof(SymbolEntry) + value.size() + 1, EntryAlignment);
        if (!m_currentBlock || m_currentBlock->m_capacity - m_currentBlock->m_used < entrySize)
        {
            Block* newBlock = AllocateBlock(entrySize);
            if (!newBlock)
            {
                return nullptr;
            }
            m_currentBlock = newBlock;
        }

        AZStd::byte* blockData = reinterpret_cast<AZStd::byte*>(m_currentBlock) + BlockDataOffset;
        void* entryMemory = blockData + m_currentBlock->m_used;
        m_currentBlock->m_used += entrySize;

        SymbolEntry* entry = AZStd::construct_at(
            static_cast<SymbolEntry*>(entryMemory),
            SymbolEntry{
                .m_hash = static_cast<u32>(hash),
                .m_size = static_cast<u32>(value.size()),
            });

        char* entryData = reinterpret_cast<char*>(entry + 1);
        if (!value.empty())
        {
            value.copy(entryData, value.size());
        }
        entryData[value.size()] = '\0';
        return entry;
    }

    SymbolArena::Checkpoint SymbolArena::GetCheckpoint() const
    {
        size_t used = 0;
        if (m_currentBlock)
        {
            used = m_currentBlock->m_used;
        }

        return Checkpoint{
            .m_block = m_currentBlock,
            .m_used = used,
            .m_nextBlockCapacity = m_nextBlockCapacity,
        };
    }

    size_t SymbolArena::GetStorageSize() const
    {
        size_t storageSize = 0;
        for (const Block* block = m_currentBlock; block; block = block->m_previous)
        {
            storageSize += BlockDataOffset + block->m_capacity;
        }
        return storageSize;
    }

    void SymbolArena::Rollback(
        const Checkpoint& checkpoint)
    {
        while (m_currentBlock != checkpoint.m_block)
        {
            Block* previousBlock = m_currentBlock->m_previous;
            const size_t blockSize = BlockDataOffset + m_currentBlock->m_capacity;
            m_allocator->Deallocate(m_currentBlock, blockSize);
            m_currentBlock = previousBlock;
        }

        if (m_currentBlock)
        {
            m_currentBlock->m_used = checkpoint.m_used;
        }
        m_nextBlockCapacity = checkpoint.m_nextBlockCapacity;
    }

    SymbolArena::Block* SymbolArena::AllocateBlock(
        const size_t requiredCapacity)
    {
        size_t capacity = m_nextBlockCapacity;
        if (capacity < requiredCapacity)
        {
            capacity = requiredCapacity;
        }

        if (capacity > (AZStd::numeric_limits<size_t>::max)() - BlockDataOffset)
        {
            return nullptr;
        }

        AZ_Assert(m_allocator, "AZ::Symbol arena storage must be configured before allocation");
        const size_t blockSize = BlockDataOffset + capacity;
        void* blockMemory = m_allocator->Allocate(blockSize, EntryAlignment);
        if (!blockMemory)
        {
            return nullptr;
        }

        Block* block = AZStd::construct_at(
            static_cast<Block*>(blockMemory),
            Block{
                .m_previous = m_currentBlock,
                .m_capacity = capacity,
                .m_used = 0,
            });

        if (m_currentBlock)
        {
            // Start each shard with two small blocks, then double from 8 KiB as the table grows.
            m_nextBlockCapacity = AZStd::clamp(2 * m_nextBlockCapacity, size_t{8 * 1024}, MaximumBlockCapacity);
        }

        return block;
    }
} // namespace AZ::Internal
