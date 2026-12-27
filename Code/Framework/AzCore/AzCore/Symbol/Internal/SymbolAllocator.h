/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>
#include <AzCore/Debug/Trace.h>
#include <AzCore/Memory/IAllocator.h>
#include <AzCore/std/parallel/atomic.h>
#include <AzCore/Symbol/Internal/SymbolPlatform.h>
#include <AzCore/Symbol/Internal/SymbolStorage.h>

namespace AZ::Internal
{
    //! Shares one byte budget across all arena blocks and shard indexes in a symbol table.
    //! IAllocator exposes the budget for reporting. Storage requires sized block operations.
    class SymbolAllocator final
        : public IAllocator
    {
    public:
        explicit SymbolAllocator(
            const size_t limit = SymbolStorageLimit)
            : m_limit{limit}
        {
        }

        [[nodiscard]]
        static SymbolAllocator& Instance();

        template<auto AllocateStorage = AllocateSymbolStorage>
        [[nodiscard]]
        void* Allocate(
            const size_t size,
            const size_t alignment)
        {
            if (!TryReserve(size))
            {
                return nullptr;
            }

            if (void* storage = AllocateStorage(size, alignment))
            {
                return storage;
            }

            Release(size);
            return nullptr;
        }

        void Deallocate(
            void* address,
            const size_t size)
        {
            FreeSymbolStorage(address);
            Release(size);
        }

        const char* GetName() const override
        {
            return "SymbolAllocator";
        }

        AllocatorDebugConfig GetDebugConfig() override
        {
            return AllocatorDebugConfig()
                .ExcludeFromLeakDetection();
        }

        size_type NumAllocatedBytes() const override
        {
            return m_used.load(AZStd::memory_order_acquire);
        }

        size_type max_size() const override
        {
            return m_limit;
        }

    private:
        [[nodiscard]]
        bool TryReserve(
            const size_t size)
        {
            size_t used = m_used.load(AZStd::memory_order_relaxed);
            while (used <= m_limit && size <= m_limit - used)
            {
                if (m_used.compare_exchange_weak(used, used + size, AZStd::memory_order_acq_rel, AZStd::memory_order_relaxed))
                {
                    return true;
                }
            }
            return false;
        }

        void Release(
            const size_t size)
        {
            [[maybe_unused]] const size_t previous = m_used.fetch_sub(size, AZStd::memory_order_acq_rel);
            AZ_Assert(previous >= size, "AZ::Symbol storage accounting underflow");
        }

        AllocateAddress allocate(
            size_type,
            align_type) override
        {
            AZ_Assert(false, "Unsupported!");
            return {};
        }

        size_type deallocate(
            pointer,
            size_type,
            align_type) override
        {
            AZ_Assert(false, "Unsupported!");
            return 0;
        }

        AllocateAddress reallocate(
            pointer,
            size_type,
            align_type) override
        {
            AZ_Assert(false, "Unsupported!");
            return {};
        }

        size_type get_allocated_size(
            pointer,
            align_type) const override
        {
            AZ_Assert(false, "Unsupported!");
            return 0;
        }

        const size_t m_limit;
        AZStd::atomic<size_t> m_used{0};
    };
} // namespace AZ::Internal
