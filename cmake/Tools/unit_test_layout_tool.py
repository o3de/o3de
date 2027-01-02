#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#


import json
import os
from pathlib import Path
import pytest
import shutil
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import Mock

ROOT_DEV_PATH = os.path.realpath(os.path.join(os.path.dirname(__file__), '..', '..'))
if ROOT_DEV_PATH not in sys.path:
    sys.path.append(ROOT_DEV_PATH)

from cmake.Tools import common, layout_tool


@pytest.mark.skipif(sys.platform == 'win32', reason='POSIX layout links')
@pytest.mark.parametrize('copy', [False, True])
def test_loose_layout_preserves_gems_on_retry(tmp_path, copy, monkeypatch):
    monkeypatch.chdir(tmp_path)
    (tmp_path / 'project.json').write_text('{"project_name":"Example"}')
    cache = tmp_path / 'Cache' / 'mac'
    marker = cache / 'gems' / 'asset'
    marker.parent.mkdir(parents=True)
    marker.write_text('keep')
    layout = tmp_path / 'app' / 'assets'
    layout.parent.mkdir()
    layout.symlink_to(cache, target_is_directory=True)

    for _ in range(2):
        layout_tool.sync_layout_non_vfs('LOOSE', 'Mac', '.', 'mac', False, str(layout), '', copy)
        assert marker.read_text() == 'keep'
        assert (layout / 'gems' / 'asset').samefile(marker) == (not copy)


@pytest.mark.skipif(sys.platform != 'darwin', reason='Mac app bundle layout')
def test_signed_mac_bundle_uses_live_cache(tmp_path):
    (tmp_path / 'project.json').write_text('{"project_name":"Example"}')
    cache = tmp_path / 'Cache' / 'mac'
    marker = cache / 'gems' / 'asset'
    marker.parent.mkdir(parents=True)
    marker.write_text('keep')
    layout = tmp_path / 'assets'
    layout.symlink_to(cache, target_is_directory=True)

    args = ['--project-path', str(tmp_path), '-p', 'Mac', '-a', 'mac', '-l', str(layout),
            '--copy', '--mac-bundle-manifest', str(tmp_path / 'manifest'), '--create-layout-root']
    layout_tool.main(args + ['-m', 'LOOSE'])

    assert not layout.is_symlink() and not layout.exists()
    assert marker.read_text() == 'keep'

    paks = tmp_path / 'Pak' / 'example_mac_paks'
    paks.mkdir(parents=True)
    (paks / 'level.pak').write_bytes(b'level')
    layout_tool.main(args + ['-m', 'PAK'])
    assert (layout / 'level.pak').read_bytes() == b'level'

    (layout / 'external.txt').write_text('keep')
    layout_tool.main(args + ['-m', 'LOOSE'])
    assert not (layout / 'level.pak').exists()
    assert (layout / 'external.txt').read_text() == 'keep'
    assert (paks / 'level.pak').read_bytes() == b'level'


def test_copy_asset_files_to_layout_success(tmp_path, monkeypatch):
    src = tmp_path / 'source'
    dest = tmp_path / 'destination'
    src.mkdir()
    dest.mkdir()
    for name in ['assetprocessorplatformconfig.setreg', 'system_other_pc', 'system_mac_pc', 'new', 'changed', 'same', 'folder']:
        (src / name).write_text('source')
    (src / 'subdirectory').mkdir()
    (dest / 'folder').mkdir()
    (dest / 'changed').write_text('old')
    shutil.copy2(src / 'same', dest / 'same')
    copy = shutil.copy2
    copied = []

    def record_copy(source, target):
        copied.append(os.path.basename(source))
        return copy(source, target)

    monkeypatch.setattr(shutil, 'copy2', record_copy)
    layout_tool.copy_asset_files_to_layout(src, 'Mac', dest)
    assert sorted(copied) == ['changed', 'new', 'system_mac_pc']
    assert (dest / 'changed').read_text() == 'source'
    assert (dest / 'folder').is_dir()


