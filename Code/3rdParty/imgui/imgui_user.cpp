/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "imgui.h"

#include <AzCore/base.h>
#include <AzCore/std/algorithm.h>

namespace ImGui
{
    namespace
    {
        struct StringInput
        {
            AZStd::string& m_text;
            ImGuiInputTextCallback m_callback;
            void* m_userData;
        };

        int ResizeStringInput(ImGuiInputTextCallbackData* data)
        {
            auto& input = *static_cast<StringInput*>(data->UserData);
            if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
            {
                IM_ASSERT(data->Buf == input.m_text.data());
                input.m_text.resize_no_construct(data->BufTextLen);
                data->Buf = input.m_text.data();
                return 0;
            }
            if (input.m_callback)
            {
                data->UserData = input.m_userData;
                return input.m_callback(data);
            }
            return 0;
        }

        constexpr int PointCountChanged = -999;

        struct CurvePlot
        {
            AZ::Vector2 m_screenMin;
            AZ::Vector2 m_screenSize;
            AZ::Vector2 m_curveMin;
            AZ::Vector2 m_curveSize;

            AZ::Vector2 ToScreen(AZ::Vector2 point) const
            {
                const AZ::Vector2 fraction = (point - m_curveMin) / m_curveSize;
                return m_screenMin + m_screenSize * AZ::Vector2(fraction.GetX(), 1.0f - fraction.GetY());
            }

            AZ::Vector2 ToCurve(AZ::Vector2 position) const
            {
                const AZ::Vector2 fraction = (position - m_screenMin) / m_screenSize;
                return m_curveMin + m_curveSize * AZ::Vector2(fraction.GetX(), 1.0f - fraction.GetY());
            }
        };

        void UpdateCurveBounds(
            CurveGraphDataParams& graph,
            const PointEncapsulation* points,
            unsigned count,
            CurveDataRangeType rangeType)
        {
            AZ::Vector2 minimum = graph.minPoint;
            AZ::Vector2 maximum = graph.maxPoint;
            for (unsigned index = 0; index < count; ++index)
            {
                minimum = minimum.GetMin(points[index].point);
                maximum = maximum.GetMax(points[index].point);
            }
            if (rangeType == CurveDataRangeType::NORMALIZED)
            {
                minimum = minimum.GetMin(AZ::Vector2(graph.valueMin));
                maximum = maximum.GetMax(AZ::Vector2(graph.valueMax));
            }
            if (minimum.GetX() > maximum.GetX() || minimum.GetY() > maximum.GetY())
            {
                minimum = AZ::Vector2(graph.valueMin);
                maximum = AZ::Vector2(graph.valueMax);
            }
            const AZ::Vector2 extent = maximum - minimum;
            graph.minPoint = minimum;
            graph.maxPoint = maximum;
            graph.width = 1.0f;
            graph.height = 1.0f;
            if (extent.GetX() > 0.0f)
            {
                graph.width = extent.GetX();
            }
            if (extent.GetY() > 0.0f)
            {
                graph.height = extent.GetY();
            }
        }

