#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

"""Editor-gating tests for the Class Creation Wizard.

The rule under test: editor functionality -- the editor component files, their cmake
and module registration, and the runtime component's Add Component menu edit -- is made
ONLY when the template's editor toggle is deliberately turned ON. It must not matter
whether the toggle was shown and left off, hidden (the gem has no editor module), or
never supplied by the front end at all.

Run with any Python that can import PySide6:
    python -m unittest discover -s Tools/ClassCreationWizard/Tests -v
"""

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOL_DIR = Path(__file__).resolve().parents[1]
ENGINE_DIR = TOOL_DIR.parents[1]
sys.path.insert(0, str(TOOL_DIR))

import ClassWizard as cw  # noqa: E402 -- needs TOOL_DIR on sys.path


# ============================================================================
# Fixture gem
# ============================================================================

CMAKELISTS = """\
ly_add_target(
    NAME MyGem.Private.Object STATIC
    NAMESPACE Gem
    FILES_CMAKE
        mygem_private_files.cmake
    INCLUDE_DIRECTORIES
        PRIVATE
            Source
)
"""

MODULE_CPP = """\
#include <AzCore/Module/Module.h>

namespace MyGem
{
    class MODULE_CLASS
        : public AZ::Module
    {
    public:
        MODULE_CLASS()
        {
            m_descriptors.insert(m_descriptors.end(), {
                MyGemSystemComponent::CreateDescriptor(),
            });
        }
    };
}
"""


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


def make_gem(root, with_editor_module):
    """Build a minimal external gem and return its Code/ directory, which is the
    wizard's destination for an external gem. The editor half (an editor module
    and an editor files list) exists only when with_editor_module is set."""
    code = root / "MyGem" / "Code"
    write(code / "CMakeLists.txt", CMAKELISTS)
    write(code / "mygem_private_files.cmake", "set(FILES\n    Source/MyGemModuleInterface.h\n)\n")
    write(code / "Source" / "MyGemModule.cpp", MODULE_CPP.replace("MODULE_CLASS", "MyGemModule"))

    if with_editor_module:
        write(code / "mygem_editor_private_files.cmake", "set(FILES\n    Source/Tools/MyGemEditorModule.cpp\n)\n")
        write(code / "Source" / "Tools" / "MyGemEditorModule.cpp",
              MODULE_CPP.replace("MODULE_CLASS", "MyGemEditorModule"))
    return code


# ============================================================================
# Harness
# ============================================================================

def setUpModule():
    cw.CommandPluginLoader(logger=lambda msg: None).discover_and_load(TOOL_DIR)


def load_template(name):
    scanner = cw.WizardTemplateScanner(logger=lambda msg: None)
    return scanner._parse_template(ENGINE_DIR / "Templates" / name / "template.json")


def stage_without_o3de_cli(self, stage_dir, namespace, component_name, component_template,
                           keep_license, template_path=None):
    """Stand-in for 'o3de create-from-template': copy Template/ into the stage and fill
    the placeholders the real CLI fills. Everything after staging runs for real."""
    fills = {
        "${Name}": component_name,
        "${SanitizedCppName}": component_name,
        "${GemName}": namespace,
        "${Random_Uuid}": "00000000-0000-0000-0000-000000000000",
    }

    def fill(text):
        for placeholder, value in fills.items():
            text = text.replace(placeholder, value)
        return text

    template_root = template_path / "Template"
    for source in template_root.rglob("*"):
        if source.is_dir():
            continue
        target = stage_dir / fill(source.relative_to(template_root).as_posix())
        write(target, fill(source.read_text(encoding="utf-8")))
    return True


# ============================================================================
# Condition rules
# ============================================================================

