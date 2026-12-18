#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_set(PAL_EXECUTABLE_APPLICATION_FLAG MACOSX_BUNDLE)
o3de_set(PAL_LINKOPTION_MODULE MODULE)

o3de_set(PAL_TRAIT_BUILD_HOST_GUI_TOOLS TRUE)
o3de_set(PAL_TRAIT_BUILD_HOST_TOOLS TRUE)
o3de_set(PAL_TRAIT_BUILD_SERVER_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_BUILD_UNIFIED_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_BUILD_UNITY_SUPPORTED TRUE)
o3de_set(PAL_TRAIT_BUILD_UNITY_EXCLUDE_EXTENSIONS ".mm")
o3de_set(PAL_TRAIT_BUILD_EXCLUDE_ALL_TEST_RUNS_FROM_IDE FALSE)
o3de_set(PAL_TRAIT_BUILD_CPACK_SUPPORTED FALSE)

o3de_set(PAL_TRAIT_PROF_PIX_SUPPORTED FALSE)

# Determine if tests are supported based on the PAL_TRAIT_BUILD_TESTS_SUPPORTED_DEFAULT global property
get_property(is_test_supported_default_set GLOBAL PROPERTY PAL_TRAIT_BUILD_TESTS_SUPPORTED_DEFAULT SET)
if (is_test_supported_default_set)
    get_property(test_supported_default GLOBAL PROPERTY PAL_TRAIT_BUILD_TESTS_SUPPORTED_DEFAULT)
    o3de_set(PAL_TRAIT_BUILD_TESTS_SUPPORTED ${test_supported_default})
else()
    o3de_set(PAL_TRAIT_BUILD_TESTS_SUPPORTED TRUE)
endif()

# Test library support
o3de_set(PAL_TRAIT_TEST_GOOGLE_TEST_SUPPORTED TRUE)
o3de_set(PAL_TRAIT_TEST_GOOGLE_BENCHMARK_SUPPORTED TRUE)
o3de_set(PAL_TRAIT_TEST_LYTESTTOOLS_SUPPORTED TRUE)
o3de_set(PAL_TRAIT_TEST_PYTEST_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_TEST_TARGET_TYPE MODULE)

if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    o3de_set(PAL_TRAIT_COMPILER_ID Clang)
    o3de_set(PAL_TRAIT_COMPILER_ID_LOWERCASE clang)
else()
    message(FATAL_ERROR "Compiler ${CMAKE_CXX_COMPILER_ID} not supported in ${PAL_PLATFORM_NAME}")
endif()

# Non-AppleClang compilers do not automatically discover the macOS SDK sysroot.
# Detect it via xcrun so that system headers are found.
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND NOT CMAKE_OSX_SYSROOT)
    execute_process(
        COMMAND xcrun --sdk macosx --show-sdk-path
        OUTPUT_VARIABLE xcrun_sdk_path
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(xcrun_sdk_path)
        set(CMAKE_OSX_SYSROOT "${xcrun_sdk_path}" CACHE PATH "" FORCE)
    else()
        message(WARNING "Could not detect macOS SDK sysroot via xcrun. System headers may not be found.")
    endif()
endif()

# Set the default asset type for deployment
o3de_set_alias(O3DE_ASSET_DEPLOY_ASSET_TYPE LY_ASSET_DEPLOY_ASSET_TYPE)
set(O3DE_ASSET_DEPLOY_ASSET_TYPE "mac" CACHE STRING "Set the asset type for deployment.")

# Set the deployment target for MacOS
o3de_set_alias(O3DE_MAC_DEPLOYMENT_TARGET LY_MAC_DEPLOYMENT_TARGET)
set(O3DE_MAC_DEPLOYMENT_TARGET "15.0" CACHE STRING "Mac Deployment Target")
set(CMAKE_OSX_DEPLOYMENT_TARGET ${O3DE_MAC_DEPLOYMENT_TARGET})

# Set the python cmd tool
o3de_set(LY_PYTHON_CMD ${CMAKE_CURRENT_SOURCE_DIR}/python/python.sh)

# Compiler flag to export all symbols from a library
o3de_set(PAL_TRAIT_EXPORT_ALL_SYMBOLS_COMPILE_OPTIONS -fvisibility=default)

# Only arm64 is currently supported on Mac
o3de_set(CMAKE_OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}")
