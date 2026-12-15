#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

o3de_find_3rdparty_package(PySide6)

add_library(3rdParty::pyside6 ALIAS 3rdParty::PySide6)
add_library(3rdParty::pyside6::Tools ALIAS PySide6::Tools)
add_executable(3rdParty::pyside6::ShibokenTool ALIAS PySide6::ShibokenTool)
