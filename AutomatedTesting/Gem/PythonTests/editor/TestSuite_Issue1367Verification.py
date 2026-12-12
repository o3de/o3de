"""
Copyright (c) Contributors to the Open 3D Engine Project.
For complete copyright and license terms please see the LICENSE at the root of this distribution.

SPDX-License-Identifier: Apache-2.0 OR MIT
"""

# Fork-only supplemental tests; not part of the upstream test suite.
import pytest

from ly_test_tools.o3de.editor_test import EditorSingleTest, EditorTestSuite


@pytest.mark.SUITE_main
@pytest.mark.parametrize("launcher_platform", ["windows_editor"])
@pytest.mark.parametrize("project", ["AutomatedTesting"])
class TestIssue1367Verification(EditorTestSuite):
    global_extra_cmdline_args = ["-autotest_mode", "--regset=/O3DE/Viewport/MultiViewportEnabled=true"]

    class test_EditorWorkflow_Issue1367SplitLayout(EditorSingleTest):
        from .EditorScripts import EditorWorkflow_Issue1367SplitLayout as test_module

    class test_EditorWorkflow_Issue1367SimulationTransition(EditorSingleTest):
        from .EditorScripts import EditorWorkflow_Issue1367SimulationTransition as test_module
