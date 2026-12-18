#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

include_guard(GLOBAL)

# A platform module may register the same pair again.
# Check the property explicitly because reading an unset property
# can expose a cache variable with the same name as the result.
function(_o3de_check_alias kind canonical legacy count)
    if(NOT count EQUAL 2
        OR NOT "${canonical}" MATCHES "^[a-zA-Z_][a-zA-Z_0-9]*$"
        OR NOT "${legacy}" MATCHES "^[a-zA-Z_][a-zA-Z_0-9]*$"
    )
        message(FATAL_ERROR "Expected two names for a ${kind} alias")
    endif()
    get_property(registered GLOBAL PROPERTY "O3DE_${kind}_ALIAS_${legacy}" SET)
    if(registered)
        get_property(previous GLOBAL PROPERTY "O3DE_${kind}_ALIAS_${legacy}")
        if(NOT previous STREQUAL canonical)
            string(TOLOWER "${kind}" kind)
            message(FATAL_ERROR "Conflicting ${kind} alias ${legacy} for ${canonical} and ${previous}")
        endif()
    endif()
    set(registered "${registered}" PARENT_SCOPE)
endfunction()

function(_o3de_read_command canonical legacy)
    file(READ "${CMAKE_CURRENT_LIST_FILE}" source)
    string(PREPEND source "\n")
    string(REGEX MATCHALL "\n(function|macro)[ \t]*[(]${canonical}([ \t][a-zA-Z_0-9 \t]*)?[)][ \t]*\n" header "${source}")
    list(LENGTH header matches)
    if(NOT matches EQUAL 1)
        message(FATAL_ERROR "Expected one single-line definition of ${canonical} in ${CMAKE_CURRENT_LIST_FILE}")
    endif()
    set(kind "${CMAKE_MATCH_1}")
    set(parameters "${CMAKE_MATCH_2}")

    # Keep the newline before the body so an empty function matches too.
    string(FIND "${source}" "${header}" start)
    string(LENGTH "${header}" length)
    math(EXPR offset "${start} + ${length} - 1")
    string(SUBSTRING "${source}" ${offset} -1 rest)
    string(FIND "${rest}" "\nend${kind}()" end)
    if(end LESS 0)
        message(FATAL_ERROR "Missing top-level end${kind}() for ${canonical}")
    endif()
    string(SUBSTRING "${rest}" ${end} -1 tail)
    if(NOT tail MATCHES "^\nend${kind}[(][)][ \t]*\no3de_command_alias[(]${canonical}[ \t]+${legacy}[)]")
        message(FATAL_ERROR "Put o3de_command_alias(${canonical} ${legacy}) directly after end${kind}()")
    endif()
    string(SUBSTRING "${rest}" 0 ${end} body)

    string(SUBSTRING "${source}" 0 ${start} prefix)
    string(REGEX REPLACE "[^\n]+" "" newlines "${prefix}")
    string(LENGTH "${newlines}" count)
    math(EXPR line "${count} + 1")
    foreach(result IN ITEMS kind parameters body line)
        set(${result} "${${result}}" PARENT_SCOPE)
    endforeach()
endfunction()

