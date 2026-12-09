#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set (PAL_TRAIT_BUILD_ATOM_RPI_ASSETS_SUPPORTED TRUE)

# Masked occlusion culling is implemented with Intel's MaskedOcclusionCulling library, which only
# ships x86 (SSE/AVX2/AVX512) SIMD kernels. Its CompilerSpecific.inl unconditionally includes
# <immintrin.h>, so it cannot be compiled for Linux AArch64.
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set (PAL_TRAIT_BUILD_ATOM_RPI_MASKED_OCCLUSION_CULLING_SUPPORTED FALSE)
else()
    set (PAL_TRAIT_BUILD_ATOM_RPI_MASKED_OCCLUSION_CULLING_SUPPORTED TRUE)
endif()
