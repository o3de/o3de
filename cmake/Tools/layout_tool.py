#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#


import argparse
import hashlib
import json
import logging
import os
import pathlib
import platform
import shutil
import stat
import subprocess
import sys
import tempfile
import timeit


# Resolve the common python module
ROOT_ENGINE_PATH = os.path.realpath(os.path.join(os.path.dirname(__file__), '..', '..'))
if ROOT_ENGINE_PATH not in sys.path:
    sys.path.append(ROOT_ENGINE_PATH)

from cmake.Tools import common

LOCAL_HOST = '127.0.0.1'
CACHE_FOLDER_NAME = 'Cache'
ASSET_MODE_PAK = 'PAK'
ASSET_MODE_LOOSE = 'LOOSE'
ASSET_MODE_VFS = 'VFS'
ALL_ASSET_MODES = [ASSET_MODE_PAK, ASSET_MODE_LOOSE, ASSET_MODE_VFS]

PAK_FOLDER_NAME = 'Pak'

# Maintain a list of build configs that only will support PAK mode
PAK_ONLY_BUILD_CONFIGS = ['RELEASE']

# Save the platform system name. In our case, this will be one of:
#  Windows
#  Linux
#  Darwin (Currently 'Darwin' with python 3.10). Should use 'Windows' and 'Linux' first and fallback to Darwin
PLATFORM_NAME = platform.system()


# List of files to deny  from copying to the layout folder
COPY_ASSET_FILE_GENERAL_DENYLIST_FILES = [
    'aztest_bootstrap.json',
    'editor.cfg',
    'assetprocessorplatformconfig.setreg',
]

def verify_layout(layout_dir, platform_name, project_path, asset_mode, asset_type):
    """
    Verify a layout folder (WRT to assets and configs) against the bootstrap and system config files

    @param layout_dir:      The layout path to validate the asset mode against the bootstrap and system configs
    @param platform_name:   The name of the platform the deployment is for
    @param project_path:    The path to the project being deployed
    @param asset_mode:      The desired asset mode (PAK, LOOSE, VFS)
    @param asset_type:      The asset type
    @return: The number of possible errors in the configuration files based on the asset mode and type
    """

    def _warn(msg):
        logging.warning(msg)
        return 1

    def _validate_remote_ap(input_remote_ip, input_remote_connect, remote_on_check):

        if remote_on_check is None:
            # Validate that if '<platform>_connect_to_remote is enabled, that the 'input_remote_ip' is not set to local host
            if input_remote_connect == '1' and input_remote_ip == LOCAL_HOST:
                return _warn("'bootstrap.setreg' is configured to connect to Asset Processor remotely, but the 'remote_ip' "
                             " is configured for LOCAL HOST")
        else:
            if remote_on_check:
                # Verify we are set for remote AP connection
                if input_remote_ip == LOCAL_HOST:
                    return _warn(f"'bootstrap.setreg' is not configured for a remote Asset Processor connection (remote_ip={input_remote_ip})")
                if input_remote_connect != '1':
                    return _warn(f"'bootstrap.setreg' is not configured for a remote Asset Processor connection ({platform_name}_connect_to_remote={input_remote_connect}")
            else:
                # Verify we are disabled for remote AP connection
                if input_remote_connect != '0':
                    return _warn(f"'bootstrap.setreg' is not configured for a remote Asset Processor connection ({platform_name}_connect_to_remote={input_remote_connect}")

        return 0

    warning_count = 0

    # Look up the project_path from the project.json file
    project_name = common.read_project_name_from_project_json(project_path)
    # If the project-name could not be read from the project.json, then the supplied project path does not
    # point to a valid project
    if not project_name:
        return 1

    platform_name_lower = platform_name.lower()
    project_name_lower = project_path.lower()
    layout_path = pathlib.Path(layout_dir)

    bootstrap_path = pathlib.Path(ROOT_ENGINE_PATH) / 'Registry'
    bootstrap_values = common.get_bootstrap_values(str(bootstrap_path), [f'{platform_name_lower}_remote_filesystem',
                                                                         f'{platform_name_lower}_connect_to_remote',
                                                                         f'{platform_name_lower}_wait_for_connect',
                                                                         f'{platform_name_lower}_assets',
                                                                         f'assets',
                                                                         f'{platform_name_lower}_remote_ip',
                                                                         f'remote_ip'
                                                                         ])

    if bootstrap_values:

        remote_ip = bootstrap_values.get(f'{platform_name_lower}_remote_ip') or bootstrap_values.get('remote_ip') or LOCAL_HOST
        remote_connect = bootstrap_values.get(f'{platform_name_lower}_connect_to_remote') or '0'

        # Validate that the asset type for the platform matches the one set for the build
        bootstrap_asset_type = bootstrap_values.get(f'{platform_name_lower}_assets') or bootstrap_values.get('assets')
        if not bootstrap_asset_type:
            warning_count += _warn("'bootstrap.setreg' is missing specifications for asset type.")
        elif bootstrap_asset_type != asset_type:
            warning_count += _warn(f"The asset type specified in bootstrap.setreg ({bootstrap_asset_type}) does not match the asset type specified for this deployment({asset_type}).")

        # Validate that if '<platform>_connect_to_remote is enabled, that the 'remote_ip' is not set to local host
        warning_count += _validate_remote_ap(remote_ip, remote_connect, None)

        project_asset_path = layout_path
        if not project_asset_path.is_dir():
            warning_count += _warn(f"Asset folder for project {project_name} is missing from the deployment layout.")
        else:
            # Validation steps based on the asset mode
            if asset_mode == ASSET_MODE_PAK:
                # Validate that we have pak files
                project_paks = project_asset_path.glob("*.pak")
                pak_count = len(list(project_paks))

                if pak_count == 0:
                    warning_count += _warn("No pak files found for PAK mode deployment")
                    # Check if the shader paks are set

                # Since we are using pak files, make sure the settings are not configured to
                # connect to Asset Processor remotely
                warning_count += _validate_remote_ap(remote_ip, remote_connect, False)

            elif asset_mode == ASSET_MODE_VFS:
                remote_file_system = bootstrap_values.get(f'{platform_name_lower}_remote_filesystem') or '0'
                if not remote_file_system != '1':
                    warning_count += _warn("Remote file system is not configured in bootstrap.setreg for VFS mode.")
                else:
                    warning_count += _validate_remote_ap(remote_ip, remote_connect, True)

    return warning_count


