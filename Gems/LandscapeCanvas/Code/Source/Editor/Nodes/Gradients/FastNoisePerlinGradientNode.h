/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

// Qt
#include <QString>

// Landscape Canvas
#include <Editor/Core/Core.h>
#include <Editor/Nodes/Gradients/BaseGradientNode.h>

namespace AZ
{
    class ReflectContext;
}

namespace LandscapeCanvas
{
    class FastNoisePerlinGradientNode : public BaseGradientNode
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoisePerlinGradientNode, AZ::SystemAllocator);
        AZ_RTTI(FastNoisePerlinGradientNode, "{9388BFD8-3B71-45B3-8BDB-D1E18780026A}", BaseGradientNode);

        static void Reflect(AZ::ReflectContext* context);

        FastNoisePerlinGradientNode() = default;
        explicit FastNoisePerlinGradientNode(GraphModel::GraphPtr graph);

        static const char* TITLE;
        const char* GetTitle() const override { return TITLE; }
        const char* GetSubTitle() const override { return LandscapeCanvas::GRADIENT_GENERATOR_TITLE; }

        const BaseNodeType GetBaseNodeType() const override { return BaseNode::GradientGenerator; }
    };
}
