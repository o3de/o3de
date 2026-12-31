#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

cmake_minimum_required(VERSION 3.25)
if(POLICY CMP0168)
    cmake_policy(SET CMP0168 NEW)
endif()

# In script mode FetchContent keeps its stamps here instead of in the main project's CMakeFiles.
set(FETCHCONTENT_BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}/populate" CACHE PATH "")
include(FetchContent)
FetchContent_Populate(${package_name} QUIET
    SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/src"
    BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/build"
    SUBBUILD_DIR "${FETCHCONTENT_BASE_DIR}"
    ${populate_args}
)
