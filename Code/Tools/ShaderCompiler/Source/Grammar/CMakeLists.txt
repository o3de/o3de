#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

o3de_disable_warnings()

ly_add_target(
    NAME ShaderCompiler.Grammar OBJECT
    NAMESPACE AZ
    NO_UNITY
    FILES_CMAKE
        grammar_files.cmake
    BUILD_DEPENDENCIES
        PRIVATE
            3rdParty::antlr4
)

target_compile_options(ShaderCompiler.Grammar PRIVATE ${O3DE_COMPILE_OPTION_ENABLE_EXCEPTIONS})
