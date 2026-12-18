#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

o3de_fetch_content(recastnavigation
    VERSION "1.6.0"
    LICENSE "Zlib"
    URL "https://github.com/recastnavigation/recastnavigation/archive/refs/tags/v1.6.0.tar.gz"
    URL_HASH "d48ca0121962fa0639502c0f56c4e3ae72f98e55d88727225444f500775c0074"
    GIT "https://github.com/recastnavigation/recastnavigation.git"
    GIT_HASH "6dc1667f580357e8a2154c28b7867bea7e8ad3a7"
    NO_ADD_SUBDIR
)
FetchContent_MakeAvailable(recastnavigation)

foreach(component IN ITEMS Recast Detour DetourCrowd DetourTileCache DebugUtils)
    file(COPY
        "${recastnavigation_SOURCE_DIR}/${component}/Include/"
        DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/Include/${component}"
    )
endforeach()

o3de_disable_warnings()

o3de_add_target(
    NAME Recast STATIC
    NAMESPACE 3rdParty::RecastNavigation
    NO_UNITY
    FILES_CMAKE recast_files.cmake
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include/Recast"
)

o3de_add_target(
    NAME Detour STATIC
    NAMESPACE 3rdParty::RecastNavigation
    NO_UNITY
    FILES_CMAKE detour_files.cmake
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include/Detour"
    COMPILE_DEFINITIONS
        PUBLIC DT_POLYREF64
)

o3de_add_target(
    NAME DetourCrowd STATIC
    NAMESPACE 3rdParty::RecastNavigation
    NO_UNITY
    FILES_CMAKE detour_crowd_files.cmake
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include/DetourCrowd"
    BUILD_DEPENDENCIES
        PUBLIC 3rdParty::RecastNavigation::Detour
)

o3de_add_target(
    NAME DetourTileCache STATIC
    NAMESPACE 3rdParty::RecastNavigation
    NO_UNITY
    FILES_CMAKE detour_tile_cache_files.cmake
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include/DetourTileCache"
    BUILD_DEPENDENCIES
        PUBLIC 3rdParty::RecastNavigation::Detour
)

o3de_add_target(
    NAME DebugUtils STATIC
    NAMESPACE 3rdParty::RecastNavigation
    NO_UNITY
    FILES_CMAKE debug_utils_files.cmake
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include/DebugUtils"
    BUILD_DEPENDENCIES
        PUBLIC
            3rdParty::RecastNavigation::Recast
            3rdParty::RecastNavigation::Detour
            3rdParty::RecastNavigation::DetourTileCache
)

set_target_properties(Recast Detour DetourCrowd DetourTileCache DebugUtils PROPERTIES
    DEBUG_POSTFIX -d
    POSITION_INDEPENDENT_CODE ON
    SYSTEM TRUE
)

foreach(target IN ITEMS Recast Detour DetourCrowd DetourTileCache DebugUtils)
    add_library(3rdParty::${target} ALIAS ${target})
    add_library(RecastNavigation::${target} ALIAS ${target})
endforeach()

o3de_install_files(
    FILES
        LICENSE.txt
        PackageInfo.json
    DESTINATION Code/3rdParty/recastnavigation
)