@pytest.mark.parametrize('fail', [False, True])
def test_create_windows_junction(tmp_path, monkeypatch, fail):
    src = tmp_path / 'src'
    dst = tmp_path / 'dst'
    junction = Mock()
    monkeypatch.setitem(sys.modules, '_winapi', SimpleNamespace(CreateJunction=junction))
    monkeypatch.setattr(layout_tool, 'PLATFORM_NAME', 'Windows')
    if fail:
        junction.side_effect = OSError(5, 'junction creation failed')
        with pytest.raises(common.LmbrCmdError, match='junction creation failed'):
            layout_tool.create_link(src, dst, False)
    else:
        layout_tool.create_link(src, dst, False)
    junction.assert_called_once_with(str(src), str(dst))


@pytest.mark.parametrize('cache_exists', [False, True])
@pytest.mark.parametrize('warn', [False, True])
def test_cache_lookup(tmp_path, cache_exists, warn):
    root = tmp_path / 'Cache'
    if cache_exists:
        root.mkdir()
    lookup = layout_tool.construct_and_validate_cache_project_asset_folder
    if warn:
        assert lookup(tmp_path, 'pc', True) is None
    else:
        with pytest.raises(common.LmbrCmdError):
            lookup(tmp_path, 'pc', False)
    (root / 'pc').mkdir(parents=True)
    assert lookup(tmp_path, 'pc', warn) == str(root / 'pc')


# Keep the deployment contract independent of the tool's file list.
VFS_BOOTSTRAP_FILES = {
    f'bootstrap.{launcher}.{config}.setreg'
    for launcher in ('client', 'server', 'unified')
    for config in ('debug', 'profile', 'release')
}


@pytest.fixture
def project(tmp_path, monkeypatch):
    monkeypatch.setattr(tempfile, 'tempdir', str(tmp_path))
    root = tmp_path / 'Project'
    cache = root / 'Cache' / 'mac'
    (cache / 'config').mkdir(parents=True)
    (cache / 'config' / 'settings').write_text('live')
    for name in VFS_BOOTSTRAP_FILES | {'engine.json'}:
        (cache / name).write_text('{}')
    (root / 'project.json').write_text('{"project_name":"Example"}')
    paks = root / 'Pak' / 'example_mac_paks'
    paks.mkdir(parents=True)
    (paks / 'level.pak').write_bytes(b'pak')
    return root


@pytest.mark.parametrize('copy', [False, True])
@pytest.mark.parametrize('gems', [False, True])
@pytest.mark.parametrize('existing', [False, True])
@pytest.mark.parametrize('platform', ['Mac', 'Android'])
def test_sync_layout_vfs(project, tmp_path, copy, gems, existing, platform):
    cache = project / 'Cache' / 'mac'
    if gems:
        (cache / 'gems').mkdir()
        (cache / 'gems' / 'gem').write_text('data')
    first = tmp_path / 'first'
    if existing:
        first.mkdir()
        (first / 'retired').write_text('old')
    for layout in [first, tmp_path / 'second', first]:
        layout_tool.sync_layout_vfs(platform, str(project), 'mac', False, str(layout), '', copy)
        assert (layout / 'config' / 'settings').read_text() == 'live'
        assert (layout / 'gems' / 'gem').exists() == gems
        assert not (layout / 'retired').exists()
        assert (layout / 'engine.json').is_file()
        assert {path.name for path in layout.glob('bootstrap.*.setreg')} == VFS_BOOTSTRAP_FILES
        assert (layout / 'config').samefile(cache / 'config') == (not copy)
    assert not first.samefile(tmp_path / 'second')


@pytest.mark.parametrize('mode,override', [('LOOSE', False), ('PAK', False), ('PAK', True)])
@pytest.mark.parametrize('copy', [False, True])
@pytest.mark.parametrize('existing', [False, True])
def test_sync_layout_non_vfs(project, tmp_path, mode, override, copy, existing):
    layout = tmp_path / 'assets'
    if existing:
        layout.mkdir()
        (layout / 'retired').touch()
    pak_override = ''
    if override:
        pak_override = tmp_path / 'other packages'
        pak_override.mkdir()
        (pak_override / 'level.pak').write_bytes(b'override')
    for _ in range(2):
        layout_tool.sync_layout_non_vfs(mode, 'Mac', str(project), 'mac', False, str(layout), pak_override, copy)
        assert not (layout / 'retired').exists()
        if mode == 'PAK':
            assert (layout / 'level.pak').read_bytes() == (b'override' if override else b'pak')
        else:
            assert (layout / 'config' / 'settings').read_text() == 'live'
            assert layout.samefile(project / 'Cache' / 'mac') == (not copy)


