#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

# CMake version 3.25 is the minimum version needed for all of Open 3D Engine's supported platforms
cmake_minimum_required(VERSION 3.25)

include(cmake/Policy.cmake NO_POLICY_SCOPE)
include(cmake/LySet.cmake)
include(cmake/GeneralSettings.cmake)
include(cmake/FileUtil.cmake)
include(cmake/Version.cmake)
include(cmake/OutputDirectory.cmake)
include(cmake/AssetProcessorBuildExclude.cmake)

# The desired CMake version to ship with installers and recommend to users.
set(CPACK_DESIRED_CMAKE_VERSION 4.2.3)

# Visual Studio 2026 (VS 18.x) requires CMake 4.2 or later.
if(CMAKE_GENERATOR MATCHES "Visual Studio 18" AND CMAKE_VERSION VERSION_LESS "4.2")
    message(WARNING
        "Visual Studio 2026 detected with CMake ${CMAKE_VERSION}. "
        "CMake 4.2 or later is required for Visual Studio 2026 support. "
        "We test with CMake ${CPACK_DESIRED_CMAKE_VERSION}. If you experience issues, consider upgrading to this version or later."
    )
endif()

if(NOT PROJECT_NAME)
    include(cmake/CompilerSettings.cmake)
    project(O3DE
        LANGUAGES C CXX
        VERSION ${O3DE_INSTALL_VERSION_STRING}
    )
endif()

# Xcode 26.x requires CMake 4.2 or later. XCODE_VERSION is only available after project().
if(CMAKE_GENERATOR STREQUAL "Xcode" AND XCODE_VERSION VERSION_GREATER_EQUAL "26.0" AND CMAKE_VERSION VERSION_LESS "4.2")
    message(WARNING
        "Xcode ${XCODE_VERSION} detected with CMake ${CMAKE_VERSION}. "
        "CMake 4.2 or later is required for Xcode 26.x support. "
        "We test with CMake ${CPACK_DESIRED_CMAKE_VERSION}. If you experience issues, consider upgrading to this version or later."
    )
endif()

# Output some useful-for-debugging information in case something goes wrong and the user sends a log.
# this cannot be done until project() is called.
get_property(O3DE_SCRIPT_ONLY GLOBAL PROPERTY "O3DE_SCRIPT_ONLY")
if (O3DE_SCRIPT_ONLY)
    message(STATUS  "Basic Configuration Information (Script-only mode):\n"
                    "   CMAKE_SYSTEM_NAME: ${CMAKE_SYSTEM_NAME}\n"
                    "   CMAKE_VERSION: ${CMAKE_VERSION}\n"
                    "   CMAKE_COMMAND: ${CMAKE_COMMAND}\n"
                    "   CMAKE_GENERATOR: ${CMAKE_GENERATOR}"
            )
    # On windows, Visual Studio Generator completely ignores any compiler options you set,
    # including our attempts to use "no compiler" in script only mode.  On other platforms, makefiles
    # and ninja and other generators honor these settings, so this problem is MSBuild specific.
    if (CMAKE_SYSTEM_NAME STREQUAL "Windows" AND NOT CMAKE_GENERATOR STREQUAL "Ninja Multi-Config")
        message(FATAL_ERROR "Script-only mode only works with 'Ninja Multi-Config' generator. \
                        Please use the -G \"Ninja Multi-Config\" option when generating the project files.")
    endif()
else()
    message(STATUS  "Basic Configuration Information:\n"
                    "   CMAKE_SYSTEM_NAME: ${CMAKE_SYSTEM_NAME}\n"
                    "   CMAKE_VERSION: ${CMAKE_VERSION}\n"
                    "   CMAKE_COMMAND: ${CMAKE_COMMAND}\n"
                    "   CMAKE_GENERATOR: ${CMAKE_GENERATOR}\n"
                    "   CMAKE_CXX_COMPILER_ID: ${CMAKE_CXX_COMPILER_ID}\n"
                    "   CMAKE_CXX_COMPILER_VERSION: ${CMAKE_CXX_COMPILER_VERSION}\n"
                    "   O3DE_INSTALL_VERSION_STRING: ${O3DE_INSTALL_VERSION_STRING}\n"
                    "   INSTALLED_ENGINE: ${INSTALLED_ENGINE}"
            )
endif()

################################################################################
# Initialize
################################################################################
message(STATUS "Initializing O3DE CMake system...")
list(APPEND CMAKE_MESSAGE_INDENT "  ")
include(CTest)
include(cmake/CompilerLauncher.cmake)
include(cmake/PAL.cmake)
include(cmake/PALTools.cmake)
include(cmake/RuntimeDependencies.cmake)
include(cmake/Configurations.cmake) # Requires to be after PAL so we get platform variable definitions
include(cmake/Dependencies.cmake)
include(cmake/Deployment.cmake)
include(cmake/3rdParty.cmake)
include(cmake/Install.cmake)
include(cmake/LYPython.cmake)
include(cmake/LYWrappers.cmake)
include(cmake/Gems.cmake)
include(cmake/UnitTest.cmake)
include(cmake/TestImpactFramework/TestImpactTestTargetConfig.cmake) # LYTestWrappers dependency
include(cmake/LYTestWrappers.cmake)
include(cmake/Monolithic.cmake)
include(cmake/SettingsRegistry.cmake)
include(cmake/CMakeFiles.cmake)
include(cmake/O3DEJson.cmake)
include(cmake/Subdirectories.cmake)
include(cmake/TestImpactFramework/LYTestImpactFramework.cmake) # Put at end as nothing else depends on it

