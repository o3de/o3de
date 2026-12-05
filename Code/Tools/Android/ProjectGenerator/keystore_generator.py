#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

import configparser
import os
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory, mkdtemp

from config_data import ConfigData
from keystore_settings import KeystoreSettings
from subprocess_runner import SubprocessRunner
from threaded_lambda import ThreadedLambda


def file_version(path: Path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns


def _open_private(path, flags):
    return os.open(path, flags, 0o600)


class KeystoreGenerator(ThreadedLambda):
    """Generate a keystore and update the project's Android signing settings."""

    def __init__(self, config: ConfigData, confirmed_version=None):
        super().__init__("Keystore Generator", lambda: self._run_commands(config, confirmed_version))

    def _create_keystore(self, ks: KeystoreSettings, pending: Path) -> bool:
        java_home = os.getenv("JAVA_HOME")
        keytool = "keytool"
        if java_home:
            keytool = os.path.join(java_home, "bin", "keytool.exe" if os.name == "nt" else "keytool")
        command = SubprocessRunner(
            [
                keytool,
                "-genkey",
                "-keystore",
                str(pending),
                "-storetype",
                "PKCS12",
                "-storepass:env",
                "O3DE_KEYSTORE_PASSWORD",
                "-alias",
                ks.key_alias,
                "-keypass:env",
                "O3DE_KEYSTORE_PASSWORD",
                "-keyalg",
                "RSA",
                "-keysize",
                ks.key_size,
                "-validity",
                ks.validity_days,
                "-dname",
                ks.get_distinguished_name(),
            ],
            timeOutSeconds=10,
            env=dict(os.environ, O3DE_KEYSTORE_PASSWORD=ks.keystore_password),
        )
        success = command.run()
        self._report_msg += f"Command:\n{command.get_command_str()}\nCompleted with status code {command.get_error_code()}.\n"
        self._report_msg += command.get_stdall()
        return success

    def _run_commands(self, config: ConfigData, confirmed_version):
        if self._is_cancelled:
            return

        ks = config.keystore_settings
        if ks.key_password != ks.keystore_password:
            raise ValueError("The key password must match the keystore password for a PKCS12 keystore.")

        destination = Path(ks.keystore_file).absolute()
        directory = Path(mkdtemp(dir=destination.parent, prefix=".o3de-keystore-"))
        pending = directory / f"new{destination.suffix}"
        backup = directory / "original"
        try:
            if not self._create_keystore(ks, pending) or self._is_cancelled:
                return
            pending.chmod(0o600)
            self._is_success = self._install_with_signing_settings(config, pending, destination, confirmed_version, backup)
            if self._is_success:
                self._report_msg += "\nYou can now generate the Android project using the Generate Project button.\n"
        finally:
            if not self._is_success and (backup.exists() or backup.is_symlink()):
                self._report_msg += f"\nPrevious keystore retained at {backup} for recovery.\n"
            else:
                shutil.rmtree(directory, ignore_errors=True)

    def _install_with_signing_settings(self, config: ConfigData, pending: Path, destination: Path, confirmed_version, backup: Path) -> bool:
        # Use the same project resolution and INI format as android-configure.
        from o3de import android_support, command_utils

        _, project_path = command_utils.resolve_project_name_and_path(Path(config.project_path))
        settings_path = (project_path / android_support.ANDROID_SETTINGS_FILE).resolve()
        if settings_path == destination.resolve():
            raise ValueError("Choose a keystore path different from the Android settings file.")

        with command_utils.lock_file(destination), command_utils.lock_file(settings_path), TemporaryDirectory(
            dir=settings_path.parent, prefix=".o3de-signing-", ignore_cleanup_errors=True
        ) as settings_directory:
            settings_version = file_version(settings_path)
            staged_settings = Path(settings_directory) / settings_path.name
            settings = configparser.ConfigParser()
            if settings_version is not None:
                with settings_path.open() as existing:
                    settings.read_file(existing)
            section = android_support.ANDROID_SETTINGS_SECTION_NAME
            if not settings.has_section(section):
                settings.add_section(section)

            ks = config.keystore_settings
            for setting, value in (
                (android_support.SETTINGS_SIGNING_STORE_FILE, str(destination)),
                (android_support.SETTINGS_SIGNING_KEY_ALIAS, ks.key_alias),
                (android_support.SETTINGS_SIGNING_STORE_PASSWORD, ks.keystore_password),
                (android_support.SETTINGS_SIGNING_KEY_PASSWORD, ks.key_password),
            ):
                if value != value.strip() or "\n" in value or "\r" in value:
                    raise ValueError(f"{setting.key} must be a single line without leading or trailing whitespace.")
                settings.set(section, setting.key, value.replace("%", "%%"))
            with open(staged_settings, "x", opener=_open_private) as staged:
                settings.write(staged)
            if self._is_cancelled:
                return False

            self._install_keystore(
                pending, destination, confirmed_version, backup, staged_settings, settings_path, settings_version
            )
        return True

    @staticmethod
    def _install_keystore(pending, destination, confirmed_version, backup, staged_settings, settings_path, settings_version):
        installed = None
        try:
            if confirmed_version is None:
                # Exclusive creation also works on filesystems that do not support hard links.
                with pending.open("rb") as source, open(destination, "xb", opener=_open_private) as target:
                    installed = os.fstat(target.fileno())
                    shutil.copyfileobj(source, target)
            else:
                if file_version(destination) != confirmed_version:
                    raise FileExistsError(f"The keystore changed after confirmation: {destination}")
                shutil.copy2(destination, backup, follow_symlinks=False)
                if file_version(destination) != confirmed_version:
                    raise FileExistsError(f"The keystore changed after confirmation: {destination}")
                pending_stat = pending.lstat()
                os.replace(pending, destination)
                installed = pending_stat

            if not os.path.samestat(installed, destination.lstat()):
                raise OSError(f"The keystore changed during installation: {destination}")
            if file_version(settings_path) != settings_version:
                raise OSError(f"The Android signing settings changed during keystore installation: {settings_path}")
            os.replace(staged_settings, settings_path)
        except OSError as install_error:
            try:
                if installed is None:
                    backup.unlink(missing_ok=True)
                elif os.path.samestat(installed, destination.lstat()):
                    if confirmed_version is None:
                        destination.unlink()
                    else:
                        os.replace(backup, destination)
            except OSError as rollback_error:
                raise OSError(f"{install_error}\nCould not roll back the keystore installation: {rollback_error}") from rollback_error
            raise
