#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(ATOM_RHI_TRAIT_BUILD_SUPPORTS_TEST TRUE)
set(ATOM_RHI_TRAIT_BUILD_SUPPORTS_EDIT TRUE)
if(O3DE_MONOLITHIC_GAME)
    set(PAL_TRAIT_BUILD_RENDERDOC_SUPPORTED FALSE)
else()
    set(PAL_TRAIT_BUILD_RENDERDOC_SUPPORTED TRUE)
endif()
o3de_set_alias(O3DE_RENDERDOC_PATH LY_RENDERDOC_PATH)
set(O3DE_RENDERDOC_PATH "$ENV{PROGRAMFILES}/RenderDoc" CACHE PATH "Path to RenderDoc.")
