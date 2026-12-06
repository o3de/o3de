#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

include_guard(GLOBAL)

# LY_CONFIGURATION_TYPES defines all the configuration types that O3DE supports
# We dont set CMAKE_CONFIGURATION_TYPES directly because we want to be able to configure which 
# configuration types are supported in an SDK installation. SDK installations will fill a 
# CMAKE_CONFIGURATION_TYPES based on the configurations that were generated during the install process.
# ly_append_configurations_options depends on LY_CONFIGURATION_TYPES being
# set in order to successfully parse the arguments. Even for non-multi-config
# generators, it needs to be set.
set(LY_CONFIGURATION_TYPES "debug;profile;release" CACHE STRING "" FORCE)

include(cmake/ConfigurationTypes.cmake)

#! ly_append_configurations_options: adds options to the different configurations (debug, profile, release, etc)
#
# \arg:DEFINES
# \arg:DEFINES_${CONFIGURATION}
# \arg:COMPILATION
# \arg:COMPILATION_${CONFIGURATION}
# \arg:COMPILATION_C
# \arg:COMPILATION_C_${CONFIGURATION}
# \arg:COMPILATION_CXX
# \arg:COMPILATION_CXX_${CONFIGURATION}
# \arg:LINK
# \arg:LINK_${CONFIGURATION}
# \arg:LINK_STATIC
# \arg:LINK_STATIC_${CONFIGURATION}
# \arg:LINK_NON_STATIC
# \arg:LINK_NON_STATIC_${CONFIGURATION}
# \arg:LINK_EXE
# \arg:LINK_EXE_${CONFIGURATION}
# \arg:LINK_MODULE
# \arg:LINK_MODULE_${CONFIGURATION}
# \arg:LINK_SHARED
# \arg:LINK_SHARED_${CONFIGURATION}
#
# Note: COMPILATION_C/COMPILATION_CXX are mutually exclusive with COMPILATION. You can only specify COMPILATION for C/C++ flags or 
#       a combination of COMPILATION_C/COMPILATION_CXX for the separate c/c++ flags separately.
function(ly_append_configurations_options)

    set(options)
    set(oneValueArgs)
    set(multiArgs
        DEFINES
        COMPILATION
        COMPILATION_C
        COMPILATION_CXX
        LINK
        LINK_STATIC
        LINK_NON_STATIC
        LINK_EXE
        LINK_MODULE
        LINK_SHARED
    )
    foreach(arg IN LISTS multiArgs)
        list(APPEND multiValueArgs ${arg})
        # we parse the parameters based on all configuration types so unknown configurations
        # are not passed as values to other parameters
        foreach(conf IN LISTS LY_CONFIGURATION_TYPES)
            string(TOUPPER ${conf} UCONF)
            list(APPEND multiValueArgs ${arg}_${UCONF})
        endforeach()
    endforeach()

    cmake_parse_arguments(PARSE_ARGV 0 ly_append_configurations_options "${options}" "${oneValueArgs}" "${multiValueArgs}")

    if(ly_append_configurations_options_DEFINES)
        add_compile_definitions(${ly_append_configurations_options_DEFINES})
    endif()

    foreach(option IN LISTS ly_append_configurations_options_COMPILATION)
        add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:${option}>")
    endforeach()

    foreach(language IN ITEMS C CXX)
        foreach(option IN LISTS ly_append_configurations_options_COMPILATION_${language})
            add_compile_options("$<$<COMPILE_LANGUAGE:${language}>:${option}>")
        endforeach()
    endforeach()

    if(ly_append_configurations_options_LINK)
        string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK}")
        set(CMAKE_STATIC_LINKER_FLAGS "${CMAKE_STATIC_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
        set(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
        set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${LINK_OPTIONS}" PARENT_SCOPE)
    endif()

    if(ly_append_configurations_options_LINK_STATIC)
        string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_STATIC}")
        set(CMAKE_STATIC_LINKER_FLAGS "${CMAKE_STATIC_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
    endif()

    if(ly_append_configurations_options_LINK_NON_STATIC)
        string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_NON_STATIC}")
        set(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
        set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
    endif()

    if(ly_append_configurations_options_LINK_EXE)
        string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_EXE}")
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
    endif()

    if(ly_append_configurations_options_LINK_MODULE)
        string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_MODULE}")
        set(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
    endif()

    if(ly_append_configurations_options_LINK_SHARED)
        string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_SHARED}")
        set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${LINK_STR}" PARENT_SCOPE)
    endif()

    # We only iterate for the actual configuration types
    foreach(conf IN LISTS CMAKE_CONFIGURATION_TYPES)

        string(TOUPPER ${conf} UCONF)
        if(ly_append_configurations_options_DEFINES_${UCONF})
            #Transform defines using generator expressions
            list(TRANSFORM ly_append_configurations_options_DEFINES_${UCONF} REPLACE "^.+$" "$<$<CONFIG:${conf}>:\\0>"
                OUTPUT_VARIABLE DEFINES_${UCONF}_GENEX)
            add_compile_definitions(${DEFINES_${UCONF}_GENEX})
        endif()
        foreach(option IN LISTS ly_append_configurations_options_COMPILATION_${UCONF})
            add_compile_options("$<$<AND:$<CONFIG:${conf}>,$<COMPILE_LANGUAGE:C,CXX>>:${option}>")
        endforeach()
        if(ly_append_configurations_options_LINK_${UCONF})
            string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_${UCONF}}")
            set(CMAKE_STATIC_LINKER_FLAGS_${UCONF} "${CMAKE_STATIC_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
            set(CMAKE_MODULE_LINKER_FLAGS_${UCONF} "${CMAKE_MODULE_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
            set(CMAKE_SHARED_LINKER_FLAGS_${UCONF} "${CMAKE_SHARED_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
            set(CMAKE_EXE_LINKER_FLAGS_${UCONF} "${CMAKE_EXE_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
        endif()
        if(ly_append_configurations_options_LINK_STATIC_${UCONF})
            string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_STATIC_${UCONF}}")
            set(CMAKE_STATIC_LINKER_FLAGS_${UCONF} "${CMAKE_STATIC_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
        endif()
        if(ly_append_configurations_options_LINK_NON_STATIC_${UCONF})
            string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_NON_STATIC_${UCONF}}")
            set(CMAKE_MODULE_LINKER_FLAGS_${UCONF} "${CMAKE_MODULE_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
            set(CMAKE_SHARED_LINKER_FLAGS_${UCONF} "${CMAKE_SHARED_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
            set(CMAKE_EXE_LINKER_FLAGS_${UCONF} "${CMAKE_EXE_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
        endif()
        if(ly_append_configurations_options_LINK_EXE_${UCONF})
            string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_EXE_${UCONF}}")
            set(CMAKE_EXE_LINKER_FLAGS_${UCONF} "${CMAKE_EXE_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
        endif()
        if(ly_append_configurations_options_LINK_MODULE_${UCONF})
            string(REPLACE ";" " " LINK_STR "${ly_append_configurations_options_LINK_MODULE_${UCONF}}")
            set(CMAKE_MODULE_LINKER_FLAGS_${UCONF} "${CMAKE_MODULE_LINKER_FLAGS_${UCONF}} ${LINK_STR}" PARENT_SCOPE)
        endif()
    endforeach()

endfunction()

# Set the C++ standard that is being targeted to C++20
set(CMAKE_CXX_STANDARD 20 CACHE STRING "C++ Standard to target")
ly_set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(O3DE_STACK_CAPTURE_DEPTH 3 CACHE STRING "The depth of the callstack to capture when tracking allocations")

get_property(_isMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT _isMultiConfig)
    # No reason set CMAKE_BUILD_TYPE if it's a multiconfig generator.
    if(NOT CMAKE_BUILD_TYPE)
        message("No build type specified (CMAKE_BUILD_TYPE), defaulting to profile build")
        set(CMAKE_BUILD_TYPE profile CACHE STRING "" FORCE)
    endif()
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY HELPSTRING "Type of build (debug|profile|release)")
    # set options for cmake-gui
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "debug;profile;release")
endif()
unset(_isMultiConfig)

# Now these CMake variables are cleared out in the cache here.
# This must be done before including the Platform specific Configurations_<platform>.cmake files as non-standard configurations
# such as profile doesn't already have a cache version of these variable.
# For configurations such as debug and release, the CMake internal module files initialize variable such as
# CMAKE_EXE_LINKER_FLAGS_DEBUG and CMAKE_EXE_LINKER_FLAGS_RELEASE, so the set call below for those CACHE variables do nothing.
# But for profile this defines the cache variable for the first time, therefore allowing the ly_append_configurations_options() function
# to append to the CMAKE_*_LINKER_FLAGS_PROFILE variables in the parent scope when it runs
foreach(conf IN LISTS CMAKE_CONFIGURATION_TYPES)
    string(TOUPPER ${conf} UCONF)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${UCONF} ${CMAKE_ARCHIVE_OUTPUT_DIRECTORY}/${conf} CACHE PATH "Installation directory for ${conf} ar")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${UCONF} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/${conf} CACHE PATH "Installation directory for ${conf} libraries")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${UCONF} ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${conf} CACHE PATH "Installation directory for ${conf} executables")
    set(CMAKE_STATIC_LINKER_FLAGS_${UCONF} CACHE STRING "Flags to pass to the archiver for ${conf}")
    set(CMAKE_MODULE_LINKER_FLAGS_${UCONF} CACHE STRING "Flags to pass to the linker when creating a module library for ${conf}")
    set(CMAKE_SHARED_LINKER_FLAGS_${UCONF} CACHE STRING "Flags to pass to the linker when creating a shared library for ${conf}")
    set(CMAKE_EXE_LINKER_FLAGS_${UCONF} CACHE STRING "Flags to pass to the linker when creating an executable for ${conf}")
endforeach()

# flags are defined per platform, follow platform files under Platform/<PlatformName>/Configurations_<platformname>(_<platformarchitecture>).cmake
o3de_pal_dir(pal_dir ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Platform/${PAL_PLATFORM_NAME} "${O3DE_ENGINE_RESTRICTED_PATH}" "${LY_ROOT_FOLDER}")
include(${pal_dir}/Configurations_${PAL_PLATFORM_NAME_LOWERCASE}${LY_ARCHITECTURE_NAME_EXTENSION}.cmake)

# Perform a self-check here - we expect certain values to be defined even if they are blank for a given platform.
set(O3DE_REQUIRED_DEFINITIONS 
    O3DE_COMPILE_OPTION_ENABLE_EXCEPTIONS 
    O3DE_COMPILE_OPTION_EXPORT_SYMBOLS 
    O3DE_COMPILE_OPTION_DISABLE_WARNINGS
    O3DE_COMPILE_OPTION_DISABLE_DEPRECATED_ENUM_ENUM_CONVERSION
    O3DE_COMPILE_OPTION_ENABLE_FAST_MATH
    O3DE_TARGET_COMPILE_OPTION_ENABLE_FAST_MATH
    O3DE_COMPILE_OPTION_DISABLE_FAST_MATH
    O3DE_TARGET_COMPILE_OPTION_DISABLE_FAST_MATH
    O3DE_COMPILE_OPTION_STRICT_MATH
    )
foreach(def ${O3DE_REQUIRED_DEFINITIONS})
    message(VERBOSE "Current compiler/arch sets ${def}=${${def}}")
    if (NOT DEFINED ${def})
        message(FATAL_ERROR, "${def} must be defined for every platform and compiler.  Set it to blank if it does not apply when you are defining a new toolchain")
    endif()
endforeach()

#! Enables exceptions for a target and, with PUBLIC, its consumers.
function(o3de_enable_exceptions target)
    if(ARGC GREATER 2 OR (ARGC EQUAL 2 AND NOT ARGV1 STREQUAL "PRIVATE" AND NOT ARGV1 STREQUAL "PUBLIC"))
        message(FATAL_ERROR "o3de_enable_exceptions expects a target and optional PRIVATE or PUBLIC scope.")
    endif()

    set_property(TARGET ${target} PROPERTY ENABLE_EXCEPTIONS ON)
    if(ARGC EQUAL 2 AND ARGV1 STREQUAL "PUBLIC")
        set_property(TARGET ${target} PROPERTY INTERFACE_ENABLE_EXCEPTIONS ON)
        set_property(TARGET ${target} APPEND PROPERTY COMPATIBLE_INTERFACE_BOOL ENABLE_EXCEPTIONS)
    endif()
endfunction()

# Skip the leading scope used by target_compile_options callers
set(exception_options ${O3DE_COMPILE_OPTION_ENABLE_EXCEPTIONS})
list(POP_FRONT exception_options)
ly_append_configurations_options(
    COMPILATION
        "$<$<BOOL:$<TARGET_PROPERTY:ENABLE_EXCEPTIONS>>:${exception_options}>"
)
unset(exception_options)

#! o3de_disable_warnings: Disables warnings for targets created in this directory scope
#
# The Visual Studio generator maps /we and /wd options to separate project properties and gives /we precedence,
# so adding target-level /wd options cannot reliably override the inherited policy.
# Remove the explicit warning options before creating targets,
# then append the platform's complete warning suppression options.
function(o3de_disable_warnings)
    set(flag_variables CMAKE_C_FLAGS CMAKE_CXX_FLAGS)
    set(configurations ${LY_CONFIGURATION_TYPES} ${CMAKE_CONFIGURATION_TYPES})
    if(CMAKE_BUILD_TYPE)
        list(APPEND configurations ${CMAKE_BUILD_TYPE})
    endif()
    list(REMOVE_DUPLICATES configurations)

    foreach(configuration IN LISTS configurations)
        string(TOUPPER ${configuration} upper_configuration)
        list(APPEND flag_variables
            CMAKE_C_FLAGS_${upper_configuration}
            CMAKE_CXX_FLAGS_${upper_configuration}
        )
    endforeach()

    if(MSVC)
        get_directory_property(compile_options COMPILE_OPTIONS)
        list(FILTER compile_options EXCLUDE REGEX "(^|:)/([Ww][Ee][0-9]+|W[0-4]|WX-?)(>|$)")
        set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "${compile_options}")

        foreach(flag_variable IN LISTS flag_variables)
            string(REGEX REPLACE "/we[0-9]+" "" ${flag_variable} "${${flag_variable}}")
            string(REGEX REPLACE "/W[0-4]" "" ${flag_variable} "${${flag_variable}}")
            string(REGEX REPLACE "/WX-?" "" ${flag_variable} "${${flag_variable}}")
        endforeach()
    endif()

    set(disable_warning_options ${O3DE_COMPILE_OPTION_DISABLE_WARNINGS})
    list(REMOVE_ITEM disable_warning_options PRIVATE PUBLIC INTERFACE)
    string(JOIN " " disable_warning_flags ${disable_warning_options})
    string(APPEND CMAKE_C_FLAGS " ${disable_warning_flags}")
    string(APPEND CMAKE_CXX_FLAGS " ${disable_warning_flags}")

    foreach(flag_variable IN LISTS flag_variables)
        set(${flag_variable} "${${flag_variable}}" PARENT_SCOPE)
    endforeach()
endfunction()

# This is a good place to set global options based on the above:

if (USE_FAST_MATH)
    ly_append_configurations_options(
        DEFINES
            # append our definition, even though __FAST_MATH__ is already defined
            # it gets undefined if any other flag that affects the fast math is used
            O3DE_USING_FAST_MATH 

        COMPILATION
            ${O3DE_COMPILE_OPTION_ENABLE_FAST_MATH}
    )
else()
    ly_append_configurations_options(
        COMPILATION
            ${O3DE_COMPILE_OPTION_DISABLE_FAST_MATH}
    )
endif()
