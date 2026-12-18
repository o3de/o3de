#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

#! o3de_setup_runtime_dependencies_copy_function_override: Linux-specific copy function to handle RPATH fixes
set(ly_copy_template [[
function(o3de_copy source_files relative_target_directory)
    set(options)
    set(oneValueArgs TARGET_FILE_DIR SOURCE_TYPE SOURCE_GEM_MODULE)
    set(multiValueArgs)
    cmake_parse_arguments(arg "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
    set(target_file_dir "${arg_TARGET_FILE_DIR}")
    set(source_type "${arg_SOURCE_TYPE}")
    set(source_is_gem "${arg_SOURCE_GEM_MODULE}")

    # Create the full path to the target directory
    cmake_path(APPEND target_directory "${target_file_dir}" "${relative_target_directory}")

    foreach(source_file IN LISTS source_files)
        cmake_path(GET source_file FILENAME target_filename)
        cmake_path(APPEND full_target_directory "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}" "${target_directory}")
        cmake_path(APPEND target_file "${full_target_directory}" "${target_filename}")
        if("${source_file}" IS_NEWER_THAN "${target_file}")
            message(STATUS "Copying ${source_file} to ${full_target_directory}...")
            file(MAKE_DIRECTORY "${full_target_directory}")
            file(COPY "${source_file}" DESTINATION "${full_target_directory}" USE_SOURCE_PERMISSIONS FOLLOW_SYMLINK_CHAIN)
            file(TOUCH_NOCREATE "${target_file}")

            # Special case for install
            cmake_PATH(GET source_file EXTENSION target_filename_ext)
            if("${target_filename_ext}" STREQUAL ".so")
                if("${source_file}" MATCHES "qt/plugins")
                    file(RPATH_CHANGE FILE "${target_file}" OLD_RPATH "\$ORIGIN/../../lib" NEW_RPATH "\$ORIGIN/..")
                endif()
                if(CMAKE_INSTALL_DO_STRIP)
                    execute_process(COMMAND @CMAKE_STRIP@ "${target_file}")
                endif()
            elseif("${source_file}" MATCHES "lrelease")
                file(RPATH_CHANGE FILE "${target_file}" OLD_RPATH "\$ORIGIN/../lib" NEW_RPATH "\$ORIGIN")
            endif()
        endif()
    endforeach()
endfunction()]])

function(o3de_setup_runtime_dependencies_copy_function_override)
    string(CONFIGURE "${ly_copy_template}" ly_copy_function_linux @ONLY)
    foreach(conf IN LISTS CMAKE_CONFIGURATION_TYPES)
        string(TOUPPER ${conf} UCONF)
        o3de_install(CODE "${ly_copy_function_linux}"
            COMPONENT  ${LY_INSTALL_PERMUTATION_COMPONENT}_${UCONF}
        )
    endforeach()
endfunction()
o3de_command_alias(o3de_setup_runtime_dependencies_copy_function_override ly_setup_runtime_dependencies_copy_function_override)

include(cmake/Platform/Common/Install_common.cmake)
