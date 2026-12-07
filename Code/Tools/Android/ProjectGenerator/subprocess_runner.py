#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

import locale
import os
import signal
import subprocess

class SubprocessRunner:
    """
    Class for common methods and properties
    required to dispatch a shell/system/python application
    and capture the errorCode, stdout and stderr
    """

    def __init__(self, argList: list[str], timeOutSeconds: int, cwd: str = ".", *, env=None):
        self._argList = argList
        self._arg_list_str = ""  # Becomes the command string when executed.
        self._timeOut = timeOutSeconds
        self._error_code = -1
        self._error_message = ""
        self._success_message = ""
        self._cwd = cwd
        self._env = env


    def run(self) -> bool:
        """
        This is a blocking call that returns when the subprocess is finished.
        @returns True if the system error code is 0 (success).
        """
        self._arg_list_str = " ".join(self._argList)
        try:
            self._subprocess = subprocess.Popen(
                self._argList, stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=self._cwd,
                env=self._env, start_new_session=os.name != "nt",
            )
        except OSError as error:
            self._error_code = -1
            self._error_message = str(error)
            return False
        timeout_message = ""
        try:
            outs, errs = self._subprocess.communicate(timeout=self._timeOut)
        except subprocess.TimeoutExpired as timeout:
            self._terminate_process_tree()
            try:
                outs, errs = self._subprocess.communicate(timeout=1)
            except subprocess.TimeoutExpired as drain_timeout:
                outs = drain_timeout.output or timeout.output
                errs = drain_timeout.stderr or timeout.stderr
                if os.name != "nt":
                    self._subprocess.stdout.close()
                    self._subprocess.stderr.close()
                self._subprocess.poll()
            timeout_message = f"\nCommand timed out after {self._timeOut}s."
            self._error_code = -1
        else:
            self._error_code = self._subprocess.returncode

        self._success_message = SubprocessRunner._decode_output(outs)
        self._error_message = SubprocessRunner._decode_output(errs) + timeout_message
        return self._error_code == 0


    def _terminate_process_tree(self):
        try:
            if os.name != "nt":
                os.killpg(self._subprocess.pid, signal.SIGKILL)
            elif self._subprocess.poll() is None:
                taskkill = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "taskkill.exe")
                subprocess.run(
                    [taskkill, "/T", "/F", "/PID", str(self._subprocess.pid)],
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=1, check=True,
                )
        except (OSError, subprocess.SubprocessError):
            try:
                self._subprocess.kill()
            except OSError:
                pass  # Keep the output drain bounded if process termination fails.


    @staticmethod
    def _decode_output(output: bytes | None) -> str:
        if not output:
            return ""
        try:
            return output.decode("utf-8")
        except UnicodeDecodeError:
            return output.decode(locale.getpreferredencoding(False), errors="replace")


    def get_error_code(self):
        return self._error_code


    def get_stderr(self) -> str:
        return self._error_message


    def get_stdout(self) -> str:
        return self._success_message


    def get_stdall(self) -> str:
        return f"{self._success_message}\n{self._error_message}"


    def get_command_str(self) -> str:
        return self._arg_list_str

# class SubprocessRunner END
######################################################
