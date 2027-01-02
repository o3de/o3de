#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_fetch_content(fastnoiselite
    VERSION "1.1.1"
    LICENSE "MIT"
    URL "https://github.com/Auburn/FastNoiseLite/archive/refs/tags/v1.1.1.tar.gz"
    URL_HASH "8b1d439af1ae88eaf8d3d0838540796dfc92ddd216230b2816f0c5bcbb3c9824"
    GIT "https://github.com/Auburn/FastNoiseLite.git"
    GIT_HASH "7ccfbc16eb1c932568f177d63a9ba51d89bbe516"
    NO_ADD_SUBDIR
)
FetchContent_MakeAvailable(fastnoiselite)

file(
    COPY "${fastnoiselite_SOURCE_DIR}/Cpp/FastNoiseLite.h"
    DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/Include"
)

ly_add_target(
    NAME fastnoiselite HEADERONLY
    NAMESPACE 3rdParty
)

target_include_directories(fastnoiselite SYSTEM INTERFACE "${CMAKE_CURRENT_BINARY_DIR}/Include")

ly_install_files(
    FILES
        LICENSE.txt
        PackageInfo.json
    DESTINATION Gems/FastNoise/3rdParty/fastnoiselite
)
