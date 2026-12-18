#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

include_guard(DIRECTORY)

#! get_default_third_party_folder: Stores the default 3rdParty directory into the supplied output variable
#
# \arg:output_third_party_path name of the variable to receive the default 3rdParty directory
# It defaults to the ~/.o3de/3rdParty directory
function(get_default_third_party_folder output_third_party_path)

    # 1. Highest priority, cache variable, that will override the value of any of the cases below
    # 2. if defined in an env variable, take it from there
    if(DEFINED ENV{O3DE_3RDPARTY_PATH})
        set(${output_third_party_path} "$ENV{O3DE_3RDPARTY_PATH}" PARENT_SCOPE)
        return()
    endif()
    if(DEFINED ENV{LY_3RDPARTY_PATH})
        set(${output_third_party_path} "$ENV{LY_3RDPARTY_PATH}" PARENT_SCOPE)
        return()
    endif()

    # 3. If defined in the o3de_manifest.json, take it from there
    cmake_path(SET home_directory "$ENV{USERPROFILE}") # Windows
    if(NOT IS_DIRECTORY "${home_directory}")
        cmake_path(SET home_directory "$ENV{HOME}") # Unix
        if(NOT IS_DIRECTORY "${home_directory}")
            return()
        endif()
    endif()

    set(manifest_path "${home_directory}/.o3de/o3de_manifest.json")
    if(EXISTS "${manifest_path}")
        file(READ "${manifest_path}" manifest_json)
        string(JSON default_third_party_folder ERROR_VARIABLE json_error GET "${manifest_json}" default_third_party_folder)
        if(NOT json_error)
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest_path}")
            set(${output_third_party_path} "${default_third_party_folder}" PARENT_SCOPE)
            return()
        endif()
    endif()

    # 4. Lowest priority, use the home directory as the location for 3rdparty
    set(${output_third_party_path} "${home_directory}/.o3de/3rdParty" PARENT_SCOPE)

endfunction()

get_default_third_party_folder(o3de_default_third_party_path)
o3de_set_alias(O3DE_3RDPARTY_PATH LY_3RDPARTY_PATH)
set(O3DE_3RDPARTY_PATH "${o3de_default_third_party_path}" CACHE PATH "Path to the 3rdParty folder")

if(O3DE_3RDPARTY_PATH)
    file(TO_CMAKE_PATH "${O3DE_3RDPARTY_PATH}" O3DE_3RDPARTY_PATH)
    if(CMAKE_SCRIPT_MODE_FILE)
        cmake_path(NORMAL_PATH O3DE_3RDPARTY_PATH)
    endif()
endif()
