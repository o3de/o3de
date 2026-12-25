/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include "Vector3Parameter.h"

namespace EMotionFX
{
    class Vector3GizmoParameter
        : public Vector3Parameter
    {
    public:
        AZ_RTTI(Vector3GizmoParameter, "{67A19A92-14A1-4A45-AE3B-DF5A8AB62E68}", Vector3Parameter)
        AZ_CLASS_ALLOCATOR_DECL

        Vector3GizmoParameter()
            : Vector3Parameter()
        {}

        static void Reflect(AZ::ReflectContext* context);

        const char* GetTypeDisplayName() const override;

        //! Where the Animation Editor draws the translation gizmo. Editor only: the value itself is never converted.
        //! Actor draws the gizmo relative to the actor and stores the drags in the actor's space, which suits
        //! a solver whose Goal Space is Actor.
        enum class GizmoSpace : AZ::u8
        {
            World = 0,
            Actor = 1
        };

        GizmoSpace GetGizmoSpace() const { return m_gizmoSpace; }
        void SetGizmoSpace(GizmoSpace gizmoSpace) { m_gizmoSpace = gizmoSpace; }

    private:
        GizmoSpace m_gizmoSpace = GizmoSpace::World;
    };
}

namespace AZ
{
    AZ_TYPE_INFO_SPECIALIZE(EMotionFX::Vector3GizmoParameter::GizmoSpace, "{0AD0CDB7-B430-48FE-A662-B05ABEE441E6}");
}
