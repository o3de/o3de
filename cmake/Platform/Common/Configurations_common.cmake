#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

# All platforms and configurations end up including this file
# Here we clean up the variables and add common compilation flags to all platforms. Each platform then will add their
# own definitions. Common configurations can be shared by moving those configurations to the "Common" folder and making
# each platform include them

# Clear all
set(O3DE_EXTRA_C_FLAGS ""       CACHE STRING "Additional C Compiler flags to apply globally")
set(O3DE_EXTRA_CXX_FLAGS ""     CACHE STRING "Additional Cxx Compiler flags to apply globally")
set(O3DE_EXTRA_LINK_OPTIONS ""  CACHE STRING "Additional link options to apply globally")

# If you turn fast math on, beware, as all floating point operations that result or involve NaN or Inf
# will be undefined behavior and cannot be detected or dealt with.
set(USE_FAST_MATH OFF CACHE BOOL "Use fp:precise (MSVC) or -ffast-math (Clang/GCC) to allow aggressive, lossy floating-point optimizations")

o3de_set_alias(O3DE_BUILD_WITH_ADDRESS_SANITIZER LY_BUILD_WITH_ADDRESS_SANITIZER)
set(O3DE_BUILD_WITH_ADDRESS_SANITIZER FALSE CACHE BOOL "Enable AddressSanitizer in debug builds on supported compilers")

o3de_set(CMAKE_C_FLAGS "${O3DE_EXTRA_C_FLAGS}")
o3de_set(CMAKE_CXX_FLAGS "${O3DE_EXTRA_CXX_FLAGS}")
o3de_set(LINK_OPTIONS "${O3DE_EXTRA_LINK_OPTIONS}")
foreach(conf ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${conf} UCONF)
    set(O3DE_EXTRA_C_FLAGS_${UCONF} ""       CACHE STRING "Additional C Compiler flags to add globally when compiling in ${conf}")
    set(O3DE_EXTRA_CXX_FLAGS_${UCONF} ""     CACHE STRING "Additional Cxx Compiler flags to add globally when compiling in ${conf}")
    set(O3DE_EXTRA_LINK_OPTIONS_${UCONF} ""  CACHE STRING "Additional link options to add globally when linking in ${conf}")
    o3de_set(CMAKE_C_FLAGS_${UCONF} "${O3DE_EXTRA_C_FLAGS_${UCONF}}")
    o3de_set(CMAKE_CXX_FLAGS_${UCONF} "${O3DE_EXTRA_CXX_FLAGS_${UCONF}}")
    o3de_set(LINK_OPTIONS_${UCONF} "${O3DE_EXTRA_LINK_OPTIONS_${UCONF}}")
    o3de_set(LY_BUILD_CONFIGURATION_TYPE_${UCONF} ${conf})
endforeach()

# Common configurations
o3de_append_configurations_options(
    DEFINES
        _HAS_EXCEPTIONS=$<BOOL:$<TARGET_PROPERTY:ENABLE_EXCEPTIONS>>
    DEFINES_DEBUG
        _DEBUG            # TODO: this should be able to removed since it gets added automatically by some compilation flags
        AZ_DEBUG_BUILD
        AZ_ENABLE_TRACING
        AZ_ENABLE_DEBUG_TOOLS
        AZ_BUILD_CONFIGURATION_TYPE="${LY_BUILD_CONFIGURATION_TYPE_DEBUG}"
    DEFINES_PROFILE
        _PROFILE
        AZ_PROFILE_BUILD
        NDEBUG
        AZ_ENABLE_TRACING
        AZ_ENABLE_DEBUG_TOOLS
        AZ_BUILD_CONFIGURATION_TYPE="${LY_BUILD_CONFIGURATION_TYPE_PROFILE}"
    DEFINES_RELEASE
        _RELEASE
        RELEASE
        AZ_RELEASE_BUILD
        NDEBUG
        AZ_BUILD_CONFIGURATION_TYPE="${LY_BUILD_CONFIGURATION_TYPE_RELEASE}"
)

# Ninja: parallel compile and link pool settings
if(CMAKE_GENERATOR MATCHES "Ninja")
    o3de_set_alias(O3DE_PARALLEL_COMPILE_JOBS LY_PARALLEL_COMPILE_JOBS)
    set(O3DE_PARALLEL_COMPILE_JOBS "" CACHE STRING "Number of compile jobs to use (Defaults to not set)")
    o3de_set_alias(O3DE_PARALLEL_LINK_JOBS LY_PARALLEL_LINK_JOBS)
    set(O3DE_PARALLEL_LINK_JOBS "" CACHE STRING "Number of link jobs to use (Defaults to not set)")

    if(O3DE_PARALLEL_COMPILE_JOBS)
        set_property(GLOBAL APPEND PROPERTY JOB_POOLS compile_job_pool=${O3DE_PARALLEL_COMPILE_JOBS})
        o3de_set(CMAKE_JOB_POOL_COMPILE compile_job_pool)
    endif()
    if(O3DE_PARALLEL_LINK_JOBS)
        set_property(GLOBAL APPEND PROPERTY JOB_POOLS link_job_pool=${O3DE_PARALLEL_LINK_JOBS})
        o3de_set(CMAKE_JOB_POOL_LINK link_job_pool)
    endif()
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL "21")
    # Workaround for a googletest bug with char conversions recognized by Clang 21+
    # See https://github.com/google/googletest/issues/4762
    # TODO: remove when googletest is updated
    o3de_append_configurations_options(
        COMPILATION
            -Wno-character-conversion
    )
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE True)

include(CheckPIESupported)
check_pie_supported()

# Determine if lld is installed to use as a default linker by supported platforms/configurations
find_program(LLD_LINKER_INSTALLED lld)

if (NOT TARGET ciso646-include)
    # Temporarily gets around the inclusion of <ciso646> in some 3rd party libraries.
    add_library(ciso646-include INTERFACE)
    target_include_directories(ciso646-include INTERFACE ${CMAKE_CURRENT_LIST_DIR}/ciso646-include)
endif()
