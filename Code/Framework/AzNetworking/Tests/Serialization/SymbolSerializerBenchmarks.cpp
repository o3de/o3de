/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#ifdef HAVE_BENCHMARK

#include <AzNetworking/Serialization/NetworkInputSerializer.h>
#include <AzNetworking/Serialization/NetworkOutputSerializer.h>

#include <AzCore/Symbol/Symbol.h>
#include <AzCore/std/containers/array.h>

#include <benchmark/benchmark.h>

namespace UnitTest
{
    static void BM_SymbolSerializerRaw(
        benchmark::State& state)
    {
        const AZ::Symbol symbol{AZStd::string_view{"Benchmark.Symbol.Component.Property"}};
        AZStd::array<AZ::u8, 2048> buffer;

        for ([[maybe_unused]] auto iteration : state)
        {
            AZ::Symbol serializedSymbol = symbol;
            AzNetworking::NetworkInputSerializer serializer(buffer.data(), static_cast<AZ::u32>(buffer.size()));
            benchmark::DoNotOptimize(static_cast<AzNetworking::ISerializer&>(serializer).Serialize(serializedSymbol, "Symbol"));
        }
        state.SetItemsProcessed(state.iterations());
    }
    BENCHMARK(BM_SymbolSerializerRaw);

    static void BM_SymbolSerializerRawReadKnownChanged(
        benchmark::State& state)
    {
        AZ::Symbol source{"Benchmark.Symbol.Component.Property"};
        const AZ::Symbol previous{"Benchmark.Symbol.Component.Previous"};
        AZStd::array<AZ::u8, 2048> buffer;
        AzNetworking::NetworkInputSerializer writer(buffer.data(), static_cast<AZ::u32>(buffer.size()));
        if (!static_cast<AzNetworking::ISerializer&>(writer).Serialize(source, "Symbol"))
        {
            state.SkipWithError("Could not encode the source Symbol");
            return;
        }
        const AZ::u32 encodedSize = writer.GetSize();

        AZ::Symbol destination;
        for ([[maybe_unused]] auto iteration : state)
        {
            destination = previous;
            AzNetworking::NetworkOutputSerializer reader(buffer.data(), encodedSize);
            if (!static_cast<AzNetworking::ISerializer&>(reader).Serialize(destination, "Symbol"))
            {
                state.SkipWithError("Could not decode the source Symbol");
                return;
            }
            benchmark::DoNotOptimize(destination);
        }
        if (destination != source)
        {
            state.SkipWithError("The decoded Symbol must match the source");
        }
        state.SetItemsProcessed(state.iterations());
    }
    BENCHMARK(BM_SymbolSerializerRawReadKnownChanged);
} // namespace UnitTest

#endif
