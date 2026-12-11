/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzToolsFramework/UI/PropertyEditor/PropertyCheckBoxCtrl.hxx>
#include <AzToolsFramework/UnitTest/AzToolsFrameworkTestHelpers.h>

#include <AzCore/std/containers/vector.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>

#include <QCheckBox>
#include <QWidget>

namespace UnitTest
{
    using PropertyCheckBoxCtrlFixture = ToolsApplicationFixture<>;

    // Toggling the check box reports each new state through valueChanged; setValue changes the state without reporting it.
    TEST_F(PropertyCheckBoxCtrlFixture, ToggleCheckBox_EmitsValueChangedWithEachNewState)
    {
        AZStd::unique_ptr<QWidget> parent = AZStd::make_unique<QWidget>();
        auto* control = new AzToolsFramework::PropertyCheckBoxCtrl(parent.get());

        AZStd::vector<bool> reported;
        QObject::connect(
            control, &AzToolsFramework::PropertyCheckBoxCtrl::valueChanged, control,
            [&reported](bool newValue)
            {
                reported.push_back(newValue);
            });

        QCheckBox* checkBox = control->GetCheckBox();
        ASSERT_NE(checkBox, nullptr);

        checkBox->setCheckState(Qt::Checked);
        checkBox->setCheckState(Qt::Unchecked);
        ASSERT_EQ(reported.size(), 2);
        EXPECT_TRUE(reported[0]);
        EXPECT_FALSE(reported[1]);

        control->setValue(true);
        EXPECT_TRUE(control->value());
        EXPECT_EQ(reported.size(), 2);
    }
} // namespace UnitTest