def copy_asset_files_to_layout(project_asset_folder, target_platform, layout_target):
    """
    Perform the specific rules for copying files to the root level of the layout.

    :param project_asset_folder: The source project asset folder to copy the files. (Will not traverse deeper than this folder)
    :param target_platform:      The target platform of the layout
    :param layout_target:        The target path of the target layout folder.
    """

    src_asset_contents = os.listdir(project_asset_folder)
    allowed_system_config_prefix = 'system_{}'.format(target_platform.lower())
    for src_file in src_asset_contents:

        # For each source file found in the root of the source project asset folder, apply various rules to determine
        # if we will copy the file to the layout destination or not
        if src_file in COPY_ASSET_FILE_GENERAL_DENYLIST_FILES:
            # The source file is denied from being copied
            continue

        if src_file.startswith('system_'):
            # For system files (system_<platform>_<asset_platform>), only allow the ones that are marked for the
            # current <platform>
            if not src_file.startswith(allowed_system_config_prefix):
                continue

        # Resolve the absolute paths for source and destination to perform more specific checks
        abs_src = os.path.join(project_asset_folder, src_file)
        abs_dst = os.path.join(layout_target, src_file)

        if os.path.isdir(abs_src):
            # Skip all source folders
            continue

        # The target file exists, check whats at the target
        if os.path.isdir(abs_dst):
            # The target destination is a folder, we will skip
            logging.warning("Skipping layout copying of file '%s' because the target '%s' refers to a directory",
                            src_file,
                            abs_dst)
            continue

        # If the target file doesn't exist, copy it
        if not os.path.exists(abs_dst):
            logging.debug("Copying %s -> %s", abs_src, abs_dst)
            shutil.copy2(abs_src, abs_dst)
        elif os.path.isfile(abs_dst):
            # The target is a file, do a fingerprint check
            # TODO: Evaluate if we want to just junction the files instead of doing a copy
            src_hash = common.file_fingerprint(abs_src)
            dst_hash = common.file_fingerprint(abs_dst)
            if src_hash == dst_hash:
                logging.debug("Skipping layout copy of '%s', fingerprints of source and destination matches (%s)",
                              src_file,
                              src_hash)
                continue

            logging.debug("Copying %s -> %s", abs_src, abs_dst)
            shutil.copy2(abs_src, abs_dst)


