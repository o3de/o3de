#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

if(NOT CMAKE_OSX_SYSROOT AND NOT "$ENV{SDKROOT}" STREQUAL "")
    get_filename_component(_ios_sdk_real_path "$ENV{SDKROOT}" REALPATH)
    get_filename_component(_ios_sdk_basename "${_ios_sdk_real_path}" NAME)
    if(_ios_sdk_basename MATCHES "^[Ii][Pp]hone([Oo][Ss]|[Ss]imulator)")
        set(CMAKE_OSX_SYSROOT "$ENV{SDKROOT}")
    endif()
endif()
if(NOT CMAKE_OSX_SYSROOT)
    set(CMAKE_OSX_SYSROOT "iphoneos")
endif()

get_filename_component(_ios_sdk_real_path "${CMAKE_OSX_SYSROOT}" REALPATH)
get_filename_component(_ios_sdk_basename "${_ios_sdk_real_path}" NAME)
if(_ios_sdk_basename MATCHES "^[Ii][Pp]hone[Ss]imulator")
    set(LY_IOS_SDK_NAME "iphonesimulator")
else()
    set(LY_IOS_SDK_NAME "iphoneos")
endif()

if(IS_ABSOLUTE "${CMAKE_OSX_SYSROOT}")
    set(_ios_sdk_path "${CMAKE_OSX_SYSROOT}")
else()
    find_program(_ios_xcrun_prog "xcrun")
    execute_process(
        COMMAND ${_ios_xcrun_prog} --sdk "${CMAKE_OSX_SYSROOT}" --show-sdk-path
        OUTPUT_VARIABLE _ios_sdk_path
        RESULTS_VARIABLE _ios_sdk_result
    )
    if(NOT _ios_sdk_result EQUAL 0)
        message(FATAL_ERROR "Unable to determine the iOS SDK path")
    endif()
    string(STRIP "${_ios_sdk_path}" _ios_sdk_path)
endif()

set(CMAKE_SYSROOT "${_ios_sdk_path}")
