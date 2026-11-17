# Copyright Natali Caggiano. MIT license; fork additions.
# Execute explicitly inside a full Unreal editor's Python, after reviewing the
# recipe. The pythonscript commandlet lacks the editor subsystems the recipe needs
# (observed in UE 5.7.4). This direct entry point is a user-invoked script, not an
# MCP bypass.
import importlib.util
import json
import pathlib
import sys

resource = pathlib.Path(__file__).resolve().parents[2] / "UnrealClaude/Resources/Python/import_model.py"
spec = importlib.util.spec_from_file_location("unrealclaude_import_model", resource)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
if len(sys.argv) != 2:
    raise RuntimeError("Usage inside Unreal Python: import_model.py <absolute-recipe.json>")
with pathlib.Path(sys.argv[1]).open(encoding="utf-8-sig") as recipe_file:
    module.run_recipe(json.load(recipe_file))
