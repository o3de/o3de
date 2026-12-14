/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzQtComponents/Utilities/QtPluginPaths.h>
#include <AzToolsFramework/UnitTest/AzToolsFrameworkTestHelpers.h>

#include <QApplication>

#include "ViewportCameraSelectorWindow_Internals.h"

// The camera list holds the editor's cameras: a camera is listed when it is an editor entity (simulation cameras are not),
// once, and until it is removed. The tools application fixture provides the editor entity context.
class CameraEditorUITests
    : public UnitTest::ToolsApplicationFixture<>
{
};

TEST_F(CameraEditorUITests, TestCameraListModelAddAndRemove)
{
    QScopedPointer<Camera::Internal::CameraListModel> model(
        new Camera::Internal::CameraListModel(nullptr));
    const int initialRowCount = model->rowCount();

    int expectedAdds = 0;
    int expectedRemoves = 0;
    QObject::connect(model.get(), &QAbstractItemModel::rowsAboutToBeInserted, [&]() {
        EXPECT_TRUE(expectedAdds > 0);
        expectedAdds -= 1;
    });
    QObject::connect(model.get(), &QAbstractItemModel::rowsAboutToBeRemoved, [&]() {
        EXPECT_TRUE(expectedRemoves > 0);
        expectedRemoves -= 1;
    });

    const AZ::EntityId e1 = UnitTest::CreateDefaultEditorEntity("Camera1");
    const AZ::EntityId e2 = UnitTest::CreateDefaultEditorEntity("Camera2");
    const AZ::EntityId notInEditor{ 3 }; // no editor entity has this id
    ASSERT_TRUE(e1.IsValid());
    ASSERT_TRUE(e2.IsValid());

    using CameraNotificationBus = AZ::EBus<Camera::CameraNotifications>;

    expectedAdds = 2;
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraAdded, e1);
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraAdded, e2);
    EXPECT_EQ(0, expectedAdds);
    EXPECT_EQ(initialRowCount + 2, model->rowCount());

    // a camera already listed, and one that is not an editor entity, add nothing
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraAdded, e1);
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraAdded, notInEditor);
    EXPECT_EQ(initialRowCount + 2, model->rowCount());

    expectedRemoves = 2;
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraRemoved, e1);
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraRemoved, e2);
    // a camera never listed is ignored
    CameraNotificationBus::Broadcast(&CameraNotificationBus::Events::OnCameraRemoved, notInEditor);
    EXPECT_EQ(0, expectedRemoves);
    EXPECT_EQ(initialRowCount, model->rowCount());
}

AZTEST_EXPORT int AZ_UNIT_TEST_HOOK_NAME(int argc, char** argv)
{
    ::testing::InitGoogleMock(&argc, argv);
    AzQtComponents::PrepareQtPaths();
    QApplication app(argc, argv);
    AZ::Test::printUnusedParametersWarning(argc, argv);
    AZ::Test::addTestEnvironments({ DEFAULT_UNIT_TEST_ENV });
    int result = RUN_ALL_TESTS();
    return result;
}

IMPLEMENT_TEST_EXECUTABLE_MAIN();
