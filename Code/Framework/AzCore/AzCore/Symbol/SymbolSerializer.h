/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Symbol/Symbol.h>

namespace AZ
{
    //! Serializes a Symbol as value bytes followed by one trailing NUL.
    //! ObjectStream text escapes percent signs and bytes that XML attributes cannot preserve.
    class AZCORE_API SymbolSerializer final
        : public Serialize::IDataSerializer
    {
    public:
        size_t DataToText(
            IO::GenericStream& input,
            IO::GenericStream& output,
            bool isDataBigEndian) override;

        size_t TextToData(
            const char* text,
            AZ::u32 textVersion,
            IO::GenericStream& stream,
            bool isDataBigEndian) override;

        size_t Save(
            const void* classPtr,
            IO::GenericStream& stream,
            bool isDataBigEndian) override;

        bool Load(
            void* classPtr,
            IO::GenericStream& stream,
            AZ::u32 version,
            bool isDataBigEndian) override;

        bool CompareValueData(
            const void* lhs,
            const void* rhs) override;
    };
} // namespace AZ
