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


block()
    # Part 1:  Where do you get the library from?  Make sure to inform the user of the source of the library and any patches applied.
    o3de_fetch_content(FastNoise2
        VERSION "v1.1.1"
        LICENSE "MIT"
        URL "https://github.com/Auburn/FastNoise2/archive/refs/tags/v1.1.1.tar.gz"
        URL_HASH "e460592c32e9b1a2cf6e6f6aea5e16c9fe23c68bd185adb315202a5a993656b9"
        GIT "https://github.com/Auburn/FastNoise2.git"
        GIT_HASH "903c1f2d2f9d53ddce94cd223f32727d9ab3aeaa"
        PATCH_FILES "${CMAKE_CURRENT_LIST_DIR}/fastnoise2-fix-target-name.patch" "${CMAKE_CURRENT_LIST_DIR}/fastnoise2-fix-euclidean-equal-index.patch"
        EXCLUDE_FROM_ALL
    )

    set(CMAKE_MESSAGE_LOG_LEVEL ${O3DE_FETCHCONTENT_MESSAGE_LEVEL})
    set(CMAKE_WARN_DEPRECATED OFF CACHE BOOL "" FORCE)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.10)

    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(FASTNOISE2_TOOLS OFF)

    FetchContent_MakeAvailable(FastNoise2)

    # restore state
    set(CMAKE_MESSAGE_LOG_LEVEL ${OLD_LOG_LEVEL})
    set(CMAKE_WARN_DEPRECATED ON CACHE BOOL "" FORCE)

    get_property(this_gem_root GLOBAL PROPERTY "@GEMROOT:${gem_name}@")
    ly_get_engine_relative_source_dir(${this_gem_root} relative_this_gem_root)

    target_compile_options(FastSIMD ${O3DE_COMPILE_OPTION_DISABLE_WARNINGS})
    target_compile_options(FastNoise2 ${O3DE_COMPILE_OPTION_DISABLE_WARNINGS})
    target_compile_options(FastSIMD_FastNoise ${O3DE_COMPILE_OPTION_DISABLE_WARNINGS})

    # standardize the IDE folder name, warnings-as-errors, and install the targets.
    o3de_fixup_fetchcontent_targets(
        IDE_FOLDER
            "${relative_this_gem_root}/External"
        TARGETS
            FastNoise2)

    ly_install(FILES ${CMAKE_CURRENT_LIST_DIR}/Installer/FindFastNoise2.cmake DESTINATION cmake/3rdParty)

    FetchContent_GetProperties(FastNoise2 SOURCE_DIR fastnoise2_source_dir)

    # install header files
    ly_install(DIRECTORY ${fastnoise2_source_dir}/include DESTINATION Include/FastNoise2 COMPONENT CORE)
    ly_install(FILES ${fastnoise2_source_dir}/LICENSE DESTINATION Include/FastNoise2 COMPONENT CORE)

    set(FastNoise2_FOUND TRUE PARENT_SCOPE)
    set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ${ORIGINAL_CMAKE_SUPPRESS_DEVELOPER_WARNINGS} CACHE BOOL "" FORCE)
endblock()
