/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <Editor/Nodes/Gradients/FastNoiseConstantGradientNode.h>

namespace LandscapeCanvas
{
    void FastNoiseConstantGradientNode::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoiseConstantGradientNode, BaseGradientNode>()
                ->Version(0)
                ;
        }
    }

    const char* FastNoiseConstantGradientNode::TITLE = "FastNoiseConstant";

    FastNoiseConstantGradientNode::FastNoiseConstantGradientNode(GraphModel::GraphPtr graph)
        : BaseGradientNode(graph)
    {
        RegisterSlots();
        CreateSlotData();
    }
} // namespace LandscapeCanvas
