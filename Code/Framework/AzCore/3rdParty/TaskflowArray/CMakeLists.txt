#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

ly_add_target(
    NAME TaskflowArray HEADERONLY
    NAMESPACE 3rdParty
    INCLUDE_DIRECTORIES
        INTERFACE Include
)

ly_install_files(
    FILES LICENSE.txt
    DESTINATION 3rdParty/TaskflowArray
)
