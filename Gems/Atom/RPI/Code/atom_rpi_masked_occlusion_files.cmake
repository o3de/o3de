#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(FILES
    External/MaskedOcclusionCulling/MaskedOcclusionCulling.h
    External/MaskedOcclusionCulling/MaskedOcclusionCullingCommon.inl
)

set(SKIP_UNITY_BUILD_INCLUSION_FILES
    External/MaskedOcclusionCulling/MaskedOcclusionCulling.cpp
    External/MaskedOcclusionCulling/MaskedOcclusionCullingAVX2.cpp
    External/MaskedOcclusionCulling/MaskedOcclusionCullingAVX512.cpp
)
