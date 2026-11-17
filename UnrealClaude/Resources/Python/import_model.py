# Copyright Natali Caggiano. MIT license; fork additions.
# @Description: Import one static GLB/FBX mesh using a validated recipe and verify the result.
# Run inside a full UE 5.7.4 editor (editor subsystems are required). Pure validation
# is also usable outside Unreal and never imports the unreal module implicitly.
import json
import math
import pathlib
import re


def validate_recipe(recipe):
    if not isinstance(recipe, dict):
        raise ValueError("Recipe must be an object")
    allowed = {"source", "destination", "scale_multiplier", "lod_percentages",
               "collision", "materials", "expected_size_cm", "size_tolerance_cm",
               "replace_existing", "save"}
    if set(recipe) - allowed:
        raise ValueError("Unknown recipe fields: " + ", ".join(sorted(set(recipe) - allowed)))
    source = pathlib.Path(recipe.get("source", ""))
    if not source.is_absolute() or source.suffix.lower() not in {".glb", ".fbx"} or not source.is_file():
        raise ValueError("source must be an existing absolute GLB/FBX file")
    destination = recipe.get("destination", "")
    if not re.fullmatch(r"/Game/(?:[A-Za-z0-9_]+/)*[A-Za-z0-9_]+", destination):
        raise ValueError("destination must be a literal /Game folder; use a dedicated folder per source")
    def number(value, low, high, name):
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value) or not low <= value <= high:
            raise ValueError(name + " is not a finite number in the supported range")
        return float(value)
    scale = number(recipe.get("scale_multiplier", 1), .0001, 10000, "scale_multiplier")
    lods = recipe.get("lod_percentages", [1, .5, .25])
    if not isinstance(lods, list) or not 1 <= len(lods) <= 8:
        raise ValueError("lod_percentages must contain 1..8 ratios")
    lods = [number(v, .001, 1, "LOD ratio") for v in lods]
    if lods[0] != 1 or any(a <= b for a, b in zip(lods, lods[1:])):
        raise ValueError("LOD ratios must start at 1 and strictly decrease")
    collision = recipe.get("collision", "box")
    if collision not in {"none", "box", "sphere", "capsule"}:
        raise ValueError("collision must be none, box, sphere or capsule")
    size = recipe.get("expected_size_cm")
    if not isinstance(size, list) or len(size) != 3:
        raise ValueError("expected_size_cm requires three dimensions after import and scaling")
    size = [number(v, 0, 1e9, "dimension") for v in size]
    tolerance = number(recipe.get("size_tolerance_cm", .5), .00001, 1000, "size_tolerance_cm")
    materials = recipe.get("materials", {})
    if not isinstance(materials, dict) or any(not re.fullmatch(r"\d+", str(k)) or not isinstance(v, str) or not re.fullmatch(r"/Game/[A-Za-z0-9_/]+(?:\.[A-Za-z0-9_]+)?", v) for k, v in materials.items()):
        raise ValueError("materials must map numeric slots to /Game material object paths")
    for key in ("save", "replace_existing"):
        if key in recipe and not isinstance(recipe[key], bool):
            raise ValueError(key + " must be a boolean")
    return dict(source=str(source), destination=destination, scale_multiplier=scale,
                lod_percentages=lods, collision=collision, materials=materials,
                expected_size_cm=size, size_tolerance_cm=tolerance,
                replace_existing=recipe.get("replace_existing", False), save=recipe.get("save", False))


