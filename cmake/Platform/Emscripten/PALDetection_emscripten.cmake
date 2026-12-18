#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_set(LY_PLATFORM_DETECTION_Emscripten Emscripten)
o3de_set(LY_HOST_PLATFORM_DETECTION_Emscripten ${CMAKE_HOST_SYSTEM_NAME})

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    o3de_set(LY_ARCHITECTURE_DETECTION_Emscripten wasm32)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    o3de_set(LY_ARCHITECTURE_DETECTION_Emscripten wasm64)
endif()