        void DrawGrid(
            ImDrawList& drawList,
            const CurvePlot& plot,
            const CurveEditorWindowParams& params,
            CurveDataRangeType rangeType)
        {
            const ImU32 gridColor = GetColorU32(ImGuiCol_Border);
            const ImU32 textColor = GetColorU32(ImGuiCol_TextDisabled);
            const AZ::Vector2 screenMax = plot.m_screenMin + plot.m_screenSize;
            AZ::Vector2 axisStart = plot.m_curveMin;
            AZ::Vector2 axisRange = plot.m_curveSize;
            if (rangeType == CurveDataRangeType::NORMALIZED)
            {
                axisStart = AZ::Vector2::CreateZero();
                axisRange = AZ::Vector2(params.xAxisMaxValue, params.yAxisMaxValue);
            }

            char text[32];
            for (int index = 0; params.horizontalGridDivisions > 0 && index <= params.horizontalGridDivisions; ++index)
            {
                const float fraction = static_cast<float>(index) / params.horizontalGridDivisions;
                const float x = plot.m_screenMin.GetX() + plot.m_screenSize.GetX() * fraction;
                drawList.AddLine({ x, plot.m_screenMin.GetY() }, { x, screenMax.GetY() }, gridColor);
                azsnprintf(text, sizeof(text), "%.1f", axisStart.GetX() + axisRange.GetX() * fraction);
                drawList.AddText({ x - CalcTextSize(text).x * 0.5f, screenMax.GetY() }, textColor, text);
            }
            for (int index = 0; params.verticalGridDivisions > 0 && index <= params.verticalGridDivisions; ++index)
            {
                const float fraction = static_cast<float>(index) / params.verticalGridDivisions;
                const float y = screenMax.GetY() - plot.m_screenSize.GetY() * fraction;
                drawList.AddLine({ plot.m_screenMin.GetX(), y }, { screenMax.GetX(), y }, gridColor);
                azsnprintf(text, sizeof(text), "%.1f", axisStart.GetY() + axisRange.GetY() * fraction);
                drawList.AddText({ plot.m_screenMin.GetX() - CalcTextSize(text).x - 4.0f, y - GetTextLineHeight() * 0.5f }, textColor, text);
            }
        }

        void EditPoints(
            const CurvePlot& plot,
            PointEncapsulation* points,
            unsigned& count,
            CurveGraphDataParams& graph,
            float pointRadius,
            CurveDataRangeType rangeType)
        {
            CurvePointState& state = graph.curvePointState;
            const AZ::Vector2 mouse = GetMousePos();
            if (IsItemHovered())
            {
                float closestDistanceSq = pointRadius * pointRadius;
                for (unsigned index = 0; index < count; ++index)
                {
                    const float distanceSq = (plot.ToScreen(points[index].point) - mouse).GetLengthSq();
                    if (distanceSq <= closestDistanceSq)
                    {
                        state.hoverIndex = static_cast<int>(index);
                        closestDistanceSq = distanceSq;
                    }
                }
            }

            if (!IsItemActive())
            {
                return;
            }

            AZ::Vector2 minimum = plot.m_curveMin;
            AZ::Vector2 maximum = plot.m_curveMin + plot.m_curveSize;
            if (rangeType == CurveDataRangeType::NORMALIZED)
            {
                minimum = AZ::Vector2(graph.valueMin);
                maximum = AZ::Vector2(AZ::GetMax(graph.valueMin, graph.valueMax));
            }

            if (IsMouseClicked(ImGuiMouseButton_Left))
            {
                state.selectedIndex = state.hoverIndex;
                if (state.selectedIndex >= 0)
                {
                    state.startDragPoint = plot.ToScreen(points[state.selectedIndex].point);
                }

                if (IsMouseDoubleClicked(ImGuiMouseButton_Left))
                {
                    if (state.hoverIndex >= 0 && count > 2)
                    {
                        AZStd::move(points + state.hoverIndex + 1, points + count, points + state.hoverIndex);
                        --count;
                    }
                    else if (state.hoverIndex < 0 && count < graph.maximumPoints)
                    {
                        const AZ::Vector2 fraction = (mouse - plot.m_screenMin) / plot.m_screenSize;
                        if (fraction.GetClamp(AZ::Vector2::CreateZero(), AZ::Vector2::CreateOne()) != fraction)
                        {
                            return;
                        }
                        const AZ::Vector2 point = plot.ToCurve(mouse).GetClamp(minimum, maximum);
                        auto* insertion = AZStd::upper_bound(points, points + count, point.GetX(),
                            [](float x, const PointEncapsulation& candidate) { return x < candidate.point.x; });
                        AZStd::move_backward(insertion, points + count, points + count + 1);
                        *insertion = PointEncapsulation{ point };
                        ++count;
                    }
                    else
                    {
                        return;
                    }
                    state.hoverIndex = -1;
                    state.selectedIndex = -1;
                    state.changedPointIndex = PointCountChanged;
                }
            }
            else if (state.selectedIndex >= 0 && IsMouseDragging(ImGuiMouseButton_Left))
            {
                const auto index = static_cast<unsigned>(state.selectedIndex);
                const AZ::Vector2 dragStart = state.startDragPoint;
                const AZ::Vector2 dragDelta = GetMouseDragDelta(ImGuiMouseButton_Left);
                AZ::Vector2 point = plot.ToCurve(dragStart + dragDelta).GetClamp(minimum, maximum);
                float left = minimum.GetX();
                float right = maximum.GetX();
                if (index > 0)
                {
                    left = AZ::GetMax(left, points[index - 1].point.x);
                }
                if (index + 1 < count)
                {
                    right = AZ::GetMin(right, points[index + 1].point.x);
                }
                if (left > right)
                {
                    return;
                }
                point.SetX(AZ::GetClamp(point.GetX(), left, right));
                if (static_cast<AZ::Vector2>(points[index].point) != point)
                {
                    points[index].point = point;
                    state.changedPointIndex = state.selectedIndex + 1;
                }
            }
        }

