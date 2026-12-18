#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#
if(NOT PAL_TRAIT_BUILD_HOST_TOOLS)
    return()
endif()

set(common_source_dir ${CMAKE_CURRENT_LIST_DIR}/Source/Platform/Common)

include(${CMAKE_CURRENT_SOURCE_DIR}/Source/Platform/${PAL_PLATFORM_NAME}/PAL_${PAL_PLATFORM_NAME_LOWERCASE}.cmake)

if(NOT PAL_TRAIT_BUILD_QTFORPYTHON_SUPPORTED)
    return()
endif()

o3de_add_target(
    NAME ${gem_name}.Editor.Static STATIC
    NAMESPACE Gem
    FILES_CMAKE
        qtforpython_editor_files.cmake
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/Platform/${PAL_PLATFORM_NAME}/qtforpython_editor_${PAL_PLATFORM_NAME_LOWERCASE}_files.cmake
    PLATFORM_INCLUDE_FILES
        ${common_source_dir}/${PAL_TRAIT_COMPILER_ID}/qtforpython_${PAL_TRAIT_COMPILER_ID_LOWERCASE}.cmake
    INCLUDE_DIRECTORIES
        PUBLIC
            Include
            Source
    BUILD_DEPENDENCIES
        PUBLIC
            3rdParty::Qt::UiTools
            3rdParty::Qt::Widgets
            AZ::AzCore
            AZ::AzFramework
            AZ::AzToolsFramework
            Gem::EditorPythonBindings.Static
    RUNTIME_DEPENDENCIES
        3rdParty::PySide6
        3rdParty::Qt::Test
)

o3de_add_target(
    NAME ${gem_name}.Editor GEM_MODULE
    NAMESPACE Gem
    FILES_CMAKE
        qtforpython_shared_files.cmake
    INCLUDE_DIRECTORIES
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/Source/Platform/${PAL_PLATFORM_NAME}
    BUILD_DEPENDENCIES
        PRIVATE
            Gem::${gem_name}.Editor.Static
    RUNTIME_DEPENDENCIES
        3rdParty::PySide6::Tools
        Gem::EditorPythonBindings.Editor
)

# Inject the gem name into the Module source file
o3de_add_source_properties(
    SOURCES
        Source/QtForPythonModule.cpp
    PROPERTY COMPILE_DEFINITIONS
        VALUES
            O3DE_GEM_NAME=${gem_name}
            O3DE_GEM_VERSION=${gem_version})

if (PAL_PLATFORM_NAME STREQUAL "Linux")
    # The Linux module preloads the python shared library by name (see
    # Source/Platform/Linux/InitializeEmbeddedPyside.h); wire the name from the build's
    # single source of truth so it always matches the configured python.
    o3de_add_source_properties(
        SOURCES
            Source/QtForPythonModule.cpp
        PROPERTY COMPILE_DEFINITIONS
        VALUES
            O3DE_PYTHON_SHARED_LIBRARY_NAME="${LY_PYTHON_SHARED_LIB}"
    )
endif()

# the above target is used in both builders like AssetProcessor and Tools like the Editor
# but is not used in clients or servers
o3de_create_alias(NAME ${gem_name}.Tools     NAMESPACE Gem TARGETS Gem::${gem_name}.Editor)
o3de_create_alias(NAME ${gem_name}.Builders  NAMESPACE Gem TARGETS Gem::${gem_name}.Editor)

