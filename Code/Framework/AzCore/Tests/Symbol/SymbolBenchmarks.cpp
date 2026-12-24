/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#ifdef HAVE_BENCHMARK

#include <AzCore/Name/Name.h>
#include <AzCore/Name/NameDictionary.h>
#include <AzCore/std/containers/array.h>
#include <AzCore/std/string/string.h>
#include <AzCore/Symbol/Internal/SymbolAllocator.h>
#include <AzCore/Symbol/Internal/SymbolTable.h>
#include <AzCore/Symbol/Symbol.h>

#include <benchmark/benchmark.h>

namespace AZ::SymbolBenchmarks
{
    namespace
    {
        // Representative identifiers with varying lengths and shared prefixes.
        constexpr auto LookupNames = AZStd::to_array<AZStd::string_view>({
            "baseColor.color",
            "baseColor.factor",
            "baseColor.textureMap",
            "m_baseColor",
            "m_baseColorFactor",
            "s_vertexCount",
            "s_targetPositionOffset",
            "s_targetNormalOffset",
            "s_targetTangentOffset",
            "s_targetBitangentOffset",
            "s_min",
            "s_max",
            "s_accumulatedDeltaIntegerEncoding",
            "s_weight",
        });

        void CachedLiteral(
            benchmark::State& state)
        {
            benchmark::DoNotOptimize("s_vertexCount"_sym);
            for ([[maybe_unused]] auto iteration : state)
            {
                benchmark::DoNotOptimize("s_vertexCount"_sym);
            }
        }

        BENCHMARK(CachedLiteral)->UseRealTime();

        void RotatingHits(
            benchmark::State& state)
        {
            for (const auto& name : LookupNames)
            {
                benchmark::DoNotOptimize(Symbol{name});
            }
            for ([[maybe_unused]] auto iteration : state)
            {
                for (const auto& name : LookupNames)
                {
                    benchmark::DoNotOptimize(Symbol{name});
                }
            }
            state.SetItemsProcessed(state.iterations() * LookupNames.size());
        }

        BENCHMARK(RotatingHits)->Threads(1)->Threads(8)->Threads(32)->UseRealTime();

        void NameRotatingHits(
            benchmark::State& state)
        {
            NameDictionary dictionary;
            AZStd::array<Name, LookupNames.size()> retained;
            for (size_t index = 0; index < retained.size(); ++index)
            {
                retained[index] = Name{LookupNames[index], dictionary};
            }
            for ([[maybe_unused]] auto iteration : state)
            {
                for (const auto& name : LookupNames)
                {
                    benchmark::DoNotOptimize(Name{name, dictionary});
                }
            }
            state.SetItemsProcessed(state.iterations() * retained.size());
        }

        BENCHMARK(NameRotatingHits)->UseRealTime();

        void FindMiss(
            benchmark::State& state)
        {
            for ([[maybe_unused]] auto iteration : state)
            {
                benchmark::DoNotOptimize(Symbol::Find("SymbolBenchmarks.Unregistered"));
            }
        }

        BENCHMARK(FindMiss)->UseRealTime();

        void LongHit(
            benchmark::State& state)
        {
            const AZStd::string text(static_cast<size_t>(state.range(0)), 'v');
            benchmark::DoNotOptimize(Symbol{text});
            for ([[maybe_unused]] auto iteration : state)
            {
                benchmark::DoNotOptimize(Symbol{text});
            }
            state.SetBytesProcessed(state.iterations() * text.size());
        }

        BENCHMARK(LongHit)->Arg(1023)->Arg(32768)->UseRealTime();

        void InsertBatch(
            benchmark::State& state)
        {
            AZStd::array<AZStd::string, 2048> names;
            for (size_t index = 0; index < names.size(); ++index)
            {
                names[index] = AZStd::string::format("SymbolBenchmarks.Material.%zu", index);
            }
            for ([[maybe_unused]] auto iteration : state)
            {
                state.PauseTiming();
                {
                    Internal::SymbolAllocator allocator;
                    Internal::SymbolTable table{allocator};
                    state.ResumeTiming();
                    for (const auto& name : names)
                    {
                        benchmark::DoNotOptimize(table.TryIntern(name));
                    }
                    state.PauseTiming();
                }
                state.ResumeTiming();
            }
            state.SetItemsProcessed(state.iterations() * names.size());
        }

        BENCHMARK(InsertBatch)->UseRealTime();
    }
}

#endif
