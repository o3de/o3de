#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(LY_BUILD_DEPENDENCIES
    PRIVATE
        "$<LINK_LIBRARY:FRAMEWORK,AppKit>"
        "$<LINK_LIBRARY:FRAMEWORK,GameController>"
        "$<LINK_LIBRARY:FRAMEWORK,Carbon>"
        "$<LINK_LIBRARY:FRAMEWORK,CoreServices>"
        "$<LINK_LIBRARY:FRAMEWORK,CoreGraphics>"
)
