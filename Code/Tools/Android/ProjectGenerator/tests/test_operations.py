#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

import argparse
import configparser
from copy import deepcopy
import io
import os
from pathlib import Path
import subprocess
import sys
import threading
import time
from unittest.mock import Mock, call

import pytest


ORIGINAL_SETTINGS = b"[android]\nsdk.root = sdk path\nsignconfig.key.alias = original\n"


@pytest.fixture(autouse=True)
def generator_module_path(monkeypatch):
    monkeypatch.syspath_prepend(str(Path(__file__).resolve().parents[1]))


@pytest.mark.parametrize("returncode", [0, 1])
@pytest.mark.parametrize("output, encoding, expected", [
    ("UTF-8: caf\u00e9".encode("utf-8"), "ascii", "UTF-8: caf\u00e9"),
    (b"Generating 2\xa0048 bit RSA key pair", "cp1251", "Generating 2\u00a0048 bit RSA key pair"),
    (b"Invalid byte: \xff", "utf-8", "Invalid byte: \ufffd"),
])
def test_subprocess_output(monkeypatch, returncode, output, encoding, expected):
    from subprocess_runner import SubprocessRunner

    process = Mock(returncode=returncode)
    process.communicate.return_value = (output, output)
    monkeypatch.setattr(subprocess, "Popen", Mock(return_value=process))
    monkeypatch.setattr("locale.getpreferredencoding", lambda _: encoding)
    monkeypatch.setattr(sys, "stdout", io.TextIOWrapper(io.BytesIO(), encoding="ascii"))

    runner = SubprocessRunner(["keytool"], 10)
    assert runner.run() == (returncode == 0)
    assert runner.get_error_code() == returncode
    assert runner.get_stdout() == expected
    assert runner.get_stderr() == expected


def test_subprocess_missing_executable(tmp_path):
    from subprocess_runner import SubprocessRunner

    runner = SubprocessRunner([str(tmp_path / "missing-keytool")], 1)
    assert not runner.run()
    assert runner.get_error_code() == -1
    assert runner.get_stderr()


@pytest.mark.parametrize("drain_times_out", [False, True])
def test_subprocess_timeout_keeps_output_and_bounds_the_drain(monkeypatch, drain_times_out):
    from subprocess_runner import SubprocessRunner

    process = Mock()
    output, error = b"output\xa0", b"error\xa0"
    drain = subprocess.TimeoutExpired("keytool", 1, output=output, stderr=error) if drain_times_out else (output, error)
    process.communicate.side_effect = [subprocess.TimeoutExpired("keytool", 0.1), drain]
    monkeypatch.setattr(subprocess, "Popen", Mock(return_value=process))
    monkeypatch.setattr("locale.getpreferredencoding", lambda _: "cp1251")

    runner = SubprocessRunner(["keytool"], 0.1)
    terminate = Mock()
    monkeypatch.setattr(runner, "_terminate_process_tree", terminate)
    assert not runner.run()
    terminate.assert_called_once_with()
    assert process.communicate.call_args_list == [call(timeout=0.1), call(timeout=1)]
    assert runner.get_error_code() == -1
    assert runner.get_stdout() == "output\u00a0"
    assert runner.get_stderr() == "error\u00a0\nCommand timed out after 0.1s."


def test_subprocess_timeout_returns_when_child_inherits_pipes():
    from subprocess_runner import SubprocessRunner

    runner = SubprocessRunner([
        sys.executable, "-c",
        "import subprocess, sys; "
        "child = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(8)']); "
        "print(child.pid, flush=True); child.wait()",
    ], 1)
    start = time.monotonic()
    assert not runner.run()
    assert runner.get_error_code() == -1
    assert runner.get_stdout().strip().isdigit()
    assert runner._subprocess.poll() is not None
    assert time.monotonic() - start < 5


def test_worker_exception_finishes_operation():
    from threaded_lambda import ThreadedLambda

    def fail():
        raise RuntimeError("worker failed")

    operation = ThreadedLambda("test", fail)
    operation.start()
    operation._thread.join(timeout=5)
    assert not operation._thread.is_alive()
    assert operation.is_finished()
    assert not operation.is_success()
    assert "RuntimeError: worker failed" in operation.get_report_msg()


def test_finished_waits_for_final_result_and_report():
    from threaded_lambda import ThreadedLambda

    finishing = threading.Event()
    release = threading.Event()

    def job():
        operation._is_finished = True
        finishing.set()
        if not release.wait(timeout=5):
            raise RuntimeError("Test did not release worker")
        operation._is_success = True
        operation._report_msg = "Complete report"

    operation = ThreadedLambda("test", job)
    assert not operation.is_finished()
    operation.start()
    try:
        assert finishing.wait(timeout=5)
        assert not operation.is_finished()
    finally:
        release.set()
        operation._thread.join(timeout=5)
    assert operation.is_finished()
    assert operation.is_success()
    assert operation.get_report_msg() == "Complete report"


