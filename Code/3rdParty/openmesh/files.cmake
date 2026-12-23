#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

set(FILES
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/BinaryHelper.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/IOManager.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/OMFormat.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/reader/BaseReader.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/reader/OBJReader.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/reader/OFFReader.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/reader/OMReader.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/reader/PLYReader.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/reader/STLReader.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/BaseWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/OBJWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/OFFWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/OMWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/PLYWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/STLWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/IO/writer/VTKWriter.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Mesh/ArrayKernel.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Mesh/BaseKernel.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Mesh/PolyConnectivity.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Mesh/TriConnectivity.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/System/omstream.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Utils/BaseProperty.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Utils/Endian.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Utils/PropertyCreator.cc"
    "${openmesh_SOURCE_DIR}/src/OpenMesh/Core/Utils/RandomNumberGenerator.cc"
)
