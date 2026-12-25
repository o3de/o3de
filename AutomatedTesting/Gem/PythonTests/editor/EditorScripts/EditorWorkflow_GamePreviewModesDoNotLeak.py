"""
Copyright (c) Contributors to the Open 3D Engine Project.
For complete copyright and license terms please see the LICENSE at the root of this distribution.

SPDX-License-Identifier: Apache-2.0 OR MIT
"""


def EditorWorkflow_GamePreviewModesDoNotLeak():
    """Verify that fullscreen is scoped to a single game mode request."""
    import azlmbr.legacy.general as general
    import pyside_utils
    from editor_python_test_tools.editor_test_helper import EditorTestHelper
    from editor_python_test_tools.utils import Report, TestHelper

    helper = EditorTestHelper(log_prefix="Game preview")
    helper.open_level("Base")
    general.idle_enable(True)
    general.idle_wait_frames(1)
    editor_window = pyside_utils.get_editor_main_window()

    def check(description, condition):
        Report.critical_result((description, f"Failed: {description}"), condition)

    def wait_for_game_mode(in_game):
        check(
            f"Game mode is {in_game}",
            TestHelper.wait_for_condition(lambda: general.is_in_game_mode() == in_game, 5.0),
        )

    def check_presentation(fullscreen, description):
        # The main editor window is hidden only while the viewport is detached
        # for fullscreen game preview.
        check(
            description,
            TestHelper.wait_for_condition(lambda: editor_window.isVisible() == (not fullscreen), 5.0),
        )

    def run_preview(start, fullscreen, description):
        try:
            start()
            wait_for_game_mode(True)
            check_presentation(fullscreen, description)
        finally:
            general.exit_game_mode()
            wait_for_game_mode(False)
            check_presentation(False, "Main editor window restored after game mode")

    check_presentation(False, "Main editor window visible before game mode")
    run_preview(general.enter_game_mode_fullscreen, True, "Python fullscreen preview")
    run_preview(general.enter_game_mode, False, "Python normal preview after fullscreen")

    def replace_fullscreen_request():
        # All requests occur before the next editor update. The normal request
        # must replace the cancelled fullscreen request, including its presentation.
        general.enter_game_mode_fullscreen()
        general.exit_game_mode()
        general.enter_game_mode()

    run_preview(replace_fullscreen_request, False, "Cancelled fullscreen request does not leak")

    def request_fullscreen_while_in_game():
        general.enter_game_mode()
        wait_for_game_mode(True)
        general.enter_game_mode_fullscreen()
        general.idle_wait_frames(1)

    run_preview(request_fullscreen_while_in_game, False, "Redundant fullscreen start keeps the current preview")
    run_preview(general.enter_game_mode, False, "Redundant fullscreen request does not leak")

    # Exercise the editor action path as well as the Python bindings.
    fullscreen_action = pyside_utils.get_action_for_menu_path(editor_window, "Game", "Play Game", "Play Game (Maximized)")
    viewport_action = pyside_utils.get_action_for_menu_path(editor_window, "Game", "Play Game", "Play Game")
    run_preview(fullscreen_action.trigger, True, "Editor fullscreen action")
    run_preview(viewport_action.trigger, False, "Editor normal action after fullscreen")


if __name__ == "__main__":
    from editor_python_test_tools.utils import Report
    Report.start_test(EditorWorkflow_GamePreviewModesDoNotLeak)
