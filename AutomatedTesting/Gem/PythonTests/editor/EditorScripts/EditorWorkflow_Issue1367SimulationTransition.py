"""
Copyright (c) Contributors to the Open 3D Engine Project.
For complete copyright and license terms please see the LICENSE at the root of this distribution.

SPDX-License-Identifier: Apache-2.0 OR MIT
"""


def EditorWorkflow_Issue1367SimulationTransition():
    """The UI's deferred transition out of simulation must retain its requested presentation."""
    import azlmbr.legacy.general as general
    import pyside_utils
    from editor_python_test_tools.editor_test_helper import EditorTestHelper
    from editor_python_test_tools.utils import Report, TestHelper

    EditorTestHelper(log_prefix="Issue 1367 simulation transition").open_level("Base")
    general.idle_enable(True)
    general.idle_wait_frames(1)
    window = pyside_utils.get_editor_main_window()
    original_layout = general.get_view_pane_layout()

    def check(message, condition):
        Report.critical_result((message, f"Failed: {message}"), condition)

    def wait(message, condition):
        check(message, TestHelper.wait_for_condition(condition, 10.0))

    def exercise(action, fullscreen):
        general.enter_simulation_mode()
        wait("Simulation enabled", general.is_in_simulation_mode)
        check("Play action enabled", action.isEnabled())
        action.trigger()
        wait("Deferred transition entered game mode", general.is_in_game_mode)
        check("Simulation disabled on entry", not general.is_in_simulation_mode())
        wait(
            "Deferred transition preserved requested preview presentation",
            lambda: window.isVisible() == (not fullscreen),
        )
        general.exit_game_mode()
        wait("Returned to edit mode", lambda: not general.is_in_game_mode())
        wait("Editor window restored", window.isVisible)

    try:
        # Recreating an already active layout can collide with its live ViewportContext.
        # Verify the required layout rather than rebuilding it unnecessarily.
        if general.get_view_pane_layout() != 0:
            general.set_view_pane_layout(0)
        wait("Single viewport layout active", lambda: general.get_view_pane_layout() == 0)
        wait("Exactly one viewport is available", lambda: general.get_viewport_count() == 1)
        wait("Editor window visible before simulation", window.isVisible)
        fullscreen_action = pyside_utils.get_action_for_menu_path(window, "Game", "Play Game", "Play Game (Maximized)")
        viewport_action = pyside_utils.get_action_for_menu_path(window, "Game", "Play Game", "Play Game")
        check("Both editor actions found", fullscreen_action is not None and viewport_action is not None)
        exercise(fullscreen_action, True)
        exercise(viewport_action, False)
    finally:
        general.exit_game_mode()
        wait("Cleanup returned to edit mode", lambda: not general.is_in_game_mode())
        general.exit_simulation_mode()
        wait("Cleanup exited simulation mode", lambda: not general.is_in_simulation_mode())
        wait("Cleanup restored editor window", window.isVisible)
        if general.get_view_pane_layout() != original_layout:
            general.set_view_pane_layout(original_layout)
        wait("Original layout restored", lambda: general.get_view_pane_layout() == original_layout)


if __name__ == "__main__":
    from editor_python_test_tools.utils import Report
    Report.start_test(EditorWorkflow_Issue1367SimulationTransition)
