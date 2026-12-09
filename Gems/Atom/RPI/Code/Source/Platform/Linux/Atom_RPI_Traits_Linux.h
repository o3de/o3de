/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */
#pragma once

// MaskedOcclusionCulling (Intel) only provides x86 SSE/AVX2/AVX512 kernels and unconditionally
// includes <immintrin.h>, so it is unavailable on Linux AArch64.
#if defined(__aarch64__) || defined(_M_ARM64)
#define AZ_TRAIT_MASKED_OCCLUSION_CULLING_SUPPORTED 0
#else
#define AZ_TRAIT_MASKED_OCCLUSION_CULLING_SUPPORTED 1
#endif

// size of the sampler array in the SceneMaterialSrg
// Note: this must be the same value as the AZ_TRAITS_SCENE_MATERIALS_MAX_SAMPLERS define in the AzslcHeader.azsli
#define AZ_TRAITS_SCENE_MATERIALS_MAX_SAMPLERS 8