#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(LY_BUILD_DEPENDENCIES
    PUBLIC
        "$<LINK_LIBRARY:FRAMEWORK,Metal>"
        "$<LINK_LIBRARY:FRAMEWORK,CoreGraphics>"
        "$<LINK_LIBRARY:FRAMEWORK,CoreServices>"
        "$<LINK_LIBRARY:FRAMEWORK,QuartzCore>"
)