@pytest.fixture
def deploy(project, tmp_path):
    def invoke(mode, *flags, copy=True):
        if copy:
            flags += ('--copy',)
        layout_tool.main(['--project-path', str(project), '-p', 'Mac', '-a', 'mac', '-m', mode, *flags,
                          '-l', str(tmp_path / 'assets'), '--mac-bundle-manifest', str(tmp_path / 'record')])
        return tmp_path / 'assets'
    return invoke


@pytest.mark.parametrize('mode', ['PAK', 'VFS'])
@pytest.mark.parametrize('damage', ['lost', 'invalid', 'empty'])
def test_lost_deployment_record_does_not_silently_keep_old_assets(tmp_path, deploy, mode, damage):
    layout = deploy(mode)
    old = set(layout.rglob('*'))
    record = tmp_path / 'record'
    if damage == 'lost':
        record.unlink()
    else:
        record.write_text('[' if damage == 'invalid' else '{}')
    with pytest.raises(common.LmbrCmdError, match='fresh app output'):
        deploy('LOOSE')
    assert set(layout.rglob('*')) == old


@pytest.mark.parametrize('mode', ['PAK', 'VFS'])
def test_redeploy_checks_ownership_before_removal(tmp_path, deploy, mode):
    layout = deploy('PAK')
    (layout / 'extra').write_text('unrelated')
    with pytest.raises(common.LmbrCmdError, match='Untracked asset'):
        deploy(mode)
    assert (layout / 'extra').read_text() == 'unrelated'
    assert (layout / 'level.pak').read_bytes() == b'pak'
    (layout / 'extra').unlink()
    deploy(mode)
    deploy('LOOSE')
    assert not layout.exists()


def test_missing_input_does_not_destroy_a_valid_layout(project, deploy, tmp_path):
    layout = deploy('LOOSE', '--build-config', 'release')
    previous = (tmp_path / 'record').read_bytes()
    (project / 'Cache' / 'mac' / 'engine.json').unlink()
    with pytest.raises(FileNotFoundError):
        deploy('VFS')
    (project / 'Cache').rename(project / 'offline')
    with pytest.raises(common.LmbrCmdError):
        deploy('VFS', '--warn-on-missing-assets')
    (project / 'Pak').rename(project / 'absent')
    with pytest.raises(common.LmbrCmdError):
        deploy('LOOSE', '--build-config', 'release', '--warn-on-missing-assets', '--create-layout-root')
    assert (layout / 'level.pak').read_bytes() == b'pak'
    assert (tmp_path / 'record').read_bytes() == previous


def test_release_without_embedded_assets_allows_external_cache(project, deploy):
    (project / 'Pak').rename(project / 'absent')
    flags = ['--build-config', 'release', '--warn-on-missing-assets', '--create-layout-root']
    assert deploy('LOOSE', *flags).is_dir()
    with pytest.raises(common.LmbrCmdError):
        deploy('PAK', *flags)
    with pytest.raises(common.LmbrCmdError):
        deploy('LOOSE', *flags, '--override-pak-folder', str(project / 'missing'))
    (project / 'Pak' / 'example_mac_paks').mkdir(parents=True)
    with pytest.raises(common.LmbrCmdError):
        deploy('PAK', *flags)


@pytest.mark.parametrize('name', ['new.txt', 'level.pak'])
def test_changes_during_staging_are_preserved(deploy, tmp_path, monkeypatch, name):
    layout = deploy('PAK')
    previous = (tmp_path / 'record').read_bytes()
    sync = layout_tool.sync_layout

    def edit_during_copy(*args):
        sync(*args)
        (layout / name).write_text('local edit')

    monkeypatch.setattr(layout_tool, 'sync_layout', edit_during_copy)
    with pytest.raises(common.LmbrCmdError, match='Untracked|Modified'):
        deploy('PAK')
    assert (layout / name).read_text() == 'local edit'
    assert (tmp_path / 'record').read_bytes() == previous


