#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_pal_dir(pal_include_dir ${CMAKE_CURRENT_LIST_DIR}/Include/OpenXR/Vulkan/Platform/${PAL_PLATFORM_NAME} "${gem_restricted_path}" "${gem_path}" "${gem_parent_relative_path}")
o3de_pal_dir(pal_source_dir ${CMAKE_CURRENT_LIST_DIR}/Source/Platform/${PAL_PLATFORM_NAME} "${gem_restricted_path}" "${gem_path}" "${gem_parent_relative_path}")

include(${pal_source_dir}/PAL_${PAL_PLATFORM_NAME_LOWERCASE}.cmake OPTIONAL)

if(PAL_TRAIT_OPENXR_VULKAN_TARGETS_ALREADY_DEFINED)
    return()
endif()

if(PAL_TRAIT_OPENXR_VULKAN_SUPPORTED)
    ly_add_target(
        NAME ${gem_name}.Static STATIC
        NAMESPACE Gem
        FILES_CMAKE
            openxr_vulkan_static_files.cmake
            ${pal_source_dir}/platform_private_${PAL_PLATFORM_NAME_LOWERCASE}_files.cmake
        PLATFORM_INCLUDE_FILES
            ${openxr_vulkan_platform_include_files}
        INCLUDE_DIRECTORIES
            PRIVATE
                Source
                ../../Code/Source
                ${pal_source_dir}
            PUBLIC
                Include
                ${pal_include_dir}
        BUILD_DEPENDENCIES
            PUBLIC
                Gem::OpenXR.Static
                Gem::Atom_RHI_Vulkan.Reflect
                Gem::Atom_RHI_Vulkan.Glad.Static
    )
    set(vulkan_module_files openxr_vulkan_module_files.cmake)
    set(vulkan_module_dependency Gem::${gem_name}.Static)
else()
    set(vulkan_module_files openxr_vulkan_stub_module.cmake)
    set(vulkan_module_dependency AZ::AzCore)
endif()

ly_add_target(
    NAME ${gem_name} ${PAL_TRAIT_MONOLITHIC_DRIVEN_MODULE_TYPE}
    NAMESPACE Gem
    FILES_CMAKE ${vulkan_module_files}
    BUILD_DEPENDENCIES PRIVATE ${vulkan_module_dependency}
)

ly_create_alias(NAME ${gem_name}.Clients NAMESPACE Gem TARGETS Gem::${gem_name})
ly_create_alias(NAME ${gem_name}.Unified NAMESPACE Gem TARGETS Gem::${gem_name})
if(PAL_TRAIT_BUILD_HOST_TOOLS)
    ly_create_alias(NAME ${gem_name}.Tools NAMESPACE Gem TARGETS Gem::${gem_name})
endif()