class ConditionRuleTests(unittest.TestCase):

    def toggle(self, var_name, default_value, show_if=None):
        return cw.InputVarDef(var_name=var_name, input_type="toggle", title=var_name,
                              default_value=default_value, show_if=show_if)

    def resolver(self, supplied, *declared_inputs):
        return cw.VariableResolver({}, supplied, declared_inputs=list(declared_inputs))

    # ---- the evaluator

    def test_undefined_flag_is_off(self):
        resolver = cw.VariableResolver({}, {})
        self.assertFalse(resolver.evaluate_condition("include_editor"))
        self.assertTrue(resolver.evaluate_condition("!include_editor"))

    def test_defined_flag_follows_its_value(self):
        self.assertTrue(cw.VariableResolver({}, {"include_editor": True}).evaluate_condition("include_editor"))
        self.assertFalse(cw.VariableResolver({}, {"include_editor": False}).evaluate_condition("include_editor"))

    # ---- inputs the front end did not supply

    def test_unsupplied_input_takes_its_default(self):
        runs_unless_turned_off = self.toggle("add_bus_interface", default_value=True)
        off_unless_turned_on = self.toggle("add_tests", default_value=False)
        resolver = self.resolver({}, runs_unless_turned_off, off_unless_turned_on)

        self.assertTrue(resolver.evaluate_condition("add_bus_interface"))
        self.assertFalse(resolver.evaluate_condition("add_tests"))

    def test_unsupplied_gated_input_is_off_even_when_its_default_is_on(self):
        gated_default_on = self.toggle("include_editor", default_value=True, show_if="hasEditor")
        resolver = self.resolver({}, gated_default_on)

        self.assertIs(resolver.variables["include_editor"], False)
        self.assertFalse(resolver.evaluate_condition("include_editor"))

    def test_supplied_value_beats_every_default(self):
        on_by_default = self.toggle("add_bus_interface", default_value=True)
        gated_off_by_default = self.toggle("include_editor", default_value=False, show_if="hasEditor")

        turned_off = self.resolver({"add_bus_interface": False}, on_by_default)
        turned_on = self.resolver({"include_editor": True}, gated_off_by_default)
        self.assertFalse(turned_off.evaluate_condition("add_bus_interface"))
        self.assertTrue(turned_on.evaluate_condition("include_editor"))

    def test_basic_component_when_nothing_is_supplied(self):
        resolver = self.resolver({}, *load_template("DefaultComponent").input_vars)

        self.assertIs(resolver.variables["add_bus_interface"], True)   # runs unless turned off
        self.assertIs(resolver.variables["include_editor"], False)     # off unless turned on

    def test_every_gated_input_of_every_shipped_template_is_off_when_unsupplied(self):
        scanner = cw.WizardTemplateScanner(logger=lambda msg: None)
        for template_json in sorted((ENGINE_DIR / "Templates").glob("*/template.json")):
            template = scanner._parse_template(template_json)
            if not template:
                continue
            resolver = cw.VariableResolver({}, {}, declared_inputs=template.input_vars)
            for var in template.input_vars:
                if var.show_if:
                    with self.subTest(template=template.template_name, var=var.var_name):
                        self.assertFalse(resolver.evaluate_condition(var.var_name))


# ============================================================================
# Whole pipeline: Basic Component into a throwaway gem
# ============================================================================

@unittest.skipIf(sys.version_info < (3, 10),
                 "the wizard's commands write files with Path.write_text(newline=), which needs Python 3.10+")
