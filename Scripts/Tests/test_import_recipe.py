# Copyright Natali Caggiano. MIT license; fork regression tests.
"""Pure recipe validation only. Marker files are not importable 3D fixtures."""
import importlib.util
import json
import pathlib
import sys
import tempfile
import unittest

# Loading the plugin recipe must not leave __pycache__ inside Resources/Python:
# BuildPlugin copies that folder into the distributed package.
sys.dont_write_bytecode = True

ROOT = pathlib.Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("uc_import", ROOT / "UnrealClaude/Resources/Python/import_model.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class RecipeTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.source = pathlib.Path(self.temp.name) / "marker.glb"
        self.source.write_bytes(b"NOT_A_REAL_MODEL")
        self.recipe = dict(source=str(self.source), destination="/Game/Imports/Fixture",
                           expected_size_cm=[100, 100, 100])

    def invalid(self, **changes):
        with self.assertRaises((ValueError, TypeError)):
            module.validate_recipe(dict(self.recipe, **changes))

    def test_defaults_do_not_save_or_replace(self):
        r = module.validate_recipe(self.recipe)
        self.assertFalse(r["save"])
        self.assertFalse(r["replace_existing"])

    def test_missing_source(self):
        self.invalid(source=str(self.source.with_name("absent.fbx")))

    def test_relative_source(self):
        self.invalid(source="marker.glb")

    def test_unknown_option(self):
        self.invalid(automatic_approval=True)

    def test_path_traversal(self):
        self.invalid(destination="/Game/../Engine")

    def test_material_object_path(self):
        self.invalid(materials={"0": "/Engine/Default"})

    def test_lod_order(self):
        self.invalid(lod_percentages=[1, .3, .5])

    def test_invalid_numbers(self):
        for value in [True, float("inf"), float("nan"), 0]:
            with self.subTest(value=value):
                self.invalid(scale_multiplier=value)

    def test_known_dimensions_required(self):
        self.invalid(expected_size_cm=None)

    def test_typed_flags(self):
        self.invalid(replace_existing="false")

    def test_explicit_overrides_preserved(self):
        r = module.validate_recipe(dict(self.recipe, materials={"0": "/Game/Materials/M.M"},
                                       collision="none", scale_multiplier=2, save=True))
        self.assertTrue(r["save"])
        self.assertEqual(r["scale_multiplier"], 2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
