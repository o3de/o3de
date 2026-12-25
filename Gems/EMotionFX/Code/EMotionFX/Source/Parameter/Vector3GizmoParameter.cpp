/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "Vector3GizmoParameter.h"

#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <EMotionFX/Source/Allocators.h>
#include <MCore/Source/AttributeVector3.h>

namespace EMotionFX
{
    AZ_CLASS_ALLOCATOR_IMPL(Vector3GizmoParameter, AnimGraphAllocator)


    void Vector3GizmoParameter::Reflect(AZ::ReflectContext* context)
    {
        AZ::SerializeContext* serializeContext = azrtti_cast<AZ::SerializeContext*>(context);
        if (!serializeContext)
        {
            return;
        }

        serializeContext->Class<Vector3GizmoParameter, Vector3Parameter>()
            ->Version(1)
            ->Field("gizmoSpace", &Vector3GizmoParameter::m_gizmoSpace)
        ;

        AZ::EditContext* editContext = serializeContext->GetEditContext();
        if (!editContext)
        {
            return;
        }

        editContext->Enum<GizmoSpace>("Gizmo space", "")
            ->Value("World", GizmoSpace::World)
            ->Value("Actor", GizmoSpace::Actor)
        ;

        editContext->Class<Vector3GizmoParameter>("Vector3 gizmo parameter", "")
            ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
            ->DataElement(AZ::Edit::UIHandlers::ComboBox, &Vector3GizmoParameter::m_gizmoSpace, "Gizmo space",
                "Where the Animation Editor draws the translation gizmo. World: at the value as a world position. "
                "Actor: relative to the actor, so dragging it stores a position in the actor's space. "
                "This only affects the gizmo; set the Goal Space of the IK or Look At node that reads the value to match.")
            ;
    }


    const char* Vector3GizmoParameter::GetTypeDisplayName() const
    {
        return "Vector3 gizmo";
    }
}