class EditorGatingTests(unittest.TestCase):

    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix="cw_gating_"))
        self.addCleanup(shutil.rmtree, self.root, ignore_errors=True)

        stage_stub = mock.patch.object(cw.ComponentCreator, "_create_staged_component", stage_without_o3de_cli)
        stage_stub.start()
        self.addCleanup(stage_stub.stop)

    # ---- helpers

    def create_widget(self, code, dynamic_fields):
        """Run the wizard's real pipeline for a Basic Component named Widget with
        Register Automatically on -- what the GUI's Create button does."""
        template = load_template("DefaultComponent")
        runtime_target = next(t for t in cw.CMakeAnalyzer.scan_targets(code, "MyGem")
                              if t.name == "MyGem.Private.Object")
        created = cw.ComponentCreator(ENGINE_DIR, logger=lambda msg: None).create_component({
            "component_name": "Widget",
            "namespace": "MyGem",
            "dest_dir": code,
            "keep_license": False,
            "strip_comments": False,
            "automatic_register": True,
            "build_target": runtime_target,
            "dynamic_fields": dynamic_fields,
            "wizard_template": template,
            "component_template": template.template_name,
        })
        self.assertTrue(created)

    def read(self, code, relative_path):
        return (code / relative_path).read_text(encoding="utf-8")

    def editor_widget_traces(self, code):
        """Relative paths of every file in the gem that is, or mentions, EditorWidget."""
        return sorted(
            path.relative_to(code).as_posix()
            for path in code.rglob("*")
            if path.is_file() and ("EditorWidget" in path.name or "EditorWidget" in path.read_text(encoding="utf-8"))
        )

    # ---- toggle never turned on: no editor functionality, however the toggle was handled

    def test_hidden_toggle_makes_no_editor_functionality(self):
        # The GUI skips the toggle when the gem has no editor module, so it sends no value for it.
        code = make_gem(self.root, with_editor_module=False)
        self.create_widget(code, {"add_bus_interface": True})

        self.assertEqual([], self.editor_widget_traces(code))
        self.assertIn('AppearsInAddComponentMenu, AZ_CRC_CE("Game"))', self.read(code, "Source/WidgetComponent.cpp"))

    def test_front_end_that_supplies_nothing_gets_each_default(self):
        code = make_gem(self.root, with_editor_module=False)
        self.create_widget(code, {})

        self.assertEqual([], self.editor_widget_traces(code))                       # include_editor: off unless turned on
        self.assertTrue((code / "Include/MyGem/WidgetInterface.h").is_file())      # add_bus_interface: runs unless turned off

    def test_default_on_process_is_skipped_when_turned_off(self):
        code = make_gem(self.root, with_editor_module=False)
        self.create_widget(code, {"add_bus_interface": False})

        self.assertFalse((code / "Include/MyGem/WidgetInterface.h").exists())

    def test_visible_toggle_left_off_makes_no_editor_functionality(self):
        code = make_gem(self.root, with_editor_module=True)
        self.create_widget(code, {"add_bus_interface": True, "include_editor": False})

        self.assertEqual([], self.editor_widget_traces(code))
        self.assertIn('AppearsInAddComponentMenu, AZ_CRC_CE("Game"))', self.read(code, "Source/WidgetComponent.cpp"))

    # ---- toggle deliberately on: editor functionality, in the editor targets only

    def test_toggle_on_makes_editor_functionality_in_the_editor_targets_only(self):
        code = make_gem(self.root, with_editor_module=True)
        self.create_widget(code, {"add_bus_interface": True, "include_editor": True})

        self.assertTrue((code / "Source/Tools/EditorWidgetComponent.h").is_file())
        self.assertTrue((code / "Source/Tools/EditorWidgetComponent.cpp").is_file())
        self.assertIn("EditorWidgetComponent.cpp", self.read(code, "mygem_editor_private_files.cmake"))
        self.assertIn("EditorWidgetComponent::CreateDescriptor()",
                      self.read(code, "Source/Tools/MyGemEditorModule.cpp"))
        self.assertIn('AppearsInAddComponentMenu, AZ_CRC_CE(""))', self.read(code, "Source/WidgetComponent.cpp"))

        # None of it leaks into the runtime build.
        self.assertNotIn("EditorWidget", self.read(code, "mygem_private_files.cmake"))
        self.assertNotIn("EditorWidget", self.read(code, "Source/MyGemModule.cpp"))


if __name__ == "__main__":
    unittest.main()
