#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

find_package(Qt6GuiPrivate CONFIG REQUIRED GLOBAL
    PATHS "${QT_PATH}/lib/cmake/Qt6GuiPrivate"
    NO_DEFAULT_PATH
)

set(LY_BUILD_DEPENDENCIES
    PRIVATE
        Qt6::GuiPrivate
        "$<LINK_LIBRARY:FRAMEWORK,IOKit>"
        "$<LINK_LIBRARY:FRAMEWORK,AppKit>"
)