        void DrawPoints(
            ImDrawList& drawList,
            const CurvePlot& plot,
            const PointEncapsulation* points,
            unsigned count,
            const CurvePointState& state,
            float pointRadius,
            CurveType curveType)
        {
            const ImU32 lineColor = GetColorU32(ImGuiCol_PlotLines);
            const ImU32 highlightColor = GetColorU32(ImGuiCol_PlotLinesHovered);
            for (unsigned index = 1; index < count; ++index)
            {
                const AZ::Vector2 from = points[index - 1].point;
                const AZ::Vector2 to = points[index].point;
                if (curveType == CurveType::BEZIER)
                {
                    const AZ::Vector2 outgoing = points[index - 1].controlPoint2;
                    const AZ::Vector2 incoming = points[index].controlPoint1;
                    drawList.AddBezierCubic(
                        plot.ToScreen(from), plot.ToScreen(from + outgoing), plot.ToScreen(to + incoming),
                        plot.ToScreen(to), lineColor, 1.0f);
                }
                else
                {
                    drawList.AddLine(plot.ToScreen(from), plot.ToScreen(to), lineColor);
                }
            }
            for (unsigned index = 0; index < count; ++index)
            {
                const AZ::Vector2 center = plot.ToScreen(points[index].point);
                const AZ::Vector2 horizontal(pointRadius, 0.0f);
                const AZ::Vector2 vertical(0.0f, pointRadius);
                const bool selected = static_cast<int>(index) == state.selectedIndex;
                const bool hovered = static_cast<int>(index) == state.hoverIndex;
                ImU32 pointColor = lineColor;
                float thickness = 1.0f;
                if (selected || hovered)
                {
                    pointColor = highlightColor;
                }
                if (selected)
                {
                    thickness = 2.0f;
                }
                drawList.AddQuad(center - horizontal, center - vertical, center + horizontal, center + vertical, pointColor, thickness);
                if (hovered)
                {
                    SetTooltip("(%.2f, %.2f)", points[index].point.x, points[index].point.y);
                }
            }
        }
    }

    bool ColorEdit3(
        const char* label,
        AZ::Color& color,
        ImGuiColorEditFlags flags)
    {
        float rgba[4];
        color.StoreToFloat4(rgba);
        if (!ColorEdit3(label, rgba, flags))
        {
            return false;
        }
        color.Set(rgba);
        return true;
    }

    bool ColorEdit4(
        const char* label,
        AZ::Color& color,
        ImGuiColorEditFlags flags)
    {
        float rgba[4];
        color.StoreToFloat4(rgba);
        if (!ColorEdit4(label, rgba, flags))
        {
            return false;
        }
        color.Set(rgba);
        return true;
    }

    bool InputText(
        const char* label,
        AZStd::string& text,
        ImGuiInputTextFlags flags,
        ImGuiInputTextCallback callback,
        void* userData)
    {
        IM_ASSERT((flags & ImGuiInputTextFlags_CallbackResize) == 0);
        StringInput input{ text, callback, userData };
        return InputText(label, text.data(), text.capacity() + 1, flags | ImGuiInputTextFlags_CallbackResize, ResizeStringInput, &input);
    }

