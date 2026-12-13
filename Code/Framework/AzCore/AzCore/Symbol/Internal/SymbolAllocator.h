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
#include <AzCore/std/parallel/atomic.h>
#include <AzCore/Symbol/Internal/SymbolPlatform.h>

namespace AZ::Internal
{
    //! Accounts for every requested dynamically allocated byte owned by one SymbolTable.
    class SymbolStorageBudget final
    {
    public:
        explicit SymbolStorageBudget(
            const size_t limit)
            : m_limit{limit}
        {
        }

        AZ_DISABLE_COPY_MOVE(SymbolStorageBudget);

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

        [[nodiscard]]
        size_t GetUsed() const
        {
            return m_used.load(AZStd::memory_order_acquire);
        }

        [[nodiscard]]
        size_t GetLimit() const
        {
            return m_limit;
        }

    private:
        const size_t m_limit;
        AZStd::atomic<size_t> m_used{0};
    };

    //! Shares one byte budget across all arena blocks and shard indexes in a symbol table.
    class SymbolAllocator final
    {
    public:
        explicit SymbolAllocator(
            const size_t limit)
            : m_budget{limit}
        {
        }

        template<auto AllocateStorage = AllocateSymbolStorage>
        [[nodiscard]]
        void* Allocate(
            const size_t size,
            const size_t alignment)
        {
            if (!m_budget.TryReserve(size))
            {
                return nullptr;
            }

            if (void* storage = AllocateStorage(size, alignment))
            {
                return storage;
            }

            m_budget.Release(size);
            return nullptr;
        }

        void Deallocate(
            void* address,
            const size_t size)
        {
            FreeSymbolStorage(address);
            m_budget.Release(size);
        }

        [[nodiscard]]
        const SymbolStorageBudget& GetBudget() const
        {
            return m_budget;
        }

    private:
        SymbolStorageBudget m_budget;
    };
} // namespace AZ::Internal