if (O3DE_SCRIPT_ONLY AND NOT INSTALLED_ENGINE)
    get_property(engine_root GLOBAL PROPERTY O3DE_ENGINE_ROOT_FOLDER)
    message(FATAL_ERROR "Script-only projects require pre-built versions of O3DE.\n\
                        The project being compiled (${PROJECT_NAME}) is a script-only project (see project.json) \
                        but the engine being used to build it is a compile-from-source engine using c++ code \
                        (${engine_root}).  Please use a pre-built (installer) O3DE to build script-only projects.")
endif()


# Gather the list of o3de_manifest external Subdirectories
# into the O3DE_EXTERNAL_SUBDIRS_O3DE_MANIFEST_PROPERTY
add_o3de_manifest_json_external_subdirectories()

list(POP_BACK CMAKE_MESSAGE_INDENT)
message(STATUS "Executing CMake scripts...")
list(APPEND CMAKE_MESSAGE_INDENT "  ")

# Add the projects first so the Launcher can find them
include(cmake/Projects.cmake)

# Add external subdirectories listed in the engine.json.
# O3DE_EXTERNAL_SUBDIRS is a cache variable so the user can add extra
# external subdirectories.

add_engine_json_external_subdirectories()

if(NOT INSTALLED_ENGINE)

    # Add the rest of the targets
    add_subdirectory(Assets)
    add_subdirectory(Code)
    add_subdirectory(python)
    add_subdirectory(Registry)
    add_subdirectory(scripts)
    add_subdirectory(Templates)
    add_subdirectory(Tools)

    # Invoke add_subdirectory on all external subdirectories
    # that is in use by the union of projects specified by path in O3DE_PROJECTS
    add_subdirectory_on_external_subdirs()

else()
    o3de_find_o3de_packages()
    add_subdirectory_on_external_subdirs()
endif()

################################################################################
# Post-processing
################################################################################
# The following steps have to be done after all targets are registered:
list(POP_BACK CMAKE_MESSAGE_INDENT)

message(STATUS "Finishing up configuration...")
list(APPEND CMAKE_MESSAGE_INDENT "  ")

# Most of these post processing steps are nearly instantaneous, so no point in displaying a message
# but if any of them take a time, we can add a message.

# 1. Add any dependencies registered via o3de_enable_gems
o3de_enable_gems_delayed()

# 2. Defer generation of the StaticModules.inl file which is needed to create the AZ::Module derived class in monolithic
#    builds until after all the targets are known and all the gems are enabled
o3de_delayed_generate_static_modules_inl()

# 3. generate a settings registry .setreg file for all o3de_add_target_dependencies() calls
#    to provide applications with the filenames of gem modules to load
#    This must be done before o3de_delayed_target_link_libraries() as that inserts BUILD_DEPENDENCIES as MANUALLY_ADDED_DEPENDENCIES
#    if the build dependency is a MODULE_LIBRARY. That would cause a false load dependency to be generated
o3de_delayed_generate_settings_registry()

# 4. link targets where the dependency was yet not declared, we need to have the declaration so we do different
#    linking logic depending on the type of target
o3de_delayed_target_link_libraries()

# 5. generate a registry file for unit testing for platforms that support unit testing

if(PAL_TRAIT_BUILD_TESTS_SUPPORTED)
    o3de_delayed_generate_unit_test_module_registry()
endif()

# 5. inject runtime dependencies to the targets. We need to do this after (1) since we are going to walk through
#    the dependencies
#    This step takes a bit of time, so we display a message
message(STATUS "Computing Runtime Dependencies (files to copy to the target's output directory)...")
o3de_delayed_generate_runtime_dependencies()

# 6. Perform test impact framework post steps once all of the targets have been enumerated
if(O3DE_TEST_IMPACT_NATIVE_TEST_TARGETS_ENABLED OR O3DE_TEST_IMPACT_PYTHON_TEST_TARGETS_ENABLED)
    if(PAL_TRAIT_BUILD_TESTS_SUPPORTED)
        o3de_test_impact_post_step()
    endif()
endif()

list(POP_BACK CMAKE_MESSAGE_INDENT)

# 7. Generate the O3DE find file and setup install locations for scripts, tools, assets etc., required by the engine
if(O3DE_INSTALL_ENABLED)
    # 8. Generate the O3DE find file and setup install locations for scripts, tools, assets etc., required by the engine
    o3de_setup_o3de_install()
    # 9. CPack information (to be included after install)
    include(cmake/Packaging.cmake)
endif()

# 8. Add registry setting in User folder to prevent AssetProcessor from scanning build directory
if (PAL_TRAIT_BUILD_HOST_TOOLS)
    o3de_exclude_build_dir_from_asset_processor(${CMAKE_SOURCE_DIR})
endif()

if(LY_PARENT_SCOPE)
    o3de_export_cache_aliases()
endif()
