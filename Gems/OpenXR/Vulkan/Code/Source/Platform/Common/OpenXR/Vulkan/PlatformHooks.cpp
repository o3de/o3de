/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <OpenXR/Vulkan/PlatformHooks.h>

namespace OpenXR::Vulkan::Platform
{
    bool InitializeLoader()
    {
        return true;
    }

    void BeginFrameInternal()
    {
    }

    void EndFrameInternal()
    {
    }

    void PostFrameInternal()
    {
    }
}
