#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

o3de_fetch_content(openmesh
    VERSION "11.0.0"
    LICENSE "BSD-3-Clause"
    URL "https://github.com/o3de/openmesh/archive/8078b5bd01b568e61c6b8dd84af8673e7d9e6cae.tar.gz"
    URL_HASH "116d895f04294acaec75ec96179aab98952467155b2ccf987473339a318be47f"
    GIT "https://github.com/o3de/openmesh.git"
    GIT_HASH "8078b5bd01b568e61c6b8dd84af8673e7d9e6cae"
    NO_ADD_SUBDIR
)
FetchContent_MakeAvailable(openmesh)

file(COPY
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools"
    DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/Include/OpenMesh"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hh"
)

o3de_disable_warnings()

if(WIN32)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

o3de_add_target(
    NAME OpenMesh STATIC
    NAMESPACE 3rdParty
    NO_UNITY
    FILES_CMAKE files.cmake
    OUTPUT_NAME OpenMeshCore
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include"
    COMPILE_DEFINITIONS
        PRIVATE INCLUDE_TEMPLATES
        PUBLIC $<$<PLATFORM_ID:Windows>:_USE_MATH_DEFINES>
)

o3de_add_target(
    NAME OpenMeshTools STATIC
    NAMESPACE 3rdParty
    NO_UNITY
    FILES_CMAKE tools_files.cmake
    INCLUDE_DIRECTORIES
        PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Include"
    COMPILE_DEFINITIONS
        PRIVATE INCLUDE_TEMPLATES
    BUILD_DEPENDENCIES
        PUBLIC 3rdParty::OpenMesh
)

add_library(OpenMeshCore ALIAS OpenMesh)

set_target_properties(OpenMesh OpenMeshTools PROPERTIES
    DEBUG_POSTFIX d
    POSITION_INDEPENDENT_CODE ON
    SYSTEM TRUE
)

o3de_enable_exceptions(OpenMesh PUBLIC)

if(O3DE_COMPILE_OPTION_EXPORT_SYMBOLS)
    target_compile_options(OpenMesh ${O3DE_COMPILE_OPTION_EXPORT_SYMBOLS})
    target_compile_options(OpenMeshTools ${O3DE_COMPILE_OPTION_EXPORT_SYMBOLS})
endif()

o3de_install_files(
    FILES
        LICENSE.txt
        PackageInfo.json
    DESTINATION Code/3rdParty/openmesh
)
