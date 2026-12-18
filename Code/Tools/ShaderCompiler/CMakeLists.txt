#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

if(NOT PAL_TRAIT_BUILD_HOST_TOOLS)
    return()
endif()

o3de_add_target(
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

o3de_enable_exceptions(ShaderCompiler PUBLIC)

add_subdirectory(Source/Grammar)
target_sources(ShaderCompiler PRIVATE $<TARGET_OBJECTS:AZ::ShaderCompiler.Grammar>)

o3de_add_target(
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

o3de_enable_exceptions(Azslc PUBLIC)
