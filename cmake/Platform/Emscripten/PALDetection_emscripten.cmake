#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

ly_set(LY_PLATFORM_DETECTION_Emscripten Emscripten)
ly_set(LY_HOST_PLATFORM_DETECTION_Emscripten ${CMAKE_HOST_SYSTEM_NAME})

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    ly_set(LY_ARCHITECTURE_DETECTION_Emscripten wasm32)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    ly_set(LY_ARCHITECTURE_DETECTION_Emscripten wasm64)
endif()