def test_incomplete_listing_preserves_existing_layout(project, deploy, monkeypatch):
    (project / 'Pak' / 'example_mac_paks' / 'nested').mkdir()
    layout = deploy('PAK')
    extra = layout / 'nested' / 'extra'
    extra.write_text('keep')
    scan = os.scandir

    def deny_scan(path):
        if not isinstance(path, int) and Path(path).name == 'nested' and (Path(path) / 'extra').exists():
            raise PermissionError('cannot list nested assets')
        return scan(path)

    monkeypatch.setattr(os, 'scandir', deny_scan)
    with pytest.raises(PermissionError, match='cannot list nested assets'):
        deploy('PAK')
    assert extra.read_text() == 'keep'


@pytest.mark.parametrize('mode,asset', [('PAK', 'level.pak'), ('VFS', 'config/settings')])
def test_missing_output_triggers_one_redeployment(tmp_path, deploy, mode, asset):
    stamp = tmp_path / 'stamp'
    layout = deploy(mode)
    deploy(mode, '--input-stamp', str(stamp))
    os.utime(stamp, (100, 100))
    (layout / asset).unlink()
    deploy(mode, '--input-stamp', str(stamp))
    assert not (layout / asset).exists()
    assert stamp.stat().st_mtime > 100
    deploy(mode)
    assert (layout / asset).is_file()
    os.utime(stamp, (100, 100))
    deploy(mode, '--input-stamp', str(stamp))
    assert stamp.stat().st_mtime == 100


@pytest.mark.parametrize('mode', ['VFS', 'PAK'])
def test_input_stamp_detects_preserved_time_changes(project, tmp_path, mode):
    stamp = tmp_path / 'stamp'
    args = ['-p', 'Mac', '-a', 'mac', '--project-path', str(project), '--input-stamp', str(stamp), '--copy', '-m', mode]
    path = project / 'Pak' / 'example_mac_paks' / 'level.pak'
    if mode == 'VFS':
        path = project / 'Cache' / 'mac' / 'config' / 'settings'
    layout_tool.main(args)
    initial = stamp.read_bytes()
    old_time = stamp.stat().st_mtime_ns
    layout_tool.main(args)
    assert stamp.stat().st_mtime_ns == old_time
    replacement = tmp_path / 'replacement'
    replacement.write_bytes(b'x' * path.stat().st_size)
    os.utime(replacement, ns=(path.stat().st_atime_ns, path.stat().st_mtime_ns))
    replacement.replace(path)
    layout_tool.main(args)
    assert stamp.read_bytes() != initial


@pytest.mark.parametrize('mode', ['PAK', 'LOOSE'])
def test_invalid_project_preserves_existing_layout(project, tmp_path, mode):
    (project / 'project.json').write_text('{}')
    dest = tmp_path / 'assets'
    dest.mkdir()
    (dest / 'old').touch()
    with pytest.raises(common.LmbrCmdError, match='project.json'):
        layout_tool.sync_layout_non_vfs(mode, 'Mac', str(project), 'mac', False, dest, project / 'Pak', True)
    assert (dest / 'old').exists()


def test_partial_vfs_record_preserves_layout(tmp_path, deploy):
    layout = deploy('VFS')
    record = tmp_path / 'record'
    data = json.loads(record.read_text())
    record.write_text(json.dumps({name: item for name, item in data.items() if not name.startswith('config')}))
    with pytest.raises(common.LmbrCmdError, match='Untracked asset'):
        deploy('LOOSE')
    assert (layout / 'config' / 'settings').is_file()
    assert (layout / 'engine.json').is_file()


def test_layout_root_file_is_preserved(tmp_path, deploy):
    target = tmp_path / 'assets'
    target.write_text('unrelated')
    with pytest.raises(common.LmbrCmdError, match='asset directory'):
        deploy('PAK', copy=False)
    assert target.read_text() == 'unrelated'