def remove_link(link:pathlib.PurePath):
    """
    Helper function to either remove a symlink, or remove a folder
    """
    link = pathlib.PurePath(link)
    if os.path.isdir(link):
        try:
            os.unlink(link)
        except OSError:
            # If unlink fails use shutil.rmtree
            def remove_readonly(func, path, _):
                "Clear the readonly bit and reattempt the removal"
                os.chmod(path, stat.S_IWRITE)
                func(path)

            try:
                shutil.rmtree(link, onerror=remove_readonly)
            except shutil.Error as shutil_error:
                raise common.LmbrCmdError(f'Error trying remove directory {link}: {shutil_error}', shutil_error.errno)


def create_link(src:pathlib.Path, tgt:pathlib.Path, copy):
    """
    Helper function to create a directory link or copy a directory. On windows, this will be a directory junction, and on mac/linux
    this will be a soft link

    :param src:     The name of the link to create
    :param tgt:     The target of the new link
    :param copy:    Perform a directory copy instead of a link
    """
    # A relative link target would be resolved from the layout, which moves after staging.
    src = pathlib.Path(src).absolute()
    tgt = pathlib.Path(tgt)
    if copy:
        # Remove the exist target
        if tgt.is_symlink() or tgt.exists():
            if tgt.is_symlink():
                tgt.unlink()
            else:
                def remove_readonly(func, path, _):
                    "Clear the readonly bit and reattempt the removal"
                    os.chmod(path, stat.S_IWRITE)
                    func(path)
                shutil.rmtree(tgt, onerror=remove_readonly)

        logging.debug(f'Copying from {src} to {tgt}')
        shutil.copytree(str(src), str(tgt), symlinks=False)
    else:
        link_type = "symlink"
        logging.debug(f'Creating symlink {src} =>{tgt}')
        try:
            if PLATFORM_NAME == "Windows":
                link_type = "junction"
                import _winapi
                _winapi.CreateJunction(str(src), str(tgt))
            else:
                if tgt.is_symlink() or tgt.exists():
                    tgt.unlink()
                tgt.symlink_to(src, target_is_directory=True)
        except OSError as e:
            raise common.LmbrCmdError(f"Error trying to create {link_type} {src} => {tgt} : {e}", e.errno)


def construct_and_validate_cache_project_asset_folder(project_path, asset_type, warn_on_missing_project_cache):
    """
    Given the parameters for a project (project_path, asset type), construct and validate the absolute path
    of where the built assets are (for LOOSE and VFS modes)

    :param project_path:                   The path to the project
    :param asset_type:                     The type of asset
    :param warn_on_missing_project_cache:  Option to warn if the path is missing vs raising an exception
    :return: The validated constructed cache project asset folder if it exists, None if not
    """
    # Locate the Cache root folder
    cache_project_folder_root = os.path.join(project_path, CACHE_FOLDER_NAME)
    if not os.path.isdir(cache_project_folder_root) and not warn_on_missing_project_cache:
        raise common.LmbrCmdError(
            f"Missing Cache folder for the project at path {project_path}. Make sure that assets have been built ",
            common.ERROR_CODE_ERROR_DIRECTORY)

    # Locate based on the project's built asset type
    cache_project_asset_folder = os.path.join(cache_project_folder_root, asset_type)
    if os.path.isdir(cache_project_asset_folder):
        # TODO: Note, this is only checking the existence of the folder, not for any content validation
        return cache_project_asset_folder

    # Expected source of the project assets was not found
    if not warn_on_missing_project_cache:
        raise common.LmbrCmdError(
            f'Missing compiled assets folder for the project at path {project_path}.'
            f' Make sure that assets for "{asset_type}" have been built',
            common.ERROR_CODE_ERROR_DIRECTORY)

    return None


