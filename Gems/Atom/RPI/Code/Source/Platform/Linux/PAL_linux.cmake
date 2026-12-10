#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set (PAL_TRAIT_BUILD_ATOM_RPI_ASSETS_SUPPORTED TRUE)

# Intel's masked occlusion culling uses x86 SIMD intrinsics.
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    set (PAL_TRAIT_BUILD_ATOM_RPI_MASKED_OCCLUSION_CULLING_SUPPORTED TRUE)
else()
    set (PAL_TRAIT_BUILD_ATOM_RPI_MASKED_OCCLUSION_CULLING_SUPPORTED FALSE)
endif()
