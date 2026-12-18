#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

if(O3DE_MONOLITHIC_GAME)
    add_compile_definitions(AZ_MONOLITHIC_BUILD)
    o3de_set(PAL_TRAIT_MONOLITHIC_DRIVEN_LIBRARY_TYPE STATIC)
    o3de_set(PAL_TRAIT_MONOLITHIC_DRIVEN_MODULE_TYPE GEM_STATIC)
    o3de_set(PAL_TRAIT_MONOLITHIC_DRIVEN_GEM_SHARED_TYPE GEM_STATIC)
    # Disable targets that are not supported with monolithic
    o3de_set(PAL_TRAIT_BUILD_HOST_TOOLS FALSE)
    o3de_set(PAL_TRAIT_BUILD_HOST_GUI_TOOLS FALSE)
    o3de_set(PAL_TRAIT_BUILD_TESTS_SUPPORTED FALSE)
    o3de_set(PAL_TRAIT_TEST_GOOGLE_TEST_SUPPORTED FALSE)
    o3de_set(PAL_TRAIT_TEST_GOOGLE_BENCHMARK_SUPPORTED FALSE)
else()
    o3de_set(PAL_TRAIT_MONOLITHIC_DRIVEN_LIBRARY_TYPE SHARED)
    o3de_set(PAL_TRAIT_MONOLITHIC_DRIVEN_MODULE_TYPE GEM_MODULE)
    o3de_set(PAL_TRAIT_MONOLITHIC_DRIVEN_GEM_SHARED_TYPE GEM_SHARED)
endif()
