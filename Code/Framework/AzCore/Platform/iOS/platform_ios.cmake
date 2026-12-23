#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(LY_BUILD_DEPENDENCIES
    PRIVATE
        "$<LINK_LIBRARY:FRAMEWORK,Foundation>"
)

if(NOT LY_MONOLITHIC_GAME)
    list(APPEND LY_BUILD_DEPENDENCIES "$<LINK_LIBRARY:FRAMEWORK,UIKit>")
endif()
