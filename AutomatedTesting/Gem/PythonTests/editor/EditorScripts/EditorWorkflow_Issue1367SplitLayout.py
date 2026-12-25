"""
Copyright (c) Contributors to the Open 3D Engine Project.
For complete copyright and license terms please see the LICENSE at the root of this distribution.

SPDX-License-Identifier: Apache-2.0 OR MIT
"""


def EditorWorkflow_Issue1367SplitLayout():
    """A fullscreen request rejected by a split layout must not affect the next session."""
    import azlmbr.legacy.general as general
    import pyside_utils
    from editor_python_test_tools.editor_test_helper import EditorTestHelper
    from editor_python_test_tools.utils import Report, TestHelper

    EditorTestHelper(log_prefix="Issue 1367 split layout").open_level("Base")
    general.idle_enable(True)
    window = pyside_utils.get_editor_main_window()
    original_layout = general.get_view_pane_layout()

    def check(message, condition):
        Report.critical_result((message, f"Failed: {message}"), condition)

    def wait(message, condition):
        check(message, TestHelper.wait_for_condition(condition, 10.0))

    def exit_preview():
        general.exit_game_mode()
        wait("Returned to edit mode", lambda: not general.is_in_game_mode())
        wait("Editor window restored", window.isVisible)

    try:
        general.set_view_pane_layout(1)
        wait("Split layout active", lambda: general.get_view_pane_layout() == 1)
        wait("Multiple viewports exist", lambda: general.get_viewport_count() > 1)
        general.set_active_viewport(1)
        general.enter_game_mode_fullscreen()
        wait("Entered game mode with split layout", general.is_in_game_mode)
        check("Split layout falls back to normal viewport", window.isVisible())
        exit_preview()

        general.set_view_pane_layout(0)
        wait("Single viewport layout restored", lambda: general.get_view_pane_layout() == 0)
        general.enter_game_mode()
        wait("Entered normal game mode", general.is_in_game_mode)
        check("Rejected fullscreen request does not leak after layout change", window.isVisible())
        exit_preview()

        general.enter_game_mode_fullscreen()
        wait("Entered supported fullscreen game mode", general.is_in_game_mode)
        wait("Fullscreen remains available after fallback", lambda: not window.isVisible())
    finally:
        exit_preview()
        if general.get_view_pane_layout() != original_layout:
            general.set_view_pane_layout(original_layout)
        wait("Original layout restored", lambda: general.get_view_pane_layout() == original_layout)


if __name__ == "__main__":
    from editor_python_test_tools.utils import Report
    Report.start_test(EditorWorkflow_Issue1367SplitLayout)
