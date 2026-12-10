#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

"""
Apply unified diffs while treating already-applied patches as success.

The patches applied to a source directory are recorded in it (RECORD_DIR). When the patch set changes (a patch file
was edited, added or removed, including the last one: the set is then empty), the recorded patches are reverted in
reverse order first, so the current set is always applied to the pristine source; a source directory whose recorded patches cannot be reverted was changed by other
means and is reported instead of being patched further.
"""

import argparse
import hashlib
import logging
import shutil
from pathlib import Path

import patch_ng


logger = logging.getLogger(__name__)

RECORD_DIR = ".o3de_applied_patches"


def load_patch(patch_file: Path):
    patch_set = patch_ng.fromfile(str(patch_file))
    if not patch_set:
        logger.error("Unable to parse patch file: %s", patch_file)
    return patch_set


def recorded_patches(record_dir: Path) -> list:
    if not record_dir.is_dir():
        return []
    return sorted(record_dir.glob("*.patch"))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("patch_files", nargs="*", type=Path,
                        help="Unified diffs to apply in order; none reverts the previously applied ones")
    parser.add_argument("--content-sha256", action="append", default=[],
                        help="SHA256 of each patch file, in order, as computed at configure time")
    args = parser.parse_args()

    logging.basicConfig(level=logging.INFO, format="%(levelname)s: %(message)s")
    if args.content_sha256 and len(args.content_sha256) != len(args.patch_files):
        logger.error("%d --content-sha256 values for %d patch files", len(args.content_sha256), len(args.patch_files))
        return 1
    source_directory = Path.cwd()
    record_dir = source_directory / RECORD_DIR

    try:
        patch_files = []
        for index, patch_file in enumerate(args.patch_files):
            patch_file = patch_file.resolve()
            if not patch_file.is_file():
                logger.error("Patch file does not exist: %s", patch_file)
                return 1
            if args.content_sha256:
                actual = hashlib.sha256(patch_file.read_bytes()).hexdigest()
                if actual != args.content_sha256[index].lower():
                    logger.error("Patch file %s changed after configure (sha256 %s, configured %s): reconfigure",
                                 patch_file, actual, args.content_sha256[index])
                    return 1
            patch_files.append(patch_file)

        # Return the source to its pristine state if a different patch set was applied before.
        previous = recorded_patches(record_dir)
        current = [patch_file.read_bytes() for patch_file in patch_files]
        if previous and [p.read_bytes() for p in previous] != current:
            for recorded in reversed(previous):
                patch_set = load_patch(recorded)
                if not patch_set:
                    return 1
                logger.info("Reverting previously applied patch %s in %s", recorded.name, source_directory)
                if not patch_set.revert(root=str(source_directory)):
                    logger.error("Cannot revert previously applied patch %s: the source directory %s was changed "
                                 "by other means; delete it so that it is extracted again", recorded.name,
                                 source_directory)
                    return 1
            shutil.rmtree(record_dir)

        for patch_file in patch_files:
            patch_set = load_patch(patch_file)
            if not patch_set:
                return 1
            logger.info("Applying patch %s in %s", patch_file, source_directory)
            if not patch_set.apply(root=str(source_directory)):
                logger.error("Failed to apply patch: %s", patch_file)
                return 1

        if patch_files:
            record_dir.mkdir(exist_ok=True)
        for index, patch_file in enumerate(patch_files):
            (record_dir / f"{index:03d}.patch").write_bytes(patch_file.read_bytes())
    except (OSError, UnicodeError) as error:
        logger.error("Failed to apply patches in %s: %s", source_directory, error)
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
