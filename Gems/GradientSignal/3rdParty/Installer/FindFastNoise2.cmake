#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

if (TARGET 3rdParty::FastNoise2)
    return()
endif()

set(FASTNOISE2_GIT_REPO "https://github.com/Auburn/FastNoise2.git")
message(STATUS "GradientSignal Gem uses ${FASTNOISE2_GIT_REPO} version v1.1.1 (License: MIT)")

set(BASE_LIBRARY_FOLDER "${LY_ROOT_FOLDER}/lib/${PAL_PLATFORM_NAME}")

add_library(3rdParty::FastNoise2 STATIC IMPORTED GLOBAL)

set_target_properties(3rdParty::FastNoise2
    PROPERTIES
    IMPORTED_LOCATION         "${BASE_LIBRARY_FOLDER}/profile/${CMAKE_STATIC_LIBRARY_PREFIX}FastNoise2${CMAKE_STATIC_LIBRARY_SUFFIX}"
    IMPORTED_LOCATION_DEBUG   "${BASE_LIBRARY_FOLDER}/debug/${CMAKE_STATIC_LIBRARY_PREFIX}FastNoise2${CMAKE_STATIC_LIBRARY_SUFFIX}"
    IMPORTED_LOCATION_RELEASE "${BASE_LIBRARY_FOLDER}/release/${CMAKE_STATIC_LIBRARY_PREFIX}FastNoise2${CMAKE_STATIC_LIBRARY_SUFFIX}")
ly_target_include_system_directories(TARGET 3rdParty::FastNoise2
    INTERFACE
        "${LY_ROOT_FOLDER}/Include/FastNoise2")

# notify O3DE That we have satisfied the RecastNavigation find_package requirements.
set(FastNoise2_FOUND TRUE)
