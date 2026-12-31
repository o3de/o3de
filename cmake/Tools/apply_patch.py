#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

"""
Apply unified diffs while treating already-applied patches as success.
"""

import argparse
import io
import logging
import sys
from pathlib import Path

import patch_ng


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--verbose", action="store_true", help="Show successful patch diagnostics")
    parser.add_argument("--record", type=Path, help="Append the patched file names to the package record")
    parser.add_argument("patch_files", nargs="+", type=Path, help="Unified diffs to apply in order")
    args = parser.parse_args()

    # patch-ng warns about mismatches before recognizing an already-applied patch.
    diagnostics = io.StringIO()
    logging.basicConfig(
        level=logging.INFO if args.verbose else logging.WARNING,
        format="%(levelname)s: %(message)s",
        stream=sys.stderr if args.verbose else diagnostics,
    )

    source_directory = Path.cwd()
    patches = []
    outputs = set()
    try:
        for patch_file in args.patch_files:
            if not patch_file.is_file():
                raise FileNotFoundError("Patch file does not exist")
            patch_set = patch_ng.fromfile(str(patch_file))
            if not patch_set:
                raise ValueError("Unable to parse patch")
            patches.append((patch_file, patch_set))
            if args.record:
                outputs.update(patch_set.decode_clean(item.target, "b/") for item in patch_set.items)

        sys.stderr.write(diagnostics.getvalue())
        for patch_file, patch_set in patches:
            diagnostics.seek(0)
            diagnostics.truncate()
            logging.info("Applying patch %s in %s", patch_file, source_directory)
            if not patch_set.apply(root=str(source_directory)):
                raise ValueError("Failed to apply patch")

        if args.record:
            with args.record.open("a", encoding="utf-8") as record:
                for path in sorted(outputs):
                    if Path(path).is_file():
                        print(path, file=record)
    except (OSError, ValueError) as error:
        print(f"ERROR: {error} ({patch_file} in {source_directory})", file=sys.stderr)
        print(diagnostics.getvalue(), file=sys.stderr, end="")
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