@pytest.mark.parametrize("failure_index", [0, 2, 5])
def test_project_generator_stops_on_command_failure(monkeypatch, failure_index):
    from config_data import ConfigData
    from project_generator import ProjectGenerator

    operation = ProjectGenerator(ConfigData())
    process = Mock(returncode=0)
    process.communicate.return_value = (b"", b"")
    failure = Mock(returncode=7)
    failure.communicate.return_value = (b"", b"command failed")
    popen = Mock(side_effect=[process] * failure_index + [failure])
    monkeypatch.setattr(subprocess, "Popen", popen)

    operation.start()
    operation._thread.join(timeout=5)
    assert operation.is_finished()
    assert not operation.is_success()
    assert popen.call_count == failure_index + 1
    assert "Completed with status code 7" in operation.get_report_msg()
    assert "command failed" in operation.get_report_msg()
    assert "Next Steps" not in operation.get_report_msg()


@pytest.fixture
def signing_project(tmp_path, monkeypatch):
    from config_data import ConfigData
    from o3de import android_support, command_utils, manifest

    destination = tmp_path / "app signing.keystore"
    settings = tmp_path / android_support.ANDROID_SETTINGS_FILE
    settings.write_bytes(ORIGINAL_SETTINGS)
    config = ConfigData()
    config.project_path = str(tmp_path)
    config.keystore_settings.keystore_file = str(destination)
    config.keystore_settings.key_alias = "replacement"
    config.keystore_settings.keystore_password = "test%password"
    config.keystore_settings.key_password = "test%password"
    monkeypatch.setattr(command_utils, "resolve_project_name_and_path", lambda path: (path.name, path))
    monkeypatch.setattr(manifest, "get_home_folder", lambda: tmp_path / "profile")
    return config, destination, settings


@pytest.fixture
def keytool(monkeypatch):
    def start_process(args, **_):
        Path(args[args.index("-keystore") + 1]).write_bytes(b"new key")
        process = Mock(returncode=0)
        process.communicate.return_value = (b"", b"")
        return process

    popen = Mock(side_effect=start_process)
    monkeypatch.setattr(subprocess, "Popen", popen)
    return popen


def finish_operation(operation):
    operation.start()
    operation._thread.join(timeout=5)
    assert operation.is_finished()
    return operation


def run_keystore(config, confirmed_version=None):
    from keystore_generator import KeystoreGenerator

    return finish_operation(KeystoreGenerator(config, confirmed_version))


@pytest.mark.parametrize("java_home, replace_existing", [(None, False), ("jdk with spaces", True)])
def test_keystore_install(monkeypatch, signing_project, keytool, tmp_path, java_home, replace_existing, capsys):
    from keystore_generator import file_version

    config, destination, settings = signing_project
    if replace_existing:
        destination.write_bytes(b"original key")
    if java_home:
        monkeypatch.setenv("JAVA_HOME", str(tmp_path / java_home))
        expected = str(tmp_path / java_home / "bin" / ("keytool.exe" if os.name == "nt" else "keytool"))
    else:
        monkeypatch.delenv("JAVA_HOME", raising=False)
        expected = "keytool"

    operation = run_keystore(config, file_version(destination))
    assert operation.is_success(), operation.get_report_msg()
    keytool.assert_called_once()
    args = keytool.call_args.args[0]
    assert args[0] == expected
    for option in ("-storepass:env", "-keypass:env"):
        assert args[args.index(option) + 1] == "O3DE_KEYSTORE_PASSWORD"
    password = config.keystore_settings.keystore_password
    assert keytool.call_args.kwargs["env"]["O3DE_KEYSTORE_PASSWORD"] == password
    assert password not in " ".join(args)
    assert password not in operation.get_report_msg()
    assert password not in capsys.readouterr().out
    assert destination.read_bytes() == b"new key"
    parsed = configparser.ConfigParser()
    parsed.read(settings)
    assert dict(parsed["android"]) == {
        "sdk.root": "sdk path",
        "signconfig.store.file": str(destination),
        "signconfig.key.alias": "replacement",
        "signconfig.store.password": "test%password",
        "signconfig.key.password": "test%password",
    }
    assert not list(destination.parent.glob(".o3de-keystore-*"))


