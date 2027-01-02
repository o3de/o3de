#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(LY_BUILD_FIXUP_BUNDLE TRUE CACHE BOOL "Fix bundles on build (deploys frameworks and calls fixup_bundle)")

set(LY_RUNTIME_DEPENDENCIES_TEMPLATE ${LY_ROOT_FOLDER}/cmake/Platform/Mac/runtime_dependencies_mac.cmake.in)
include(cmake/Platform/Common/RuntimeDependencies_common.cmake)

# Wait for cmake resource copies before signing, including with parallel make.
function(o3de_add_bundle_dependencies target)
    list(APPEND runtime_depends "${target_bundle_content_dir}/Info.plist")
    get_property(resources TARGET ${target} PROPERTY RESOURCE)
    get_property(source_dir TARGET ${target} PROPERTY SOURCE_DIR)
    set(files)
    foreach(resource IN LISTS resources)
        # Xcode compiles asset catalogs. Only track resources that are copied as files.
        if(CMAKE_GENERATOR STREQUAL "Xcode" AND resource MATCHES "\\.xcassets$")
            continue()
        endif()
        cmake_path(GET resource FILENAME name)
        set(destination "${target_bundle_content_dir}/Resources/${name}")
        list(APPEND runtime_depends "${destination}")

        # CMake only tracks the top directory of asset catalogs.
        # Watch membership on each directory and contents on each file.
        cmake_path(ABSOLUTE_PATH resource BASE_DIRECTORY "${source_dir}")
        if(IS_DIRECTORY "${resource}")
            file(GLOB_RECURSE members LIST_DIRECTORIES TRUE RELATIVE "${resource}" "${resource}/*")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${resource}")
            foreach(member IN LISTS members)
                if(IS_DIRECTORY "${resource}/${member}")
                    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${resource}/${member}")
                else()
                    list(APPEND files "${name}/${member}")
                    if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
                        list(APPEND runtime_depends "${resource}/${member}")
                        string(APPEND LY_COPY_COMMANDS
                            "configure_file(\"${resource}/${member}\" \"${destination}/${member}\" COPYONLY)\n"
                        )
                    endif()
                endif()
            endforeach()
        else()
            list(APPEND files "${name}")
        endif()
    endforeach()
    string(PREPEND LY_COPY_COMMANDS "o3de_prune_bundle_resources(\"${files}\")\n")
    return(PROPAGATE runtime_depends LY_COPY_COMMANDS)
endfunction()
