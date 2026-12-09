#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

set(FILES
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/Decimater/Observer.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/Utils/conio.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/Utils/Gnuplot.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/Utils/Timer.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/VDPM/VFront.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/VDPM/VHierarchy.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/VDPM/VHierarchyNodeIndex.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/VDPM/VHierarchyWindow.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/VDPM/ViewingParameters.cc"
)

if(WIN32 AND NOT MINGW)
    list(APPEND FILES "${openmesh_SOURCE_DIR}/src/OpenMesh/Tools/Utils/getopt.c")
endif()
