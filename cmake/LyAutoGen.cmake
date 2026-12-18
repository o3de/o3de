#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

#! o3de_add_autogen: adds a code generation step to the specified target.
#
# \arg:NAME name of the target
# \arg:OUTPUT_NAME (optional) overrides the name of the output target. If not specified, the name will be used.
# \arg:INCLUDE_DIRECTORIES list of directories to use as include paths
# \arg:AUTOGEN_RULES a set of AutoGeneration rules to be passed to the AzAutoGen expansion system
# \arg:ALLFILES list of all source files contained by the target
function(o3de_add_autogen)

    set(options)
    set(oneValueArgs NAME)
    set(multiValueArgs INCLUDE_DIRECTORIES AUTOGEN_RULES ALLFILES)
    cmake_parse_arguments(arg "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(arg_AUTOGEN_RULES)
        set(AZCG_INPUTFILES ${arg_ALLFILES})
        list(FILTER AZCG_INPUTFILES INCLUDE REGEX ".*\.(xml|json|jinja)$")
        # Writes AzAutoGen input files into tmp ${arg_NAME}_input_files.txt file to avoid long command error
        set(input_files_path "${CMAKE_CURRENT_BINARY_DIR}/Azcg/Temp/${arg_NAME}_input_files.txt")
        file(CONFIGURE OUTPUT "${input_files_path}" CONTENT [[@AZCG_INPUTFILES@]] @ONLY)
        get_target_property(target_type ${arg_NAME} TYPE)
        if (target_type STREQUAL INTERFACE_LIBRARY)
            target_include_directories(${arg_NAME} INTERFACE "${CMAKE_CURRENT_BINARY_DIR}/Azcg/Generated/${arg_NAME}")
        else()
            target_include_directories(${arg_NAME} PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/Azcg/Generated/${arg_NAME}")
        endif()
        execute_process(
            COMMAND ${LY_PYTHON_CMD} "${LY_ROOT_FOLDER}/cmake/AzAutoGen.py" "${arg_NAME}" "${CMAKE_BINARY_DIR}/Azcg/TemplateCache/" "${CMAKE_CURRENT_BINARY_DIR}/Azcg/Generated/${arg_NAME}/" "${CMAKE_CURRENT_SOURCE_DIR}" "${input_files_path}" "${arg_AUTOGEN_RULES}" "-n"
            OUTPUT_VARIABLE AUTOGEN_OUTPUTS
            ERROR_VARIABLE AUTOGEN_ERROR
            RESULT_VARIABLE AUTOGEN_RESULT
        )
        # Make sure the script exited with success status before proceeding.
        if(NOT AUTOGEN_RESULT EQUAL 0)
            message(FATAL_ERROR
                "AutoGen expansion rules failed for target: ${arg_NAME}" "\n"
                "${AUTOGEN_ERROR}"
            )
        endif()
        unset(AUTOGEN_RESULT)
        unset(AUTOGEN_ERROR)
        string(STRIP "${AUTOGEN_OUTPUTS}" AUTOGEN_OUTPUTS)
        set(AZCG_DEPENDENCIES ${AZCG_INPUTFILES})
        list(APPEND AZCG_DEPENDENCIES "${LY_ROOT_FOLDER}/cmake/AzAutoGen.py" "${input_files_path}")

        # The configure-time dry run only needs to be repeated when the generator
        # logic changes. XML/Jinja content changes are handled by the build rule
        # below so ordinary data/template edits avoid a full CMake regeneration.
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${LY_ROOT_FOLDER}/cmake/AzAutoGen.py")
        add_custom_command(
            OUTPUT ${AUTOGEN_OUTPUTS}
            DEPENDS ${AZCG_DEPENDENCIES}
            COMMAND ${LY_PYTHON_CMD} "${LY_ROOT_FOLDER}/cmake/AzAutoGen.py" "--prune" "${arg_NAME}" "${CMAKE_BINARY_DIR}/Azcg/TemplateCache/" "${CMAKE_CURRENT_BINARY_DIR}/Azcg/Generated/${arg_NAME}/" "${CMAKE_CURRENT_SOURCE_DIR}" "${input_files_path}" "${arg_AUTOGEN_RULES}"
            COMMENT "Running AutoGen for ${arg_NAME}"
            VERBATIM
        )
        set_target_properties(${arg_NAME} PROPERTIES AUTOGEN_INPUT_FILES "${AZCG_INPUTFILES}")
        set_target_properties(${arg_NAME} PROPERTIES AUTOGEN_OUTPUT_FILES "${AUTOGEN_OUTPUTS}")
        target_sources(${arg_NAME} PRIVATE ${AUTOGEN_OUTPUTS})
    endif()

endfunction()
o3de_command_alias(o3de_add_autogen ly_add_autogen)
