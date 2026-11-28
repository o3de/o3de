"""
Copyright (c) Contributors to the Open 3D Engine Project.
For complete copyright and license terms please see the LICENSE at the root of this distribution.

SPDX-License-Identifier: Apache-2.0 OR MIT
"""


def openxr_assets_and_components():
    from pathlib import Path

    import azlmbr.paths

    from editor_python_test_tools.asset_utils import Asset
    from editor_python_test_tools.editor_entity_utils import EditorEntity
    from editor_python_test_tools.prefab_utils import Prefab
    from editor_python_test_tools.utils import Report, TestHelper

    TestHelper.init_idle()
    for path in (
        "openxrvk/system.xrprofiles",
        "openxrvk/default.xractions",
        "passes/openxrpasstemplates.azasset",
    ):
        Asset.find_asset_by_path(path)

    TestHelper.open_level("Graphics", "base_empty")
    entity = EditorEntity.create_editor_entity("XR camera")
    entity.add_component("XR Camera Movement")
    Report.result(
        ("XR Camera Movement component is available", "XR Camera Movement component is missing"),
        entity.has_component("XR Camera Movement"),
    )
    entity.delete()

    prefab_folder = Path(azlmbr.paths.engroot) / "Gems/OpenXR/Assets/Devices/Generic/Prefabs"
    for hand in ("Left", "Right"):
        controller = Prefab.get_prefab(str(prefab_folder / f"{hand}Controller.prefab")).instantiate()
        ray = EditorEntity.find_editor_entity("Cone", must_be_unique=True)
        interactor, = ray.get_components_of_type(["XR Ray Interactor"])
        Report.result(
            (f"{hand} grip action override loaded", f"{hand} grip action override is missing"),
            interactor.get_component_property_value("Action name of the grip") == f"{hand.lower()}_grip",
        )
        Prefab.remove_prefabs([controller])


if __name__ == "__main__":
    from editor_python_test_tools.utils import Report

    Report.start_test(openxr_assets_and_components)
