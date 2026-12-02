/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>
#include <AzQtComponents/Components/FancyDocking.h>

#include <QApplication>

namespace AzQtComponents
{
    static StyledDockWidget* CreatePane(const QString& name, QMainWindow& window)
    {
        auto* pane = new StyledDockWidget(name, &window);
        pane->setObjectName(name);
        pane->setWidget(new QWidget);
        return pane;
    }

    static bool HasNativeDockSlot(const QByteArray& state, const QString& name, Qt::DockWidgetArea area)
    {
        QMainWindow window;
        QDockWidget dock(&window);
        dock.setObjectName(name);
        return window.restoreState(state) && window.dockWidgetArea(&dock) == area;
    }

    TEST(FancyDockingTests, RestoreState_KeepsPanesInTheirSavedTabGroup)
    {
        int argc = 1;
        char applicationName[] = "FancyDockingTests";
        char* argv[] = { applicationName, nullptr };
        QApplication application(argc, argv);

        const QString firstPaneName = "FirstPane";
        const QString secondPaneName = "SecondPane";
        DockMainWindow source;
        FancyDocking sourceDocking(&source);
        auto* sourceTabs = sourceDocking.createTabWidget(&source, nullptr);
        const QString groupName = sourceTabs->parentWidget()->objectName();
        source.addDockWidget(Qt::BottomDockWidgetArea, qobject_cast<QDockWidget*>(sourceTabs->parentWidget()));
        auto* standalonePane = CreatePane(firstPaneName, source);
        source.addDockWidget(Qt::RightDockWidgetArea, standalonePane);
        source.show();
        application.processEvents();

        // Save the pane in the native layout, then retain that entry as a placeholder while tabbing the pane.
        const QByteArray nativeState = source.saveState();
        delete standalonePane;
        ASSERT_TRUE(source.restoreState(nativeState));
        sourceTabs->addTab(CreatePane(firstPaneName, source));
        sourceTabs->addTab(CreatePane(secondPaneName, source));
        sourceTabs->setCurrentIndex(1);
        ASSERT_TRUE(HasNativeDockSlot(source.saveState(), firstPaneName, Qt::RightDockWidgetArea))
            << "The fixture must retain a native dock slot for the tabbed pane.";
        const QByteArray savedState = sourceDocking.saveState();

        DockMainWindow target;
        FancyDocking targetDocking(&target);
        auto* firstPane = CreatePane(firstPaneName, target);
        auto* secondPane = CreatePane(secondPaneName, target);
        target.addDockWidget(Qt::RightDockWidgetArea, firstPane);
        target.addDockWidget(Qt::RightDockWidgetArea, secondPane);
        target.show();
        application.processEvents();

        ASSERT_TRUE(targetDocking.restoreState(savedState));
        application.processEvents();
        auto* restoredGroup = target.findChild<QDockWidget*>(groupName);
        ASSERT_NE(restoredGroup, nullptr);
        EXPECT_EQ(target.dockWidgetArea(restoredGroup), Qt::BottomDockWidgetArea);
        auto* restoredTabs = qobject_cast<DockTabWidget*>(restoredGroup->widget());
        ASSERT_NE(restoredTabs, nullptr);
        ASSERT_EQ(restoredTabs->count(), 2);
        EXPECT_EQ(restoredTabs->widget(0), firstPane);
        EXPECT_EQ(restoredTabs->currentWidget(), secondPane);
        EXPECT_TRUE(secondPane->isVisible());
    }

