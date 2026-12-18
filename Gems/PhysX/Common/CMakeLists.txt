#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_gem_setup("PhysXCommon")

add_subdirectory(Code)

if(PAL_TRAIT_BUILD_HOST_TOOLS)
    o3de_create_alias(NAME ${gem_name}.Builders NAMESPACE Gem)
endif()
