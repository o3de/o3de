/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include "imgui.h"

#include <AzCore/std/string/string.h>
#include <AzCore/std/string/string_view.h>

#include <cfloat>

namespace ImGui
{
    //! Edit RGB while preserving alpha, or edit all four color channels.
    IMGUI_API bool ColorEdit3(
        const char* label,
        AZ::Color& color,
        ImGuiColorEditFlags flags = 0);

    IMGUI_API bool ColorEdit4(
        const char* label,
        AZ::Color& color,
        ImGuiColorEditFlags flags = 0);

    //! The input field grows the string as needed and forwards callbacks other than CallbackResize.
    IMGUI_API bool InputText(
        const char* label,
        AZStd::string& text,
        ImGuiInputTextFlags flags = 0,
        ImGuiInputTextCallback callback = nullptr,
        void* userData = nullptr);

    inline void TextUnformatted(AZStd::string_view text)
    {
        if (text.empty())
        {
            TextUnformatted("");
            return;
        }
        TextUnformatted(text.data(), text.data() + text.size());
    }

    struct PointEncapsulation
    {
        ImVec2 point{};
        ImVec2 controlPoint1{}; //!< Incoming Bezier handle offset from the point.
        ImVec2 controlPoint2{}; //!< Outgoing Bezier handle offset from the point.
    };

    struct CurvePointState
    {
        int hoverIndex = -1;
        int selectedIndex = -1;
        int changedPointIndex = -1;
        ImVec2 startDragPoint{};
    };

    struct CurveGraphDataParams
    {
        CurvePointState curvePointState;
        ImVec2 minPoint{ FLT_MAX, FLT_MAX };
        ImVec2 maxPoint{ -FLT_MAX, -FLT_MAX };
        float valueMax = 1.0f;
        float valueMin = 0.0f;
        unsigned maximumPoints = 1;
        float width = 0.0f;
        float height = 0.0f;
    };

    struct CurveEditorWindowParams
    {
        const char* label = "unknown";
        ImVec2 editorSize{ -1.0f, -1.0f };
        float height = 600.0f;
        float width = 600.0f;
        float padding = 10.0f;
        const char* xAxisLabel = "x-axis";
        float xAxisMaxValue = 1.0f;
        const char* yAxisLabel = "y-axis";
        float yAxisMaxValue = 1.0f;
        ImVec4 edgeColor{};
        ImVec4 backgroundColor{ 0.5f, 0.5f, 0.5f, 1.0f };
        int horizontalGridDivisions = 5;
        int verticalGridDivisions = 5;
        int pointSize = 10;
        CurveGraphDataParams graphParams;
    };

    enum class CurveEditorFlags
    {
        NONE = 0,
        SHOW_GRID = 1 << 1,
    };

    enum class CurveType
    {
        LINEAR = 1 << 1,
        BEZIER = 1 << 2,
    };

    enum class CurveDataRangeType
    {
        ABS = 1 << 1, //!< Label the axes in native curve units.
        NORMALIZED = 1 << 2, //!< Label the normalized axes using their configured display maxima.
    };

    struct CurveOptions
    {
        bool saveData = false;
    };

    //! Edit points ordered by X in caller-owned storage with capacity for maximumPoints.
    //! Returns the one-based index of a moved point, -999 when the point count changes, or -1 when unchanged.
    IMGUI_API int EditorCurve(
        PointEncapsulation* points,
        unsigned& pointCount,
        CurveEditorWindowParams& params,
        CurveType& curveType,
        CurveEditorFlags flags,
        CurveDataRangeType rangeType,
        CurveOptions& options);
}
