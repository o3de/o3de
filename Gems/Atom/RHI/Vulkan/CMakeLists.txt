#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

o3de_gem_setup("Atom_RHI_Vulkan")

add_subdirectory(Code)

o3de_create_alias(NAME ${gem_name}.HeadlessServers NAMESPACE Gem)