def sync_layout_vfs(target_platform, project_path, asset_type, warning_on_missing_assets, layout_target, override_pak_folder, copy):
    """
    Perform the logic to sync the layout folder with assets in VFS mode

    :param target_platform:             The target platform the layout is based on
    :param project_path:                The path to the project being synced
    :param asset_type:                  The asset type being synced
    :param warning_on_missing_assets:   If the built assets cannot be located (LOOSE or PAKs), then optionally warn vs raising an error
    :param layout_target:               The target layout folder to perform the sync on
    :param override_pak_folder:         The optional path to override the default pak folder for PAK asset mode (N/A for this function)
    :param copy:                        Option to copy instead of attempting to symlink/junction
    """

    logging.debug(f'Syncing VFS layout for project at path "{project_path}" to layout path "{layout_target}"')

    project_asset_folder = construct_and_validate_cache_project_asset_folder(project_path=project_path,
                                                                       asset_type=asset_type,
                                                                       warn_on_missing_project_cache=warning_on_missing_assets)

    if not project_asset_folder:
        logging.warning("Cannot locate built assets for project at %s", project_path)
        return

    vfs_asset_source = os.path.join(project_asset_folder, 'config')
    if not os.path.isdir(vfs_asset_source):
        raise common.LmbrCmdError("Cache folder for the project '{}' missing 'config' folder".format(project_path),
                                  common.ERROR_CODE_ERROR_DIRECTORY)

    # Mac bundles contain the live config and gem links directly, independent of temporary storage.
    if os.path.isdir(layout_target):
        remove_link(layout_target)
    if copy or target_platform.lower() == 'mac':
        os.makedirs(layout_target, exist_ok=True)
    else:
        layout_hash = hashlib.md5(os.path.abspath(layout_target).encode('UTF-8')).hexdigest()
        staging = os.path.join(tempfile.gettempdir(), f'ly-layout-{layout_hash}', 'vfs')
        remove_link(staging)
        os.makedirs(staging, exist_ok=True)
        create_link(staging, layout_target, copy)

    create_link(vfs_asset_source, os.path.join(layout_target, 'config'), copy)

    # Copy minimum assets to the layout necessary for vfs
    for root_asset in VFS_ROOT_FILES:
        logging.debug("Copying %s -> %s",  os.path.join(project_asset_folder, root_asset), layout_target)
        shutil.copy2(os.path.join(project_asset_folder, root_asset), layout_target)

    # Reset the 'gems' junction if any in the layout
    layout_gems_folder_src = os.path.join(project_asset_folder, 'gems')
    layout_gems_folder_target = os.path.join(layout_target, 'gems')
    if os.path.isdir(layout_gems_folder_target):
        remove_link(layout_gems_folder_target)
    if os.path.isdir(layout_gems_folder_src):
        create_link(layout_gems_folder_src, layout_gems_folder_target, copy)


