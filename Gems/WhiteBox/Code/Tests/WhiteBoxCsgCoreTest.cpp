/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/UnitTest/TestTypes.h>
#include <Core/WhiteBoxCsgCore.h>

namespace UnitTest
{
    namespace
    {
        constexpr double Tolerance = 1e-6;

        // Two triangles whose second copy of the shared edge is moved by 'offset' along x. The edge lies at
        // x = 0.5 * Tolerance - 1e-12, just below a multiple of half the tolerance (a boundary of a rounding grid).
        WhiteBox::Csg::TriangleMesh TwoTrianglesSharingAnEdge(const double offset)
        {
            const double x = 0.5 * Tolerance - 1e-12;
            WhiteBox::Csg::TriangleMesh mesh;
            mesh.m_positions = { x, 0.0, 0.0, x, 1.0, 0.0, 1.0, 0.0, 0.0, x + offset, 0.0, 0.0, -1.0, 0.0, 0.0, x + offset, 1.0, 0.0 };
            mesh.m_indices = { 0, 1, 2, 3, 4, 5 };
            return mesh;
        }
    } // namespace

    TEST(WhiteBoxCsgCore, WeldVertices_CopiesCloserThanToleranceAcrossACellBoundary_AreWelded)
    {
        WhiteBox::Csg::TriangleMesh mesh = TwoTrianglesSharingAnEdge(2e-12);
        WhiteBox::Csg::WeldVertices(mesh, Tolerance);
        EXPECT_EQ(4u, mesh.VertexCount());
        EXPECT_EQ(2u, mesh.TriangleCount());
    }

    TEST(WhiteBoxCsgCore, WeldVertices_CopiesWithinTolerance_AreWelded)
    {
        WhiteBox::Csg::TriangleMesh mesh = TwoTrianglesSharingAnEdge(0.9 * Tolerance);
        WhiteBox::Csg::WeldVertices(mesh, Tolerance);
        EXPECT_EQ(4u, mesh.VertexCount());
    }

    TEST(WhiteBoxCsgCore, WeldVertices_CopiesFartherThanTolerance_StaySeparate)
    {
        WhiteBox::Csg::TriangleMesh mesh = TwoTrianglesSharingAnEdge(1.5 * Tolerance);
        WhiteBox::Csg::WeldVertices(mesh, Tolerance);
        EXPECT_EQ(6u, mesh.VertexCount());
    }

    TEST(WhiteBoxCsgCore, WeldVertices_CubeTriangleSoup_WeldsToEightVertices)
    {
        const double corners[8][3] = { { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } };
        const int faces[12][3] = { { 0, 2, 1 }, { 0, 3, 2 }, { 4, 5, 6 }, { 4, 6, 7 }, { 0, 1, 5 }, { 0, 5, 4 },
                                   { 1, 2, 6 }, { 1, 6, 5 }, { 2, 3, 7 }, { 2, 7, 6 }, { 3, 0, 4 }, { 3, 4, 7 } };
        WhiteBox::Csg::TriangleMesh mesh;
        uint32_t index = 0;
        for (const auto& face : faces)
        {
            for (const int corner : face)
            {
                mesh.m_positions.insert(mesh.m_positions.end(), { corners[corner][0], corners[corner][1], corners[corner][2] });
                mesh.m_indices.push_back(index++);
            }
        }
        WhiteBox::Csg::WeldVertices(mesh, Tolerance);
        EXPECT_EQ(8u, mesh.VertexCount());
        EXPECT_EQ(12u, mesh.TriangleCount());
    }

    TEST(WhiteBoxCsgCore, WeldVertices_TriangleCollapsingToALine_IsDropped)
    {
        WhiteBox::Csg::TriangleMesh mesh;
        mesh.m_positions = { 0.0, 0.0, 0.0, 1e-9, 0.0, 0.0, 1.0, 0.0, 0.0 };
        mesh.m_indices = { 0, 1, 2 };
        WhiteBox::Csg::WeldVertices(mesh, Tolerance);
        EXPECT_EQ(0u, mesh.TriangleCount());
    }
} // namespace UnitTest