@pytest.mark.skipif(sys.platform == 'win32', reason='POSIX layout links')
def test_switch_fixup_modes_preserves_cache(project, deploy):
    layout = deploy('PAK')
    marker = layout / 'foreign'
    marker.touch()
    with pytest.raises(common.LmbrCmdError, match='Untracked asset'):
        deploy('LOOSE', copy=False)
    assert marker.exists()
    marker.unlink()
    deploy('LOOSE', copy=False)
    assert layout.samefile(project / 'Cache' / 'mac')
    deploy('VFS', copy=False)
    assert (layout / 'config').is_symlink()
    (project / 'Cache' / 'mac' / 'engine.json').unlink()
    with pytest.raises(FileNotFoundError):
        deploy('VFS', copy=False)
    assert (layout / 'engine.json').is_file()
    deploy('PAK')
    assert (layout / 'level.pak').is_file()
    assert (project / 'Cache' / 'mac' / 'config' / 'settings').read_text() == 'live'


def test_manifest_publish_failure_rolls_back_layout(deploy, tmp_path, monkeypatch):
    layout = deploy('PAK')
    previous = (tmp_path / 'record').read_bytes()
    monkeypatch.setattr(Path, 'replace', Mock(side_effect=OSError('publish failed')))
    with pytest.raises(OSError, match='publish failed'):
        deploy('VFS')
    assert (tmp_path / 'record').read_bytes() == previous
    assert (layout / 'level.pak').read_bytes() == b'pak'
    assert not (layout / 'config').exists()


def test_blocked_rollback_keeps_previous_assets(deploy, tmp_path, monkeypatch):
    layout = deploy('PAK')
    rename = Path.rename

    def block_restore(path, destination):
        if destination == layout and (path / 'level.pak').exists():
            raise PermissionError('restore blocked')
        return rename(path, destination)

    monkeypatch.setattr(Path, 'rename', block_restore)
    monkeypatch.setattr(Path, 'replace', Mock(side_effect=OSError('publish failed')))
    with pytest.raises(PermissionError, match='restore blocked'):
        deploy('VFS')
    assert [pak.read_bytes() for pak in tmp_path.glob('*.previous/level.pak')] == [b'pak']


@pytest.mark.skipif(sys.platform == 'win32', reason='POSIX layout links')
def test_symlinked_resources_are_never_cleaned(project, tmp_path):
    external = tmp_path / 'external'
    external.mkdir()
    (external / 'assets').mkdir()
    marker = external / 'assets' / 'level.pak'
    marker.write_text('keep')
    record = tmp_path / 'record'
    record.write_text(json.dumps({'level.pak': layout_tool.bundle_entry(marker)}))
    link = tmp_path / 'Resources'
    link.symlink_to(external, target_is_directory=True)
    with pytest.raises(common.LmbrCmdError, match='symlink'):
        layout_tool.main(['--project-path', str(project), '-p', 'Mac', '-a', 'mac', '-m', 'LOOSE', '--copy',
                          '-l', str(link / 'assets'), '--mac-bundle-manifest', str(record)])
    assert marker.read_text() == 'keep'


@pytest.mark.skipif(sys.platform == 'win32', reason='POSIX layout links')
def test_input_stamp_follows_linked_assets_and_rejects_cycles(project, tmp_path):
    stamp = tmp_path / 'stamp'
    args = ['-p', 'Mac', '-a', 'mac', '--project-path', str(project), '--input-stamp', str(stamp), '--copy', '-m', 'VFS']
    cache = project / 'Cache' / 'mac'
    (cache / 'gems').symlink_to(cache / 'config', target_is_directory=True)
    layout_tool.main(args)
    assert any(entry[0] == str(cache / 'gems' / 'settings') for entry in json.loads(stamp.read_text())
               if isinstance(entry, list))
    (cache / 'config' / 'cycle').symlink_to(cache, target_is_directory=True)
    with pytest.raises(common.LmbrCmdError, match='Circular'):
        layout_tool.main(args)


@pytest.mark.skipif(sys.platform != 'darwin', reason='Mac inode change times')
def test_redeploy_rejects_same_time_local_edits(deploy):
    asset = deploy('PAK') / 'level.pak'
    original = asset.stat()
    asset.write_bytes(b'new')
    os.utime(asset, ns=(original.st_atime_ns, original.st_mtime_ns))
    with pytest.raises(common.LmbrCmdError, match='Modified deployed asset'):
        deploy('PAK')
    assert asset.read_bytes() == b'new'