def sync_layout_non_vfs(mode, target_platform, project_path, asset_type, warning_on_missing_assets, layout_target, override_pak_folder, copy):
    """
    Perform the logic to sync the layout folder with assets in non-VFS mode (LOOSE or PAK)

    :param mode:                        'LOOSE' or 'PAK' mode
    :param target_platform:             The target platform the layout is based on
    :param project_path:                The path to the project being synced
    :param asset_type:                  The asset type being synced
    :param warning_on_missing_assets:   If the built assets cannot be located (LOOSE or PAKs), then optionally warn vs raising an error
    :param layout_target:               The target layout folder to perform the sync on
    :param override_pak_folder:         The optional path to override the default pak folder for PAK asset mode (N/A for this function)
    :param copy:                        Option to copy instead of attempting to symlink/junction
    """

    assert mode in (ASSET_MODE_PAK, ASSET_MODE_LOOSE)

    name = project_name(project_path)
    if mode == ASSET_MODE_PAK:
        project_asset_folder = pak_source(project_path, name, asset_type, override_pak_folder)
        if not os.path.isdir(project_asset_folder):
            if warning_on_missing_assets:
                logging.warning(f'Pak folder for the project at path "{project_path}" is missing'
                                f' (expected at "{project_asset_folder}"). Skipping layout sync')
                return
            else:
                raise common.LmbrCmdError(f'Pak folder for the project at path "{project_path}" is missing (expected at'
                                          f' "{project_asset_folder}")',
                                          common.ERROR_CODE_ERROR_DIRECTORY)

    elif mode == ASSET_MODE_LOOSE:
        project_asset_folder = construct_and_validate_cache_project_asset_folder(project_path=project_path,
                                                                           asset_type=asset_type,
                                                                           warn_on_missing_project_cache=warning_on_missing_assets)
        if not project_asset_folder:
            logging.warning(
                f'Cannot locate built assets for project at path "{project_path}" (expected at "{project_asset_folder}").'
                f' Skipping layout sync')
            return
    else:
        assert False, "Invalid Mode {}".format(mode)

    # The root already includes gems. Removing children through a linked root would modify the source cache.
    layout_project_folder_src = project_asset_folder
    # Remove previous layout folder if it is a directory
    if os.path.isdir(layout_target):
        remove_link(layout_target)
    if os.path.isdir(layout_project_folder_src):
        create_link(layout_project_folder_src, layout_target, copy)

    # Create the assets to the layout
    copy_asset_files_to_layout(project_asset_folder=project_asset_folder,
                               target_platform=target_platform,
                               layout_target=layout_target)


def sync_layout_pak(target_platform, project_path, asset_type, warning_on_missing_assets, layout_target,
                    override_pak_folder, copy):
    sync_layout_non_vfs(mode=ASSET_MODE_PAK,
                        target_platform=target_platform,
                        project_path=project_path,
                        asset_type=asset_type,
                        warning_on_missing_assets=warning_on_missing_assets,
                        layout_target=layout_target,
                        override_pak_folder=override_pak_folder,
                        copy=copy)


def sync_layout_loose(target_platform, project_path, asset_type, warning_on_missing_assets, layout_target,
                      override_pak_folder, copy):
    sync_layout_non_vfs(mode=ASSET_MODE_LOOSE,
                        target_platform=target_platform,
                        project_path=project_path,
                        asset_type=asset_type,
                        warning_on_missing_assets=warning_on_missing_assets,
                        layout_target=layout_target,
                        override_pak_folder=override_pak_folder,
                        copy=copy)


ASSET_SYNC_MODE_FUNCTION = {
    ASSET_MODE_VFS: sync_layout_vfs,
    ASSET_MODE_PAK: sync_layout_pak,
    ASSET_MODE_LOOSE: sync_layout_loose
}


def project_name(project_path):
    name = common.read_project_name_from_project_json(project_path)
    if not name:
        raise common.LmbrCmdError(f'Project at path {project_path} does not have a valid project.json')
    return name


def pak_source(project_path, name, asset_type, override):
    if override:
        return pathlib.Path(override)
    return pathlib.Path(project_path) / PAK_FOLDER_NAME / f'{name.lower()}_{asset_type}_paks'


VFS_ROOT_FILES = ['engine.json'] + [
    f'bootstrap.{launcher}.{config}.setreg'
    for launcher in ('client', 'server', 'unified')
    for config in ('debug', 'profile', 'release')
]


