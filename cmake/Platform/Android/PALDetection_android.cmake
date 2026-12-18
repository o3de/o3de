#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_set(LY_PLATFORM_DETECTION_Android Android)
o3de_set(LY_ARCHITECTURE_DETECTION_Android ${CMAKE_SYSTEM_PROCESSOR})

if(${CMAKE_HOST_SYSTEM_NAME} STREQUAL Darwin)
    o3de_set(LY_HOST_PLATFORM_DETECTION_Android Mac)
elseif(${CMAKE_HOST_SYSTEM_NAME} STREQUAL Linux)
    # Linux supports multiple system architectures
    o3de_set(LY_HOST_PLATFORM_DETECTION_Android ${CMAKE_HOST_SYSTEM_NAME})
    o3de_set(LY_HOST_ARCHITECTURE_DETECTION_Android ${CMAKE_HOST_SYSTEM_PROCESSOR})
else()
    o3de_set(LY_HOST_PLATFORM_DETECTION_Android ${CMAKE_HOST_SYSTEM_NAME})
endif()