# Define the function or macro once per file with a single-line signature.
# Start the signature, endfunction() or endmacro(), and the immediately
# following o3de_command_alias(o3de_example ly_example) at column one.
# A second definition preserves empty arguments, quoted lists and caller scope.
# Only the module's source enters EVAL. CMake binds the caller's arguments.
function(o3de_command_alias canonical legacy)
    _o3de_check_alias(COMMAND "${canonical}" "${legacy}" "${ARGC}")
    if(NOT COMMAND ${canonical} OR (COMMAND ${legacy} AND NOT registered))
        message(FATAL_ERROR "Invalid or conflicting alias ${legacy} for ${canonical}")
    endif()

    _o3de_read_command("${canonical}" "${legacy}")

    # The deprecated PAL helpers already start with replacement advice. Emit
    # that warning once, while CMAKE_CURRENT_FUNCTION still names the alias.
    if(kind STREQUAL "function" AND body MATCHES "^\n[ \t]*message[(]DEPRECATION[ \t]+[^\n]*[)][ \t]*(\n|$)")
        set(warning "${CMAKE_MATCH_0}")
        string(LENGTH "${warning}" warning_length)
        string(SUBSTRING "${body}" ${warning_length} -1 body)
    else()
        set(warning "message(DEPRECATION \"${legacy}() is deprecated. Use ${canonical}().\")")
    endif()

    set(metadata "")
    if(kind STREQUAL "function")
        # EVAL supplies a synthetic file and line.
        # Keep the actual path out of the generated code and look it up when the function runs.
        set_property(GLOBAL PROPERTY "O3DE_COMMAND_SOURCE_${legacy}" "${CMAKE_CURRENT_LIST_FILE}")
        string(CONFIGURE [=[
    set(CMAKE_CURRENT_FUNCTION @canonical@)
    get_property(CMAKE_CURRENT_FUNCTION_LIST_FILE GLOBAL PROPERTY O3DE_COMMAND_SOURCE_@legacy@)
    get_filename_component(CMAKE_CURRENT_FUNCTION_LIST_DIR "${CMAKE_CURRENT_FUNCTION_LIST_FILE}" DIRECTORY)
    set(CMAKE_CURRENT_FUNCTION_LIST_LINE @line@)
]=] metadata @ONLY)
    endif()
    cmake_language(EVAL CODE
        "${kind}(${legacy}${parameters})\n"
        "${warning}\n"
        "${metadata}${body}\n"
        "end${kind}()")
    set_property(GLOBAL PROPERTY "O3DE_COMMAND_ALIAS_${legacy}" "${canonical}")
endfunction()

# Cache aliases

# A normal override (e.g. a normalized path) can change in each caller's scope.
# CMake reads the variable again after the watch returns.
function(_o3de_read_cache_alias legacy access value)
    if(access MATCHES "READ_ACCESS$")
        get_property(canonical GLOBAL PROPERTY "O3DE_CACHE_ALIAS_${legacy}")
        if(NOT DEFINED ${canonical})
            unset(${legacy} PARENT_SCOPE)
        elseif(access STREQUAL "UNKNOWN_READ_ACCESS" OR NOT "${value}" STREQUAL "${${canonical}}")
            set(${legacy} "${${canonical}}" PARENT_SCOPE)
        endif()
    endif()
endfunction()

# A cache entry is visible in sibling directories, but a normal variable is
# inherited only by children. Pass new bindings up as each directory finishes
# so the next sibling can test DEFINED before its first watched read.
function(_o3de_queue_alias_export legacy)
    set(directory "${CMAKE_CURRENT_BINARY_DIR}")
    get_property(parent DIRECTORY PROPERTY PARENT_DIRECTORY)
    while(parent)
        get_property(queued DIRECTORY "${directory}" PROPERTY O3DE_PENDING_ALIASES SET)
        if(NOT queued)
            cmake_language(DEFER DIRECTORY "${directory}" CALL _o3de_export_legacy_bindings)
        endif()
        set_property(DIRECTORY "${directory}" APPEND PROPERTY O3DE_PENDING_ALIASES "${legacy}")
        set(directory "${parent}")
        get_property(parent DIRECTORY "${directory}" PROPERTY PARENT_DIRECTORY)
    endwhile()
endfunction()

macro(_o3de_export_legacy_bindings)
    get_property(_o3de_aliases DIRECTORY PROPERTY O3DE_PENDING_ALIASES)
    foreach(_o3de_legacy IN LISTS _o3de_aliases)
        get_property(_o3de_canonical GLOBAL PROPERTY "O3DE_CACHE_ALIAS_${_o3de_legacy}")
        if(DEFINED CACHE{${_o3de_canonical}})
            set(${_o3de_legacy} "$CACHE{${_o3de_canonical}}" PARENT_SCOPE)
        endif()
    endforeach()
    unset(_o3de_canonical)
    unset(_o3de_aliases)
endmacro()

# A typed cache entry keeps its own metadata when set(... CACHE ...) runs.
# Recover the declared type and literal help without evaluating the source.
function(_o3de_read_cache_declaration canonical legacy)
    file(READ "${CMAKE_CURRENT_LIST_FILE}" source)
    string(REPLACE "\\\n" "" source "${source}")
    string(REPLACE "\\n" "\n" source "${source}")
    string(CONCAT declaration
        "(^|\n)[ \t]*o3de_set_alias[(]${canonical}[ \t]+${legacy}[)][ \t]*\n[ \t]*"
        "set[(]${canonical}[ \t]+[^\n]*CACHE[ \t]+(BOOL|STRING|PATH|FILEPATH)"
        "[ \t\n]+\"([^\"$\\\\]*)\"[ \t\n]*[)]")
    if(NOT source MATCHES "${declaration}")
        message(FATAL_ERROR "Expected set(${canonical} ... CACHE <type> \"<help>\") directly after o3de_set_alias")
    endif()
    set(declared_type "${CMAKE_MATCH_2}" PARENT_SCOPE)
    set(declared_help "${CMAKE_MATCH_3}" PARENT_SCOPE)
