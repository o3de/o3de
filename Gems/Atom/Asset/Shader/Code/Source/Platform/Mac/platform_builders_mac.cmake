#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

# AzslCompiler resolves azslc from @exefolder@, so stage it inside the Mac app bundles.
o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES $<TARGET_FILE:Azslc>
)

# Shader Headers
o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Windows/DX12/AzslcHeader.azsli
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Windows/DX12/PlatformHeader.hlsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Windows/DX12
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Windows/Vulkan/AzslcHeader.azsli
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Windows/Vulkan/PlatformHeader.hlsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Windows/Vulkan
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Windows/Null/AzslcHeader.azsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Windows/Null
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Mac/Metal/AzslcHeader.azsli
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Mac/Metal/PlatformHeader.hlsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Mac/Metal
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Mac/Null/AzslcHeader.azsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Mac/Null
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/iOS/Metal/AzslcHeader.azsli
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/iOS/Metal/PlatformHeader.hlsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/iOS/Metal
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Android/Vulkan/AzslcHeader.azsli
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Android/Vulkan/PlatformHeader.hlsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Android/Vulkan
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Linux/Vulkan/AzslcHeader.azsli
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Linux/Vulkan/PlatformHeader.hlsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Linux/Vulkan
)

o3de_add_target_files(
   TARGETS ${gem_name}.Builders
   FILES 
       ${CMAKE_CURRENT_SOURCE_DIR}/AZSL/Platform/Linux/Null/AzslcHeader.azsli
   OUTPUT_SUBDIRECTORY
       Builders/ShaderHeaders/Platform/Linux/Null
)
