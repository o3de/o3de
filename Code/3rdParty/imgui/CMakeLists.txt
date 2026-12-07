#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

set(O3DE_IMGUI_RELEASE_ENABLED ON CACHE BOOL "Allow ImGui in release builds")

o3de_fetch_content(imgui
    VERSION "1.93.1"
    LICENSE "MIT"
    URL "https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz"
    URL_HASH "ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af"
    GIT "https://github.com/ocornut/imgui.git"
    GIT_HASH "1ddd7ee13d12cf2663ca175141e38398fab39711"
    PATCH_FILES "${CMAKE_CURRENT_LIST_DIR}/imgui.patch"
    NO_ADD_SUBDIR
)
FetchContent_MakeAvailable(imgui)

file(COPY
    "${imgui_SOURCE_DIR}/imconfig.h"
    "${imgui_SOURCE_DIR}/imgui_internal.h"
    "${imgui_SOURCE_DIR}/imgui.h"
    "${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.h"
    "${imgui_SOURCE_DIR}/misc/freetype/imgui_freetype.h"
    DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/Include/imgui"
)

configure_file(ImGui.h "${CMAKE_CURRENT_BINARY_DIR}/Include/ImGui.h" COPYONLY)
configure_file(imgui_config.h "${CMAKE_CURRENT_BINARY_DIR}/Include/imgui/imgui_config.h" COPYONLY)
configure_file(imgui_user.h "${CMAKE_CURRENT_BINARY_DIR}/Include/imgui/imgui_user.h" COPYONLY)
configure_file(imgui_user.cpp "${CMAKE_CURRENT_BINARY_DIR}/Source/imgui_user.cpp" COPYONLY)

set(imgui_debugger_files
    "${imgui_SOURCE_DIR}/misc/debuggers/imgui_lldb.py"
    "${imgui_SOURCE_DIR}/misc/debuggers/imgui.gdb"
    "${imgui_SOURCE_DIR}/misc/debuggers/imgui.natstepfilter"
    "${imgui_SOURCE_DIR}/misc/debuggers/imgui.natvis"
)
file(COPY
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/imstb_rectpack.h"
    "${imgui_SOURCE_DIR}/imstb_textedit.h"
    "${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp"
    "${imgui_SOURCE_DIR}/misc/freetype/imgui_freetype.cpp"
    ${imgui_debugger_files}
    DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/Source"
)

o3de_disable_warnings()

ly_add_target(
    NAME imgui ${PAL_TRAIT_MONOLITHIC_DRIVEN_LIBRARY_TYPE}
    NAMESPACE 3rdParty
    OUTPUT_NAME DearImGui
    NO_UNITY
    FILES_CMAKE files.cmake
    INCLUDE_DIRECTORIES
        PRIVATE
            "${CMAKE_CURRENT_BINARY_DIR}/Include/imgui"
        PUBLIC
            "${CMAKE_CURRENT_BINARY_DIR}/Include"
    COMPILE_DEFINITIONS
        PUBLIC
            IMGUI_USER_CONFIG="imgui/imgui_config.h"
            "$<$<BOOL:${LY_MONOLITHIC_GAME}>:IMGUI_STATIC_DEFINE>"
        INTERFACE
            "$<IF:$<AND:$<CONFIG:release>,$<NOT:$<BOOL:${O3DE_IMGUI_RELEASE_ENABLED}>>>,IMGUI_DISABLED,IMGUI_ENABLED>"
    BUILD_DEPENDENCIES
        PRIVATE
            3rdParty::freetype
        PUBLIC
            AZ::AzCore
)

set_target_properties(imgui PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    SYSTEM TRUE
)

include(GenerateExportHeader)
generate_export_header(imgui
    EXPORT_MACRO_NAME IMGUI_API
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/Include/imgui/imgui_export.h"
)

ly_install_files(
    FILES
        LICENSE.txt
        PackageInfo.json
        ${imgui_debugger_files}
    DESTINATION Code/3rdParty/imgui
)
