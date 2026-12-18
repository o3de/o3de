/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <QString>

#include <Editor/Nodes/BaseNode.h>
#include <Editor/Nodes/Gradients/BaseGradientNode.h>

namespace LandscapeCanvas
{
    class FastNoiseConstantGradientNode : public BaseGradientNode
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoiseConstantGradientNode, AZ::SystemAllocator);
        AZ_RTTI(FastNoiseConstantGradientNode, "{49721E4C-B180-4CF6-8C90-755AB3773579}", BaseGradientNode);

        static void Reflect(AZ::ReflectContext* context);

        FastNoiseConstantGradientNode() = default;
        explicit FastNoiseConstantGradientNode(GraphModel::GraphPtr graph);

        static const char* TITLE;
        const char* GetTitle() const override { return TITLE; }
        const char* GetSubTitle() const override { return LandscapeCanvas::GRADIENT_GENERATOR_TITLE; }

        const BaseNodeType GetBaseNodeType() const override { return BaseNode::GradientGenerator; }
    };
} // namespace LandscapeCanvas
