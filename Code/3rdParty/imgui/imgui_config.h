/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include "imgui_export.h"

#include <AzCore/Math/Color.h>
#include <AzCore/Math/Vector2.h>
#include <AzCore/Math/Vector3.h>
#include <AzCore/Math/Vector4.h>

#define IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
#define IMGUI_ENABLE_FREETYPE
#define IMGUI_INCLUDE_IMGUI_USER_H

#define IM_VEC2_CLASS_EXTRA \
    ImVec2(const AZ::Vector2& value) : ImVec2(value.GetX(), value.GetY()) {} \
    operator AZ::Vector2() const { return AZ::Vector2(x, y); }

#define IM_VEC4_CLASS_EXTRA \
    ImVec4(const AZ::Vector4& value) : ImVec4(value.GetX(), value.GetY(), value.GetZ(), value.GetW()) {} \
    ImVec4(const AZ::Vector3& value, float w) : ImVec4(value.GetX(), value.GetY(), value.GetZ(), w) {} \
    ImVec4(const AZ::Color& value) : ImVec4(value.GetR(), value.GetG(), value.GetB(), value.GetA()) {} \
    operator AZ::Vector4() const { return AZ::Vector4(x, y, z, w); } \
    operator AZ::Color() const { return AZ::Color(x, y, z, w); }
