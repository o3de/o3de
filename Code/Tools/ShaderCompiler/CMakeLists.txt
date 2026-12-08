#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

if(NOT PAL_TRAIT_BUILD_HOST_TOOLS)
    return()
endif()

ly_add_target(
    NAME ShaderCompiler STATIC
    NAMESPACE AZ
    FILES_CMAKE
        shadercompiler_files.cmake
    INCLUDE_DIRECTORIES
        PRIVATE
            Source
    BUILD_DEPENDENCIES
        PRIVATE
            AZ::AzCore
            3rdParty::antlr4
            3rdParty::jsoncpp
)

target_compile_options(ShaderCompiler PRIVATE ${O3DE_COMPILE_OPTION_ENABLE_EXCEPTIONS})

add_subdirectory(Source/Grammar)
target_sources(ShaderCompiler PRIVATE $<TARGET_OBJECTS:AZ::ShaderCompiler.Grammar>)

ly_add_target(
    NAME Azslc EXECUTABLE
    OUTPUT_NAME azslc
    NAMESPACE AZ
    FILES_CMAKE
        azslc_files.cmake
    INCLUDE_DIRECTORIES
        PRIVATE
            Source
    BUILD_DEPENDENCIES
        PRIVATE
            AZ::AzCore
            AZ::ShaderCompiler
            3rdParty::antlr4
            3rdParty::cli11
            3rdParty::jsoncpp
)

target_compile_options(Azslc PRIVATE
    ${O3DE_COMPILE_OPTION_ENABLE_EXCEPTIONS}
)