def run_recipe(recipe):
    r = validate_recipe(recipe)
    import unreal
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if not assets or not meshes:
        raise RuntimeError("Editor asset/static-mesh subsystems unavailable")
    before = set(assets.list_assets(r["destination"], recursive=True, include_folder=False))
    if before and not r["replace_existing"]:
        raise RuntimeError("Destination contains assets. Explicit replace_existing approval is required; no suffix duplicates are imported.")
    task = unreal.AssetImportTask()
    for key, value in dict(filename=r["source"], destination_path=r["destination"],
                           automated=True, replace_existing=r["replace_existing"],
                           replace_existing_settings=True, save=False, async_=False).items():
        task.set_editor_property(key, value)
    # No FBX options are passed to Interchange: unsupported/ignored naming and
    # factory options are not presented as successful settings.
    # Observed in UE 5.7.4: build_scale3d set after an Interchange import is stored
    # but changes neither geometry nor bounds, and rebuilding from an edited mesh
    # description left reduced LODs empty and crashed the editor on exit. Scale is
    # therefore applied at import time through the engine's default Interchange assets
    # pipelines, changed in memory only and restored. The pipeline used per format
    # differs by engine (BaseEngine.ini): FBX uses DefaultAssetsPipeline in 5.7.4 but
    # DefaultFBXOBJAssetsPipeline in 5.8.4; glTF uses DefaultGLTFAssetsPipeline in both.
    # Every existing default assets pipeline is set, so no engine-specific name is
    # assumed; the measured size below still decides success.
    scale = r["scale_multiplier"]
    pipelines = []
    if scale != 1:
        for name in ("DefaultAssetsPipeline", "DefaultGLTFAssetsPipeline", "DefaultFBXOBJAssetsPipeline"):
            path = "/Interchange/Pipelines/{0}.{0}".format(name)
            if not assets.does_asset_exist(path):
                continue
            pipeline = unreal.load_asset(path)
            if pipeline is not None:
                pipelines.append((pipeline, pipeline.get_editor_property("import_offset_uniform_scale")))
        if not pipelines:
            raise RuntimeError("No default Interchange assets pipeline found for import scaling")
    started = False
    try:
        started = True
        for pipeline, _ in pipelines:
            pipeline.set_editor_property("import_offset_uniform_scale", scale)
        try:
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        finally:
            for pipeline, previous_scale in pipelines:
                pipeline.set_editor_property("import_offset_uniform_scale", previous_scale)
                if pipeline.get_editor_property("import_offset_uniform_scale") != previous_scale:
                    raise RuntimeError("Could not restore the default pipeline scale: " + pipeline.get_path_name())
        paths = list(task.get_editor_property("imported_object_paths"))
        imported = list(task.get_objects())
        candidates = [obj for obj in imported if isinstance(obj, unreal.StaticMesh)]
        if len(candidates) != 1:
            raise RuntimeError("This recipe supports exactly one static mesh; imported paths: " + repr(paths))
        mesh = candidates[0]
        source_triangles = mesh.get_static_mesh_description(0).get_triangle_count()
        reductions = []
        for ratio in r["lod_percentages"]:
            setting = unreal.StaticMeshReductionSettings()
            setting.set_editor_property("percent_triangles", ratio)
            reductions.append(setting)
        options = unreal.StaticMeshReductionOptions()
        options.set_editor_property("auto_compute_lod_screen_size", True)
        options.set_editor_property("reduction_settings", reductions)
        meshes.set_lods(mesh, options)
        count = meshes.get_lod_count(mesh)
        if count != len(reductions):
            raise RuntimeError("Requested LOD count was not produced")
        for slot, path in r["materials"].items():
            index = int(slot)
            if index >= meshes.get_number_materials(mesh):
                raise RuntimeError("Material slot does not exist: " + slot)
            material = assets.load_asset(path)
            if not isinstance(material, unreal.MaterialInterface):
                raise RuntimeError("Material path is missing or has an incompatible class: " + path)
            mesh.set_material(index, material)
            if mesh.get_material(index) != material:
                raise RuntimeError("Material assignment did not persist")
        if not meshes.remove_collisions(mesh):
            raise RuntimeError("Failed to clear previous collisions")
        if r["collision"] != "none":
            shape = {"box": unreal.ScriptCollisionShapeType.BOX,
                     "sphere": unreal.ScriptCollisionShapeType.SPHERE,
                     "capsule": unreal.ScriptCollisionShapeType.CAPSULE}[r["collision"]]
            if meshes.add_simple_collisions(mesh, shape) < 0:
                raise RuntimeError("Collision creation failed")
        collision_count = meshes.get_simple_collision_count(mesh)
        if (r["collision"] == "none" and collision_count != 0) or (r["collision"] != "none" and collision_count < 1):
            raise RuntimeError("Collision verification failed")
        extent = mesh.get_bounds().box_extent
        measured = [extent.x * 2, extent.y * 2, extent.z * 2]
        if any(abs(a-b) > r["size_tolerance_cm"] for a, b in zip(measured, r["expected_size_cm"])):
            raise RuntimeError("Imported size in centimeters differs: " + repr(measured))
        triangles = [mesh.get_num_triangles(i) for i in range(count)]
        if any(t <= 0 for t in triangles) or any(b > a for a, b in zip(triangles, triangles[1:])):
            raise RuntimeError("LOD triangle counts are empty or increasing: " + repr(triangles))
        after = set(assets.list_assets(r["destination"], recursive=True, include_folder=False))
        if before and after != before:
            raise RuntimeError("Reimport changed the destination asset inventory; duplicate/extra assets need review")
        if r["save"]:
            for obj in imported:
                if obj and not assets.save_loaded_asset(obj, only_if_is_dirty=False):
                    raise RuntimeError("Asset save failed: " + obj.get_path_name())
        try:
            nanite = bool(mesh.get_editor_property("nanite_settings").get_editor_property("enabled"))
        except Exception:  # property layout is engine-version specific; report unknown
            nanite = None
        result = dict(passed=True, mesh=mesh.get_path_name(), imported_paths=paths,
                      dimensions_cm=measured, lod_count=count, triangles=triangles,
                      source_triangles=source_triangles, nanite_enabled=nanite,
                      collision_count=collision_count, saved=r["save"], recipe=r)
        print("UNREALCLAUDE_IMPORT_RESULT=" + json.dumps(result, sort_keys=True))
        return result
    except Exception as error:
        print("UNREALCLAUDE_IMPORT_RESULT=" + json.dumps(dict(passed=False, partial_modification=started, message=str(error)), sort_keys=True))
        raise