@pytest.mark.parametrize("failure, expected_error", [
    ("keytool", "keytool is missing"),
    ("invalid_settings", "must be a single line"),
    ("different_passwords", "The key password must match"),
    ("cancelled", None),
])
def test_aborted_replacement_preserves_key_and_settings(signing_project, keytool, failure, expected_error):
    from keystore_generator import KeystoreGenerator, file_version

    config, destination, settings = signing_project
    destination.write_bytes(b"original key")
    operation = KeystoreGenerator(config, file_version(destination))
    if failure == "keytool":
        keytool.side_effect = FileNotFoundError("keytool is missing")
    elif failure == "invalid_settings":
        config.keystore_settings.key_alias = "invalid\nalias"
    elif failure == "different_passwords":
        config.keystore_settings.key_password = "different-password"
    else:
        start_process = keytool.side_effect

        def cancel_after_launch(args, **kwargs):
            operation._is_cancelled = True
            return start_process(args, **kwargs)

        keytool.side_effect = cancel_after_launch

    finish_operation(operation)
    assert not operation.is_success()
    if expected_error:
        assert expected_error in operation.get_report_msg()
    if failure == "different_passwords":
        keytool.assert_not_called()
    assert destination.read_bytes() == b"original key"
    assert settings.read_bytes() == ORIGINAL_SETTINGS
    assert not list(destination.parent.glob(".o3de-keystore-*"))


@pytest.mark.parametrize("initially_exists", [False, True])
def test_keystore_that_changes_after_confirmation_is_preserved(signing_project, keytool, initially_exists):
    from keystore_generator import file_version

    config, destination, settings = signing_project
    if initially_exists:
        destination.write_bytes(b"original key")
    confirmed_version = file_version(destination)

    start_process = keytool.side_effect

    def create_another_key(args, **kwargs):
        destination.write_bytes(b"another writer's key")
        return start_process(args, **kwargs)

    keytool.side_effect = create_another_key
    operation = run_keystore(config, confirmed_version)
    assert not operation.is_success()
    assert "FileExistsError" in operation.get_report_msg()
    assert destination.read_bytes() == b"another writer's key"
    assert settings.read_bytes() == ORIGINAL_SETTINGS


@pytest.mark.parametrize("existing_key, restore_fails", [(False, False), (True, False), (True, True)])
def test_settings_write_failure_rolls_back_key_or_retains_backup(
    monkeypatch, signing_project, keytool, existing_key, restore_fails,
):
    from keystore_generator import file_version

    config, destination, settings = signing_project
    if existing_key:
        destination.write_bytes(b"original key")
    replace = os.replace

    def fail_install(source, target):
        if target == settings or (restore_fails and Path(source).name == "original"):
            raise PermissionError("settings installation denied")
        return replace(source, target)

    monkeypatch.setattr(os, "replace", fail_install)
    operation = run_keystore(config, file_version(destination))
    assert not operation.is_success()
    assert "settings installation denied" in operation.get_report_msg()
    assert settings.read_bytes() == ORIGINAL_SETTINGS
    if restore_fails:
        backup, = destination.parent.glob(".o3de-keystore-*/original")
        assert backup.read_bytes() == b"original key"
        assert str(backup) in operation.get_report_msg()
        return
    if existing_key:
        assert destination.read_bytes() == b"original key"
    else:
        assert not destination.exists()
    assert not list(destination.parent.glob(".o3de-keystore-*"))


def test_android_configure_shares_signing_settings_lock(signing_project, keytool):
    from o3de import android, command_utils

    config, destination, settings = signing_project
    args = argparse.Namespace(project=config.project_path, debug=False, list=False, validate=False,
                              set_value="sdk.root=updated sdk", set_password=None, clear_value=None)
    with command_utils.lock_file(settings):
        operation = run_keystore(config)
        assert not operation.is_success()
        assert "Could not lock" in operation.get_report_msg()
        assert not destination.exists()
        assert android.configure_android_options(args) == 1
        assert settings.read_bytes() == ORIGINAL_SETTINGS

    assert android.configure_android_options(args) == 0
    operation = run_keystore(config)
    assert operation.is_success(), operation.get_report_msg()
    assert "sdk.root = updated sdk" in settings.read_text()


def test_two_projects_cannot_replace_the_same_confirmed_key(monkeypatch, signing_project, keytool):
    from keystore_generator import KeystoreGenerator, file_version

    config, destination, settings = signing_project
    destination.write_bytes(b"original key")
    confirmed = file_version(destination)
    second_config = deepcopy(config)
    second_project = settings.parent / "second project"
    second_project.mkdir()
    second_config.project_path = str(second_project)
    second_config.keystore_settings.key_alias = "second replacement"
    first = KeystoreGenerator(config, confirmed)
    replace = os.replace

    def check_contender_before_replace(source, target):
        if target == destination and threading.current_thread() is first._thread:
            second = run_keystore(second_config, confirmed)
            assert not second.is_success()
            assert f"Could not lock {destination}" in second.get_report_msg()
            assert not (second_project / settings.name).exists()
        return replace(source, target)

    monkeypatch.setattr(os, "replace", check_contender_before_replace)
    finish_operation(first)
    assert first.is_success(), first.get_report_msg()
    assert destination.read_bytes() == b"new key"
