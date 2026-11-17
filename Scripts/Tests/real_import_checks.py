# Copyright Natali Caggiano. MIT license; real importer checks (fixture project only).
"""Run inside a full editor (the recipe needs editor subsystems, absent in the
pythonscript commandlet): UnrealEditor-Cmd <UCVerificationGame.uproject>
-ExecutePythonScript=<this file> -RenderOffScreen, with UC_IMPORT_QUIT=1.
This is an explicitly launched CI recipe run; it does not validate the
interactive MCP permission dialog.

Environment: UC_IMPORT_MODULE (plugin Resources/Python/import_model.py),
UC_IMPORT_FIXTURES (folder with box.glb/box.fbx), UC_IMPORT_REPORT (new JSON file).
"""
import importlib.util
import json
import os
import pathlib
import time
import traceback

import sys

import unreal

# Do not leave __pycache__ inside the plugin's Resources/Python (packaged by BuildPlugin).
sys.dont_write_bytecode = True
spec =importlib.util.spec_from_file_location("uc_import_model", os.environ["UC_IMPORT_MODULE"])
recipe_module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(recipe_module)
fixtures = pathlib.Path(os.environ["UC_IMPORT_FIXTURES"])
report_path = pathlib.Path(os.environ["UC_IMPORT_REPORT"])
if report_path.exists():
    raise RuntimeError("Report must be new")
if not unreal.Paths.get_project_file_path().endswith("UCVerificationGame.uproject"):
    raise RuntimeError("Fixture project only")

root = "/Game/ImportVerification/R" + time.strftime("%Y%m%d%H%M%S")
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
material = "/Game/Fixture/M_FixtureBase.M_FixtureBase"
results = dict(schema_version=1, root=root, engine=unreal.SystemLibrary.get_engine_version(), tests=[])


def inventory(folder):
    return sorted(assets.list_assets(folder, recursive=True, include_folder=False))


def files_on_disk(folder):
    content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
    base = content / folder[len("/Game/"):]
    return sorted(str(p.relative_to(content)).replace("\\", "/") for p in base.rglob("*.uasset")) if base.exists() else []


def check(name, fn):
    entry = dict(name=name)
    try:
        entry["evidence"] = fn()
        entry["passed"] = True
    except Exception as error:  # noqa: BLE001 - every failure is recorded, then the run continues
        entry["passed"] = False
        entry["message"] = str(error)
        entry["trace"] = traceback.format_exc()[-2000:]
    results["tests"].append(entry)
    unreal.log("[test] {} : {}".format(name, "true" if entry["passed"] else "false"))


def recipe(source, folder, **extra):
    r = dict(source=str(fixtures / source), destination=folder, expected_size_cm=[100, 200, 50],
             lod_percentages=[1, 0.5, 0.25], collision="box", save=True)
    r.update(extra)
    return r


def expect_failure(r, pattern):
    try:
        recipe_module.run_recipe(r)
    except Exception as error:  # noqa: BLE001
        if pattern not in str(error):
            raise RuntimeError("Unexpected failure: " + str(error))
        return str(error)
    raise RuntimeError("Recipe unexpectedly succeeded")


glb, fbx = root + "/Glb", root + "/Fbx"
first = {}


def glb_import():
    r = recipe_module.run_recipe(recipe("box.glb", glb))
    first["glb"] = r
    r["inventory"] = inventory(glb)
    r["files"] = files_on_disk(glb)
    if r["lod_count"] != 3 or r["collision_count"] < 1 or not r["files"] or r["source_triangles"] != 768:
        raise RuntimeError("LOD/collision/saved file check failed")
    return r


def glb_reimport():
    before_inv, before_files = inventory(glb), files_on_disk(glb)
    r = recipe_module.run_recipe(recipe("box.glb", glb, replace_existing=True))
    after_inv, after_files = inventory(glb), files_on_disk(glb)
    if after_inv != before_inv or after_files != before_files or r["mesh"] != first["glb"]["mesh"]:
        raise RuntimeError("Reimport produced duplicates or a different mesh")
    r.update(inventory=after_inv, files=after_files)
    return r


def glb_refuses_existing():
    return dict(message=expect_failure(recipe("box.glb", glb), "replace_existing"), inventory=inventory(glb))


def fbx_import():
    r = recipe_module.run_recipe(recipe("box.fbx", fbx, collision="sphere", materials={"0": material}))
    mesh = unreal.load_asset(r["mesh"])
    assigned = mesh.get_material(0).get_path_name()
    if assigned != material or r["source_triangles"] != 768:
        raise RuntimeError("Material override not persisted or source triangles differ: " + assigned)
    r.update(material_slot0=assigned, inventory=inventory(fbx), files=files_on_disk(fbx))
    return r


def fbx_scaled():
    return recipe_module.run_recipe(recipe("box.fbx", root + "/FbxScaled", scale_multiplier=2, expected_size_cm=[200, 400, 100]))


def glb_scaled():
    r = recipe_module.run_recipe(recipe("box.glb", root + "/GlbScaled", scale_multiplier=0.5, expected_size_cm=[50, 100, 25]))
    # The next plain import must not inherit the temporary pipeline scale.
    plain = recipe_module.run_recipe(recipe("box.glb", root + "/GlbAfterScale"))
    return dict(scaled=r, plain_after=plain)


def wrong_size_detected():
    folder = root + "/WrongSize"
    message = expect_failure(recipe("box.fbx", folder, expected_size_cm=[100, 100, 100], save=False), "differs")
    return dict(message=message, inventory_after_failure=inventory(folder), files_after_failure=files_on_disk(folder))


check("GLB imports with known size, 3 LODs, box collision and save", glb_import)
check("GLB reimport replaces in place without duplicate assets", glb_reimport)
check("Second import without replace_existing is refused", glb_refuses_existing)
check("FBX imports with known size, sphere collision and material override", fbx_import)
check("FBX build scale multiplier doubles the measured size", fbx_scaled)
check("GLB scale 0.5 applies and is not inherited by the next import", glb_scaled)
check("Wrong expected size is reported as a failure", wrong_size_detected)
results["passed"] = sum(t["passed"] for t in results["tests"])
results["failed"] = sum(not t["passed"] for t in results["tests"])
results["status"] = "passed" if results["failed"] == 0 else "failed"
report_path.parent.mkdir(parents=True, exist_ok=True)
report_path.write_text(json.dumps(results, indent=2, sort_keys=True), encoding="utf-8")
unreal.log("UC_IMPORT_CHECKS={} passed={} failed={}".format(results["status"], results["passed"], results["failed"]))
if os.environ.get("UC_IMPORT_QUIT") == "1":
    unreal.SystemLibrary.quit_editor()
