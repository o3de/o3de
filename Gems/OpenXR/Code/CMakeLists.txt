#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

if(PAL_PLATFORM_NAME MATCHES "^(Windows|Linux|Android)$")
    ly_add_target(
        NAME ${gem_name}.Static STATIC
        NAMESPACE Gem
        FILES_CMAKE openxr_static_files.cmake
        INCLUDE_DIRECTORIES
            PRIVATE
                Source
            PUBLIC
                Include
        BUILD_DEPENDENCIES
            PUBLIC
                3rdParty::openxr-sdk
                AZ::AzCore
                AZ::AzFramework
                Gem::Atom_Feature_Common.Public
                Gem::CommonFeaturesAtom.Static
                Gem::EMotionFX
                Gem::EMotionFXStaticLib
                Gem::PhysX5.Static
                Gem::XR.Static
    )
    set(openxr_module_files openxr_module_files.cmake)
    set(openxr_module_dependency Gem::${gem_name}.Static)
else()
    set(openxr_module_files openxr_stub_module_files.cmake)
    set(openxr_module_dependency AZ::AzCore)
endif()

ly_add_target(
    NAME ${gem_name} ${PAL_TRAIT_MONOLITHIC_DRIVEN_MODULE_TYPE}
    NAMESPACE Gem
    FILES_CMAKE ${openxr_module_files}
    BUILD_DEPENDENCIES PRIVATE ${openxr_module_dependency}
)

ly_create_alias(NAME ${gem_name}.Clients NAMESPACE Gem TARGETS Gem::${gem_name})
ly_create_alias(NAME ${gem_name}.Unified NAMESPACE Gem TARGETS Gem::${gem_name})
if(PAL_TRAIT_BUILD_HOST_TOOLS)
    ly_create_alias(NAME ${gem_name}.Tools NAMESPACE Gem TARGETS Gem::${gem_name})
endif()

if(NOT TARGET Gem::${gem_name}.Static)
    return()
endif()

ly_add_source_properties(
    SOURCES Source/OpenXR/Module.cpp
    PROPERTY COMPILE_DEFINITIONS
    VALUES O3DE_GEM_NAME=${gem_name} O3DE_GEM_VERSION=${gem_version}
)

if(PAL_TRAIT_BUILD_HOST_TOOLS)
    ly_add_target(
        NAME ${gem_name}.Builders.Static STATIC
        NAMESPACE Gem
        FILES_CMAKE openxr_static_builders_files.cmake
        INCLUDE_DIRECTORIES PRIVATE Source
        BUILD_DEPENDENCIES
            PUBLIC
                AZ::AzCore
                AZ::AssetBuilderSDK
                Gem::${gem_name}.Static
    )

    ly_add_target(
        NAME ${gem_name}.Builders GEM_MODULE
        NAMESPACE Gem
        FILES_CMAKE openxr_module_files.cmake
        BUILD_DEPENDENCIES PRIVATE Gem::${gem_name}.Builders.Static
        COMPILE_DEFINITIONS PRIVATE OPENXR_BUILDERS
    )
endif()

if(PAL_TRAIT_BUILD_TESTS_SUPPORTED)
    ly_add_target(
        NAME ${gem_name}.Tests ${PAL_TRAIT_TEST_TARGET_TYPE}
        NAMESPACE Gem
        FILES_CMAKE openxr_tests_files.cmake
        BUILD_DEPENDENCIES
            PRIVATE
                AZ::AzTest
                Gem::${gem_name}.Static
    )

    ly_add_googletest(NAME Gem::${gem_name}.Tests)
endif()
