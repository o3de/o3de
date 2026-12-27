/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */
#pragma once

#include <AzCore/Utils/ScopedValue.h>

namespace AZ::Debug::LogTagInternal
{
    // Only shared within AzCore. A trace dispatch consumes the forwarded tag while its handlers run.
    inline thread_local const char* s_traceTag = nullptr;
    inline thread_local const char* s_handlerTag = nullptr;
}