def update_input_stamp(args, mode, name, source):
    """Request deployment when inputs change or a deployed file goes missing."""
    inputs = [mode, args.copy, name]
    layout = pathlib.Path(args.layout_root) if args.layout_root else None
    missing_output = False

    def add_source(path, copy, parents=()):
        nonlocal missing_output
        try:
            info = path.stat()
        except FileNotFoundError:
            inputs.append((str(path), 'missing'))
            return
        # Bundle fixup removes Finder metadata and interrupted signing files.
        if layout and not missing_output and path.name != '.DS_Store' and path.suffix != '.cstemp':
            missing_output = not (layout / path.relative_to(source)).exists()
        if not copy:
            # A linked directory stays live, but the link needs creating when it first appears.
            inputs.append((str(path), stat.S_ISDIR(info.st_mode)))
        elif stat.S_ISDIR(info.st_mode):
            # Match copytree's handling of links inside package and VFS directories.
            identity = (info.st_dev, info.st_ino)
            if identity in parents:
                raise common.LmbrCmdError(f'Circular asset directory link at {path}')
            inputs.append(str(path))
            for child in sorted(path.iterdir()):
                add_source(child, True, (*parents, identity))
        else:
            inputs.append((str(path), info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns))

    if mode == ASSET_MODE_PAK:
        add_source(source, args.copy)
    elif mode == ASSET_MODE_VFS:
        for name in ['config', 'gems']:
            add_source(source / name, args.copy)
        for name in VFS_ROOT_FILES:
            add_source(source / name, True)
    elif not args.copy:
        add_source(source, False)

    stamp = args.input_stamp
    content = json.dumps(inputs)
    if missing_output or not stamp.is_file() or stamp.read_text() != content:
        stamp.parent.mkdir(parents=True, exist_ok=True)
        stamp.write_text(content)


def sync_layout(args, mode, destination):
    ASSET_SYNC_MODE_FUNCTION[mode](
        target_platform=args.platform,
        project_path=args.project_path,
        asset_type=args.asset_type,
        warning_on_missing_assets=args.warn_on_missing_assets,
        layout_target=os.path.normpath(destination),
        override_pak_folder=args.override_pak_folder,
        copy=args.copy)


def bundle_entry(path):
    info = path.lstat()
    if stat.S_ISDIR(info.st_mode):
        return 'directory'
    return [info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns]


def bundle_entries(root):
    # An incomplete listing cannot establish ownership. Never follow links into the project cache.
    def walk(folder):
        for path in folder.iterdir():
            entry = bundle_entry(path)
            yield str(path.relative_to(root)), entry
            if entry == 'directory':
                yield from walk(path)

    if root.is_symlink():
        return {}
    return dict(walk(root))


def sync_mac_bundle(args, mode):
    """Validate ownership before replacing a layout, including transitions to and from linked builds."""
    layout = pathlib.Path(args.layout_root)
    manifest = args.mac_bundle_manifest
    loose = args.copy and mode == ASSET_MODE_LOOSE

    # Never follow an old layout link to the project cache, or use a manifest path as a deletion target.
    if any(parent.is_symlink() for parent in list(layout.parents)[:3]):
        raise common.LmbrCmdError(f'Refusing to update bundle assets through a symlink above {layout}')
    if manifest.is_symlink() or (manifest.exists() and not manifest.is_file()):
        raise common.LmbrCmdError(f'Invalid deployment record path {manifest}')
    if layout.exists() and not layout.is_symlink() and not layout.is_dir():
        raise common.LmbrCmdError(f'Expected an asset directory at {layout}')

    def check_ownership(root):
        entries = bundle_entries(root)
        recovery = 'Use a fresh app output by configuring a new build directory.'
        previous = {}
        if entries and manifest.is_file():
            try:
                previous = json.loads(manifest.read_text(encoding='utf-8'))
                if not isinstance(previous, dict):
                    raise ValueError('Invalid file list')
            except ValueError as error:
                raise common.LmbrCmdError(f'Invalid deployment record {manifest}. {recovery}') from error

        for name, entry in entries.items():
            path = layout / name
            if name in previous:
                if previous[name] != entry:
                    raise common.LmbrCmdError(f'Modified deployed asset {path}. {recovery}')
            elif (not loose or name.lower().endswith('.pak') or name in VFS_ROOT_FILES
                  or name.split(os.sep)[0] in ('config', 'gems')):
                raise common.LmbrCmdError(f'Untracked asset {path}. {recovery}')
        return previous.keys() & entries.keys()

    if loose:
        # A signed development app uses the live cache. Preserve unrelated resources already in the app.
        args.layout_root = construct_and_validate_cache_project_asset_folder(
            args.project_path, args.asset_type, args.warn_on_missing_assets)
        if layout.is_symlink():
            layout.unlink()
        elif layout.is_dir():
            for name in sorted(check_ownership(layout), reverse=True):
                path = layout / name
                if path.is_symlink() or path.is_file():
                    path.unlink()
                elif path.is_dir() and not any(path.iterdir()):
                    path.rmdir()
            if layout.is_dir() and not any(layout.iterdir()):
                layout.rmdir()
        manifest.unlink(missing_ok=True)
        return

    with tempfile.TemporaryDirectory(prefix=f'.{manifest.name}.', dir=manifest.parent) as scratch:
        staged = pathlib.Path(scratch) / 'assets'
        record = pathlib.Path(scratch) / 'manifest'
        sync_layout(args, mode, staged)
        if not staged.is_symlink() and staged.is_dir():
            files = bundle_entries(staged)
            record.write_text(json.dumps(files, sort_keys=True), encoding='utf-8')

        layout.parent.mkdir(parents=True, exist_ok=True)
        # Keep the old tree outside automatic cleanup until publication succeeds, even if rollback fails.
        backup = None
        if os.path.lexists(layout):
            backup = layout.rename(f'{scratch}.previous')
        installed = False
        try:
            if backup:
                # Check the tree being replaced, including any edits made while staging.
                check_ownership(backup)
            if os.path.lexists(staged):
                staged.rename(layout)
                installed = True
            if record.exists():
                record.replace(manifest)
            else:
                manifest.unlink(missing_ok=True)
        except BaseException:
            if installed:
                layout.rename(staged)
            if backup:
                backup.rename(layout)
            raise
        if backup:
            backup.rename(pathlib.Path(scratch) / 'previous')