endfunction()

# Register the alias immediately before declaring the default. At this point
# any existing canonical value is an input, even if it equals the default.
#
# o3de_set_alias(O3DE_EXAMPLE LY_EXAMPLE)
# set(O3DE_EXAMPLE ON CACHE BOOL "Enable the example")
function(o3de_set_alias canonical legacy)
    _o3de_check_alias(CACHE "${canonical}" "${legacy}" "${ARGC}")
    if(canonical STREQUAL legacy)
        message(FATAL_ERROR "Expected a distinct legacy name for ${canonical}")
    endif()

    # On a repeated include, only a newly created cache entry is legacy input.
    if(DEFINED CACHE{${legacy}} OR (NOT registered AND DEFINED ${legacy}))
        if(registered OR DEFINED ${canonical})
            message(DEPRECATION "${legacy} is deprecated and ignored because ${canonical} is already set.")
        else()
            message(DEPRECATION "${legacy} is deprecated. Use ${canonical} instead.")
            get_property(legacy_type CACHE ${legacy} PROPERTY TYPE)
            if(DEFINED CACHE{${legacy}} AND legacy_type STREQUAL "UNINITIALIZED")
                # Let the following set() apply the type and normalize untyped -D paths.
                set(${canonical} "${${legacy}}" CACHE STRING "")
                set_property(CACHE ${canonical} PROPERTY TYPE UNINITIALIZED)
            else()
                _o3de_read_cache_declaration("${canonical}" "${legacy}")
                set(${canonical} "${${legacy}}" CACHE ${declared_type} "${declared_help}")
            endif()
        endif()
        unset(${legacy} CACHE)
    endif()

    if(DEFINED CACHE{${canonical}})
        get_property(help CACHE ${canonical} PROPERTY HELPSTRING)
        get_property(type CACHE ${canonical} PROPERTY TYPE)
        if(help STREQUAL "No help, variable specified on the command line." AND NOT type STREQUAL "UNINITIALIZED")
            _o3de_read_cache_declaration("${canonical}" "${legacy}")
            set_property(CACHE ${canonical} PROPERTY TYPE "${declared_type}")
            set_property(CACHE ${canonical} PROPERTY HELPSTRING "${declared_help}")
        endif()
    endif()

    if(NOT registered)
        set_property(GLOBAL PROPERTY "O3DE_CACHE_ALIAS_${legacy}" "${canonical}")
        set_property(GLOBAL APPEND PROPERTY O3DE_CACHE_ALIASES "${legacy}")
        variable_watch(${legacy} _o3de_read_cache_alias)
        _o3de_queue_alias_export("${legacy}")
    endif()

    # Seed DEFINED checks. The watch resolves the value after set() runs.
    set(${legacy} "" PARENT_SCOPE)
endfunction()

# Project-centric builds need the resolved settings in the parent directory.
# Export only overrides for canonical names so cache edits remain visible.
macro(o3de_export_cache_aliases)
    get_property(_o3de_aliases GLOBAL PROPERTY O3DE_CACHE_ALIASES)
    foreach(_o3de_legacy IN LISTS _o3de_aliases)
        get_property(_o3de_canonical GLOBAL PROPERTY "O3DE_CACHE_ALIAS_${_o3de_legacy}")
        if(DEFINED ${_o3de_canonical})
            if(NOT DEFINED CACHE{${_o3de_canonical}} OR NOT "${${_o3de_canonical}}" STREQUAL "$CACHE{${_o3de_canonical}}")
                set(${_o3de_canonical} "${${_o3de_canonical}}" PARENT_SCOPE)
            endif()
            set(${_o3de_legacy} "${${_o3de_canonical}}" PARENT_SCOPE)
        endif()
    endforeach()
    unset(_o3de_canonical)
    unset(_o3de_aliases)
endmacro()
