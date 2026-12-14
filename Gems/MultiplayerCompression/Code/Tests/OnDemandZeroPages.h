/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/base.h>

namespace MultiplayerCompressionTests
{
    //! Reserves size bytes whose pages the operating system supplies, zero-filled, only when they are first touched.
    //! Returns nullptr if the memory cannot be reserved.
    char* AllocateOnDemandZeroPages(size_t size);

    //! Releases memory returned by AllocateOnDemandZeroPages for the same size.
    void FreeOnDemandZeroPages(char* data, size_t size);
} // namespace MultiplayerCompressionTests