    int EditorCurve(
        PointEncapsulation* points,
        unsigned& pointCount,
        CurveEditorWindowParams& params,
        CurveType& curveType,
        CurveEditorFlags flags,
        CurveDataRangeType rangeType,
        CurveOptions& options)
    {
        CurveGraphDataParams& graph = params.graphParams;
        CurvePointState& state = graph.curvePointState;
        state.hoverIndex = -1;
        state.changedPointIndex = -1;
        if (state.selectedIndex >= 0 && static_cast<unsigned>(state.selectedIndex) >= pointCount)
        {
            state.selectedIndex = -1;
        }

        PushID(params.label);
        TextUnformatted(params.label);
        int interpolation = 0;
        if (curveType == CurveType::BEZIER)
        {
            interpolation = 1;
        }
        if (Combo("Curve Type", &interpolation, "Linear\0Bezier\0"))
        {
            curveType = CurveType::LINEAR;
            if (interpolation == 1)
            {
                curveType = CurveType::BEZIER;
            }
        }

        AZ::Vector2 childSize(params.width, params.height);
        if (params.editorSize.x >= 0.0f)
        {
            childSize.SetX(params.editorSize.x);
        }
        if (params.editorSize.y >= 0.0f)
        {
            childSize.SetY(params.editorSize.y);
        }
        PushStyleVar(ImGuiStyleVar_FramePadding, AZ::Vector2(params.padding));
        PushStyleColor(ImGuiCol_FrameBg, params.backgroundColor);
        const bool visible = BeginChild("##curve", childSize, ImGuiChildFlags_FrameStyle, ImGuiWindowFlags_NoScrollbar);
        PopStyleColor();
        PopStyleVar();

        if (visible && points)
        {
            const bool showGrid = (static_cast<int>(flags) & static_cast<int>(CurveEditorFlags::SHOW_GRID)) != 0;
            const float lineHeight = GetTextLineHeight();
            float leftGutter = 0.0f;
            float gridLabelHeight = 0.0f;
            if (showGrid)
            {
                leftGutter = CalcTextSize("-000.0").x + 4.0f;
                gridLabelHeight = lineHeight;
            }
            const AZ::Vector2 graphOffset(leftGutter, lineHeight);
            const AZ::Vector2 graphInsets = graphOffset + AZ::Vector2(leftGutter, lineHeight + gridLabelHeight);
            const AZ::Vector2 available = GetContentRegionAvail();
            const AZ::Vector2 plotSize = available - graphInsets;
            if (plotSize.GetX() > 0.0f && plotSize.GetY() > 0.0f)
            {
                UpdateCurveBounds(graph, points, pointCount, rangeType);
                InvisibleButton("##plot", available);
                const AZ::Vector2 canvasMin = GetItemRectMin();
                const CurvePlot plot{ canvasMin + graphOffset, plotSize, graph.minPoint, AZ::Vector2(graph.width, graph.height) };
                const float pointRadius = AZ::GetMax(1.0f, static_cast<float>(params.pointSize));
                EditPoints(plot, points, pointCount, graph, pointRadius, rangeType);

                ImDrawList& drawList = *GetWindowDrawList();
                const ImU32 labelColor = GetColorU32(ImGuiCol_Text);
                drawList.AddText(plot.m_screenMin - AZ::Vector2(0.0f, lineHeight), labelColor, params.yAxisLabel);
                const AZ::Vector2 screenMax = plot.m_screenMin + plot.m_screenSize;
                drawList.AddText(
                    { screenMax.GetX() - CalcTextSize(params.xAxisLabel).x,
                      screenMax.GetY() + gridLabelHeight }, labelColor, params.xAxisLabel);
                const ImU32 edgeColor = ColorConvertFloat4ToU32(params.edgeColor);
                drawList.AddRect(plot.m_screenMin, screenMax, edgeColor);
                if (showGrid)
                {
                    DrawGrid(drawList, plot, params, rangeType);
                }
                drawList.PushClipRect(plot.m_screenMin, screenMax, true);
                DrawPoints(drawList, plot, points, pointCount, state, pointRadius, curveType);
                drawList.PopClipRect();
            }
        }
        EndChild();

        if (Button("Save curve"))
        {
            options.saveData = true;
        }
        PopID();
        return state.changedPointIndex;
    }
}
