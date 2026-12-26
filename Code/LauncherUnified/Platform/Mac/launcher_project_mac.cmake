#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(LY_TARGET_PROPERTIES
    BUILD_RPATH @executable_path/
)

if(launcher_generator_BUILD_GENERIC)
    return()
endif()

# Add resources and app icons to launchers
list(APPEND candidate_paths ${project_real_path}/Resources/Platform/Mac)
list(APPEND candidate_paths ${project_real_path}/Gem/Resources/Platform/Mac) # Legacy projects
list(APPEND candidate_paths ${project_real_path}/Gem/Resources/MacLauncher) # Legacy projects
foreach(resource_path IN LISTS candidate_paths)
    if(EXISTS ${resource_path})
        set(ly_game_resource_folder ${resource_path})
        break()
    endif()
endforeach()

if(NOT EXISTS ${ly_game_resource_folder})
    list(JOIN candidate_paths " " formatted_error)
    message(FATAL_ERROR "Missing 'Resources' folder. Candidate paths tried were: ${formatted_error}")
endif()


target_sources(${project_name}.GameLauncher PRIVATE ${ly_game_resource_folder}/Images.xcassets)
set_target_properties(${project_name}.GameLauncher PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST ${ly_game_resource_folder}/Info.plist
    RESOURCE ${ly_game_resource_folder}/Images.xcassets
    XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME ${project_name}AppIcon
)

set(layout_tool_dir "${LY_ROOT_FOLDER}/cmake/Tools")
set(layout_args
    -p Mac
    -a "${LY_ASSET_DEPLOY_ASSET_TYPE}"
    --project-path "${project_real_path}"
    -m "${LY_ASSET_DEPLOY_MODE}"
    --build-config $<CONFIG>
    -l "$<TARGET_BUNDLE_DIR:${project_name}.GameLauncher>/Contents/Resources/assets"
    --mac-bundle-manifest "$<TARGET_BUNDLE_DIR:${project_name}.GameLauncher>.assets"
    --warn-on-missing-assets
    ${LY_OVERRIDE_PAK_ARGUMENT}
)

if(LY_ASSET_OVERRIDE_PAK_FOLDER_ROOT AND NOT LY_OVERRIDE_PAK_ARGUMENT)
    cmake_path(
        ABSOLUTE_PATH LY_ASSET_OVERRIDE_PAK_FOLDER_ROOT
        BASE_DIRECTORY "${project_real_path}"
        NORMALIZE
        OUTPUT_VARIABLE pak_root
    )
    string(TOLOWER "${project_name}" pak_project)
    list(APPEND layout_args --override-pak-folder "${pak_root}/${pak_project}_${LY_ASSET_DEPLOY_ASSET_TYPE}_paks")
endif()

if(LY_BUILD_FIXUP_BUNDLE)
    list(APPEND layout_args --copy)
endif()

# Xcode runs the post-build phase on every build. Other generators need a changed link input.
if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
    set(layout_stamp "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/${project_name}.layout")
    add_custom_target(${project_name}.LauncherInputs
        COMMAND ${LY_PYTHON_CMD} layout_tool.py ${layout_args} --input-stamp "${layout_stamp}"
        WORKING_DIRECTORY "${layout_tool_dir}"
        BYPRODUCTS "${layout_stamp}"
        VERBATIM
    )
    add_dependencies(${project_name}.GameLauncher ${project_name}.LauncherInputs)
    set_property(TARGET ${project_name}.GameLauncher APPEND PROPERTY LINK_DEPENDS
        "${layout_stamp}"
        "${layout_tool_dir}/layout_tool.py"
        "${layout_tool_dir}/common.py"
    )
endif()

add_custom_command(TARGET ${project_name}.GameLauncher POST_BUILD
    COMMAND ${LY_PYTHON_CMD} layout_tool.py ${layout_args}
        --create-layout-root
        --verify
    WORKING_DIRECTORY "${layout_tool_dir}"
    COMMENT "Synchronizing Layout Assets ..."
    COMMAND_EXPAND_LISTS
    VERBATIM
)