    TEST(FancyDockingTests, RestoreState_KeepsTheTabGroupInItsFloatingWindow)
    {
        int argc = 1;
        char applicationName[] = "FancyDockingTests";
        char* argv[] = { applicationName, nullptr };
        QApplication application(argc, argv);

        const QString firstPaneName = "FirstPane";
        const QString secondPaneName = "SecondPane";
        DockMainWindow source;
        FancyDocking sourceDocking(&source);
        auto* oldTabs = sourceDocking.createTabWidget(&source, nullptr);
        auto* oldGroup = qobject_cast<QDockWidget*>(oldTabs->parentWidget());
        const QString groupName = oldGroup->objectName();
        source.addDockWidget(Qt::LeftDockWidgetArea, oldGroup);
        source.show();
        application.processEvents();

        // Retain the group's previous dock slot in the outer window.
        const QByteArray outerState = source.saveState();
        delete oldGroup;
        ASSERT_TRUE(source.restoreState(outerState));

        auto* floatedPane = CreatePane(firstPaneName, source);
        sourceDocking.makeDockWidgetFloating(floatedPane, QRect(100, 100, 640, 440));
        auto* floatingWindow = qobject_cast<QMainWindow*>(floatedPane->parentWidget());
        ASSERT_NE(floatingWindow, nullptr);
        ASSERT_NE(floatingWindow, &source);
        auto* sourceTabs = sourceDocking.createTabWidget(floatingWindow, nullptr, groupName);
        auto* sourceGroup = qobject_cast<QDockWidget*>(sourceTabs->parentWidget());
        floatingWindow->addDockWidget(Qt::BottomDockWidgetArea, sourceGroup);
        sourceGroup->show();
        sourceTabs->addTab(floatedPane);
        sourceTabs->addTab(CreatePane(secondPaneName, source));
        sourceTabs->setCurrentIndex(1);
        application.processEvents();
        ASSERT_TRUE(HasNativeDockSlot(source.saveState(), groupName, Qt::LeftDockWidgetArea))
            << "The fixture must retain the floating group's previous dock slot.";
        const QByteArray savedState = sourceDocking.saveState();

        DockMainWindow target;
        FancyDocking targetDocking(&target);
        auto* firstPane = CreatePane(firstPaneName, target);
        auto* secondPane = CreatePane(secondPaneName, target);
        target.addDockWidget(Qt::RightDockWidgetArea, firstPane);
        target.addDockWidget(Qt::RightDockWidgetArea, secondPane);

        // Restore at startup and again with the window already shown.
        for (int restore = 0; restore < 2; ++restore)
        {
            SCOPED_TRACE(restore);
            ASSERT_TRUE(targetDocking.restoreState(savedState));
            target.show();
            application.processEvents();
            auto* restoredGroup = target.findChild<QDockWidget*>(groupName);
            ASSERT_NE(restoredGroup, nullptr);
            auto* owner = qobject_cast<QMainWindow*>(restoredGroup->parentWidget());
            ASSERT_NE(owner, nullptr);
            ASSERT_NE(owner, &target);
            auto* floatingDock = qobject_cast<QDockWidget*>(owner->parentWidget());
            ASSERT_NE(floatingDock, nullptr);
            EXPECT_TRUE(floatingDock->isFloating());
            EXPECT_EQ(owner->dockWidgetArea(restoredGroup), Qt::BottomDockWidgetArea);
            auto* restoredTabs = qobject_cast<DockTabWidget*>(restoredGroup->widget());
            ASSERT_NE(restoredTabs, nullptr);
            ASSERT_EQ(restoredTabs->count(), 2);
            EXPECT_EQ(restoredTabs->widget(0), firstPane);
            EXPECT_EQ(restoredTabs->currentWidget(), secondPane);
            EXPECT_TRUE(secondPane->isVisible());
        }
    }

    TEST(FancyDockingTests, RestoreState_LeavesSameNamedPaneInEmbeddedWindow)
    {
        int argc = 1;
        char applicationName[] = "FancyDockingTests";
        char* argv[] = { applicationName, nullptr };
        QApplication application(argc, argv);

        const QString paneName = "SharedPane";
        DockMainWindow source;
        FancyDocking sourceDocking(&source);
        auto* sourceTabs = sourceDocking.createTabWidget(&source, nullptr);
        const QString groupName = sourceTabs->parentWidget()->objectName();
        source.addDockWidget(Qt::LeftDockWidgetArea, qobject_cast<QDockWidget*>(sourceTabs->parentWidget()));
        sourceTabs->addTab(CreatePane(paneName, source));
        source.show();
        application.processEvents();
        const QByteArray savedState = sourceDocking.saveState();

        DockMainWindow target;
        FancyDocking targetDocking(&target);
        auto* toolDock = new StyledDockWidget("EmbeddedTool", &target);
        toolDock->setObjectName("EmbeddedTool");
        auto* toolWindow = new DockMainWindow;
        FancyDocking toolDocking(toolWindow, "embedded");
        toolDock->setWidget(toolWindow);
        auto* toolPane = CreatePane(paneName, *toolWindow);
        toolWindow->addDockWidget(Qt::RightDockWidgetArea, toolPane);
        target.addDockWidget(Qt::TopDockWidgetArea, toolDock);
        target.show();
        application.processEvents();

        ASSERT_TRUE(targetDocking.restoreState(savedState));
        application.processEvents();
        EXPECT_EQ(toolPane->parentWidget(), toolWindow);
        EXPECT_EQ(toolWindow->dockWidgetArea(toolPane), Qt::RightDockWidgetArea);
        EXPECT_EQ(target.findChild<QDockWidget*>(groupName), nullptr);
    }
} // namespace AzQtComponents
