#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_set(PAL_EXECUTABLE_APPLICATION_FLAG)
set(PAL_LINKOPTION_MODULE MODULE)

o3de_set(PAL_TRAIT_BUILD_HOST_GUI_TOOLS FALSE)
o3de_set(PAL_TRAIT_BUILD_HOST_TOOLS FALSE)
o3de_set(PAL_TRAIT_BUILD_SERVER_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_BUILD_UNIFIED_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_BUILD_UNITY_SUPPORTED TRUE)
o3de_set(PAL_TRAIT_BUILD_UNITY_EXCLUDE_EXTENSIONS)
o3de_set(PAL_TRAIT_BUILD_EXCLUDE_ALL_TEST_RUNS_FROM_IDE TRUE)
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
o3de_set(PAL_TRAIT_TEST_GOOGLE_BENCHMARK_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_TEST_LYTESTTOOLS_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_TEST_PYTEST_SUPPORTED FALSE)
o3de_set(PAL_TRAIT_TEST_TARGET_TYPE MODULE)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    o3de_set(PAL_TRAIT_COMPILER_ID Clang)
    o3de_set(PAL_TRAIT_COMPILER_ID_LOWERCASE clang)
else()
    message(FATAL_ERROR "Compiler ${CMAKE_CXX_COMPILER_ID} not supported in ${PAL_PLATFORM_NAME}")
endif()

o3de_set_alias(O3DE_TEST_PROJECT LY_TEST_PROJECT)
set(O3DE_TEST_PROJECT OFF CACHE BOOL "Build an Android test project")

# Set the default asset type for deployment
o3de_set_alias(O3DE_ASSET_DEPLOY_ASSET_TYPE LY_ASSET_DEPLOY_ASSET_TYPE)
set(O3DE_ASSET_DEPLOY_ASSET_TYPE "android" CACHE STRING "Set the asset type for deployment.")

# Set the python cmd tool
if(PAL_HOST_PLATFORM_NAME_LOWERCASE STREQUAL "windows")
    o3de_set(LY_PYTHON_CMD ${CMAKE_CURRENT_SOURCE_DIR}/python/python.cmd)
else()
    o3de_set(LY_PYTHON_CMD ${CMAKE_CURRENT_SOURCE_DIR}/python/python.sh)
endif()

# Compiler flag to export all symbols from a library
o3de_set(PAL_TRAIT_EXPORT_ALL_SYMBOLS_COMPILE_OPTIONS -fvisibility=default)