def main(args):
    parser = argparse.ArgumentParser(description="Synchronize a project's assets to a layout folder")

    parser.add_argument('--project-path',
                        help='The project path whose assets we will sync.',
                        required=True)
    parser.add_argument('-p', '--platform',
                        help='Target platform for the layout.',
                        required=True)
    parser.add_argument('-a', '--asset-type',
                        help='The asset type to use for this deployment',
                        default='pc')
    parser.add_argument('--debug',
                        action='store_true',
                        help='Enable debug logs.')
    parser.add_argument('--warn-on-missing-assets',
                        action='store_true',
                        help='If the project does not have any built assets, warn rather than return an error')
    parser.add_argument('-m', '--mode',
                        type=str,
                        choices=ALL_ASSET_MODES,
                        default=ASSET_MODE_LOOSE,
                        help='Asset Mode (vfs|pak|loose)')
    parser.add_argument('-l', '--layout-root', help='Directory to synchronize.')
    parser.add_argument('--input-stamp', type=pathlib.Path,
                        help='Track changed inputs and missing layout outputs without deploying them.')
    parser.add_argument('--create-layout-root',
                        action='store_true',
                        help='If the layout root doesnt exist, create it')
    parser.add_argument('--override-pak-folder',
                        default='',
                        help='(optional) If provided, use this path as the path to the pak folder when creating layouts '
                             'in PAK mode. Otherwise, use the {project_path}/pak/${project}_${asset_type}_pak as the source pak folder')
    parser.add_argument('--build-config',
                        default='',
                        help='(optional) If provided, will adjust the asset mode if the provided build-config is "release"')
    parser.add_argument('-c', '--copy',
                        action='store_true',
                        help='Copy the files instead of symlinking.')
    parser.add_argument('--mac-bundle-manifest', type=pathlib.Path,
                        help='Track assets owned by this Mac launcher across copied and linked builds.')
    parser.add_argument('--verify',
                        action='store_true',
                        help='Option to perform a verification and report warnings against bootstrap and system configs based on the asset mode and type.')
    parser.add_argument('--fail-on-warning',
                        action='store_true',
                        help='Option to perform a verification of the layout against the bootstrap and system configs.')


    parsed_args = parser.parse_args(args)
    if not parsed_args.layout_root and (not parsed_args.input_stamp or parsed_args.mac_bundle_manifest):
        parser.error('--layout-root is required for deployment and Mac bundle checks')

    # Prepare the logging
    logging.basicConfig(format='%(levelname)s: %(message)s', level=logging.DEBUG if parsed_args.debug else logging.INFO)

    # Validate the asset mode
    input_asset_mode = parsed_args.mode.upper()
    if input_asset_mode not in ALL_ASSET_MODES:
        raise common.LmbrCmdError("Invalid asset mode '{}'. Must be one of : '{}'.".format(input_asset_mode, ','.join(ALL_ASSET_MODES)),
                                  common.ERROR_CODE_INVALID_PARAMETER)

    # Check if the build config is set, if so, check if its release
    build_config = parsed_args.build_config.upper()
    if build_config in PAK_ONLY_BUILD_CONFIGS:
        input_asset_mode = ASSET_MODE_PAK

    if parsed_args.input_stamp or parsed_args.mac_bundle_manifest:
        name = project_name(parsed_args.project_path)
        source = pathlib.Path(parsed_args.project_path) / CACHE_FOLDER_NAME / parsed_args.asset_type
        if input_asset_mode == ASSET_MODE_PAK:
            source = pak_source(parsed_args.project_path, name, parsed_args.asset_type, parsed_args.override_pak_folder)

        if parsed_args.mac_bundle_manifest:
            # A fresh launcher can use an external export cache. Never discard a prior deployment on a warning.
            if parsed_args.mac_bundle_manifest.is_file() or pathlib.Path(parsed_args.layout_root).is_symlink():
                parsed_args.warn_on_missing_assets = False
            if input_asset_mode == ASSET_MODE_PAK:
                if parsed_args.mode == ASSET_MODE_PAK or parsed_args.override_pak_folder or source.exists():
                    parsed_args.warn_on_missing_assets = False
                if not parsed_args.warn_on_missing_assets and not any(path.is_file() for path in source.glob('*.pak')):
                    raise common.LmbrCmdError(f'No PAK files found in {source}', common.ERROR_CODE_ERROR_DIRECTORY)

        if parsed_args.input_stamp:
            update_input_stamp(parsed_args, input_asset_mode, name, source)
            return

    logging.info("Starting (%s) Asset Synchronization in %s mode and project %s", parsed_args.asset_type, input_asset_mode, parsed_args.project_path)
    start_time = timeit.default_timer()
    if parsed_args.mac_bundle_manifest:
        sync_mac_bundle(parsed_args, input_asset_mode)
        if not parsed_args.layout_root:
            logging.warning("Cannot locate built assets for project at %s", parsed_args.project_path)
            return
    else:
        sync_layout(parsed_args, input_asset_mode, parsed_args.layout_root)
    duration = timeit.default_timer() - start_time
    logging.info("Asset Synchronization complete {:.2f} seconds".format(duration))

    # Remove broken symlinks/junctions to the layout folder
    if os.path.isdir(parsed_args.layout_root) and not os.path.exists(parsed_args.layout_root):
        remove_link(parsed_args.layout_root)

    if not os.path.isdir(parsed_args.layout_root):
        # If the layout target doesnt exist, check if we want to create it
        if parsed_args.create_layout_root:
            try:
                os.makedirs(parsed_args.layout_root, exist_ok=True)
            except OSError as e:
                raise common.LmbrCmdError("Unable to create layout folder '{}': {}".format(e,
                                                                                           parsed_args.layout_root),
                                          common.ERROR_CODE_ERROR_DIRECTORY)
        else:
            raise common.LmbrCmdError("Invalid layout folder (--layout-root): '{}'".format(parsed_args.layout_root),
                                      common.ERROR_CODE_ERROR_DIRECTORY)

    if parsed_args.verify:
        warnings = verify_layout(layout_dir=os.path.normpath(parsed_args.layout_root),
                                 platform_name=parsed_args.platform,
                                 project_path=parsed_args.project_path,
                                 asset_mode=input_asset_mode,
                                 asset_type=parsed_args.asset_type)
        if warnings > 0:
            if parsed_args.fail_on_warning:
                raise common.LmbrCmdError(f"Layout verification failed: {warnings} warnings.")
            logging.warning("%d layout warnings", warnings)


if __name__ == '__main__':

    try:
        main(sys.argv[1:])
        exit(0)

    except common.LmbrCmdError as err:
        print(str(err), file=sys.stderr)
        exit(err.code)
