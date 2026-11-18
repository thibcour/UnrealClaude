// Copyright Natali Caggiano. MIT license; real MCP asset/level text integration.
// Uses only the disposable UCVerificationGame fixture: its Reference map (read,
// never re-saved) and a new material instance under /Game/McpVerification.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const sha1 = file => crypto.createHash('sha1').update(fs.readFileSync(file)).digest('hex');
const vectorOf = text => (String(text).match(/-?\d+(\.\d+)?/g) || []).map(Number);

export async function run({ call, check, assert, projectRoot, reportRoot, engineRoot }) {
  const map = '/Game/Maps/Reference.Reference';
  const mapFile = path.join(projectRoot, 'Content/Maps/Reference.umap');
  const mapSidecar = mapFile + '.json';
  const stamp = Date.now();
  const miName = 'MI_AssetText' + stamp;
  const miObject = '/Game/McpVerification/' + miName + '.' + miName;
  const miFile = path.join(projectRoot, 'Content/McpVerification', miName + '.uasset');
  const miSidecar = miFile + '.asset.json';
  // Created once by the UCFixture.CreateProjectMaterial Automation test.
  const parent = '/Game/Fixture/M_FixtureBase.M_FixtureBase';
  const parentFile = path.join(projectRoot, 'Content/Fixture/M_FixtureBase.uasset');
  const exportText = async objectPath => {
    const r = await call('asset_text', { operation: 'export', object_path: objectPath });
    assert(!r.error, r.text); return r.data;
  };
  const refused = async (args, pattern) => {
    const r = await call('asset_text', args);
    assert(r.error && pattern.test(r.text), 'Expected refusal ' + pattern + ', got: ' + (r.text || '').slice(0, 400));
    return r.text;
  };
  let level, cube, cubeComponent;

  await check('asset_text rejects an unknown operation', async () => {
    const r = await call('asset_text', { operation: 'unknown', object_path: map });
    assert(r.error && /Unknown operation/.test(r.text), r.text);
    return { message: r.text };
  });

  await check('Known level export is bound to the saved map binary', async () => {
    const before = fs.existsSync(mapSidecar) ? fs.readFileSync(mapSidecar, 'utf8') : null;
    const binaryBefore = sha1(mapFile);
    const d = await exportText(map);
    level = JSON.parse(fs.readFileSync(mapSidecar, 'utf8'));
    assert(path.resolve(d.file) === path.resolve(mapSidecar), 'Unexpected sidecar ' + d.file);
    assert(level.schema === 'unrealclaude.level' && level.schema_version === 1 && level.object_path === map, 'Level schema');
    assert(level.snapshot_state === 'saved' && level.asset.file === 'Content/Maps/Reference.umap' &&
      level.asset.hash_algorithm === 'SHA1' && level.asset.hash === binaryBefore, 'Map text not bound to current binary');
    assert(sha1(mapFile) === binaryBefore, 'Export modified the binary map');
    assert(level.world_partition === false && /World Partition/.test(level.coverage), 'Coverage/partition fields');
    fs.writeFileSync(path.join(reportRoot, 'reference-level.json'), fs.readFileSync(mapSidecar));
    return { sidecar: mapSidecar, hash: binaryBefore, previous_sidecar_matched: before === null ? null :
      JSON.parse(before).asset?.hash === binaryBefore, levels: level.levels.length };
  });

  await check('Level text lists the exact fixture cube, component and player start', async () => {
    const actors = level.levels.flatMap(l => l.actors);
    cube = actors.find(a => a.label === 'FixtureCube');
    assert(cube && cube.class === '/Script/Engine.StaticMeshActor', 'FixtureCube missing');
    cubeComponent = cube.components.find(c => c.class === '/Script/Engine.StaticMeshComponent');
    assert(cubeComponent, 'Cube StaticMeshComponent missing');
    assert(/\/Engine\/BasicShapes\/Cube\.Cube/.test(String(cubeComponent.properties.StaticMesh)), 'Cube mesh reference: ' + cubeComponent.properties.StaticMesh);
    const scale = vectorOf(JSON.stringify(cubeComponent.properties.RelativeScale3D));
    assert(scale.length >= 3 && scale[0] === 2 && scale[1] === 2 && scale[2] === 1, 'Cube scale ' + JSON.stringify(cubeComponent.properties.RelativeScale3D));
    const start = actors.find(a => a.label === 'FixturePlayerStart');
    assert(start && start.class === '/Script/Engine.PlayerStart', 'FixturePlayerStart missing (UpgradeReferenceView)');
    const sorted = actors.map(a => a.object_path);
    assert(JSON.stringify(sorted) === JSON.stringify([...sorted].sort()), 'Actors are not deterministically ordered');
    return { cube: cube.object_path, component: cubeComponent.object_path, mesh: cubeComponent.properties.StaticMesh,
      scale: cubeComponent.properties.RelativeScale3D, player_start: start.object_path, actor_count: actors.length };
  });

  await check('Loaded component properties match the level text', async () => {
    const r = await call('asset_text', { operation: 'properties', object_path: cubeComponent.object_path, detail: 'complet' });
    assert(!r.error && r.data.object_path === cubeComponent.object_path && r.data.class === cubeComponent.class, r.text);
    assert(JSON.stringify(r.data.properties.StaticMesh) === JSON.stringify(cubeComponent.properties.StaticMesh) &&
      JSON.stringify(r.data.properties.RelativeScale3D) === JSON.stringify(cubeComponent.properties.RelativeScale3D), 'Properties differ from export');
    // Default short form (lot 14): only values that differ from the class defaults.
    const c = await call('asset_text', { operation: 'properties', object_path: cubeComponent.object_path });
    assert(!c.error && JSON.stringify(c.data.properties.StaticMesh) === JSON.stringify(cubeComponent.properties.StaticMesh) &&
      c.data.properties_total === Object.keys(r.data.properties).length &&
      Object.keys(c.data.properties).length < Object.keys(r.data.properties).length && c.text.length < r.text.length, 'Short properties form');
    return { object_path: r.data.object_path, property_count: Object.keys(r.data.properties).length,
      short_count: Object.keys(c.data.properties).length, chars_complet: r.text.length, chars_court: c.text.length };
  });

  await check('Repeated level export is byte-identical', async () => {
    const initial = fs.readFileSync(mapSidecar, 'utf8');
    const stat = fs.statSync(mapSidecar).mtimeMs;
    await exportText(map);
    assert(fs.readFileSync(mapSidecar, 'utf8') === initial, 'Level export is not deterministic');
    return { bytes: Buffer.byteLength(initial), unchanged_file_not_rewritten: fs.statSync(mapSidecar).mtimeMs === stat };
  });

  await check('Project material export lists its parameter expressions', async () => {
    assert(fs.existsSync(parentFile), 'Run UCFixture.CreateProjectMaterial once on this fixture first');
    const binaryBefore = sha1(parentFile);
    const d = await exportText(parent);
    const s = JSON.parse(fs.readFileSync(parentFile + '.asset.json', 'utf8'));
    assert(path.resolve(d.file) === path.resolve(parentFile + '.asset.json') && s.class === '/Script/Engine.Material', 'Material schema/class');
    const byClass = cls => s.subobjects.filter(o => o.class === cls);
    const tint = byClass('/Script/Engine.MaterialExpressionVectorParameter').find(o => o.properties.ParameterName === 'Tint');
    const rough = byClass('/Script/Engine.MaterialExpressionScalarParameter').find(o => o.properties.ParameterName === 'Roughness');
    assert(tint && rough, 'Parameter expressions missing from subobjects');
    assert(Math.abs(Number(rough.properties.DefaultValue) - 0.35) < 1e-6, 'Roughness default ' + rough.properties.DefaultValue);
    assert(s.snapshot_state === 'saved' && s.asset.hash === binaryBefore && sha1(parentFile) === binaryBefore, 'Material text not bound or binary changed');
    fs.writeFileSync(path.join(reportRoot, 'project-material.json'), fs.readFileSync(parentFile + '.asset.json'));
    return { object: parent, subobjects: s.subobjects.length, tint: tint.properties.DefaultValue, roughness: rough.properties.DefaultValue };
  });

  await check('Project material instance exports reflected properties bound to its binary', async () => {
    const r = await call('ue', { domain: 'material', operation: 'create_material_instance',
      params: { asset_name: miName, parent_material: parent, package_path: '/Game/McpVerification',
        parameters: { scalars: { Roughness: 0.6 }, vectors: { Tint: { r: 0.1, g: 0.5, b: 0.9, a: 1 } } } } });
    assert(!r.error, r.text);
    assert(fs.existsSync(miFile), 'Material instance binary was not saved by its creation tool');
    const d = await exportText(miObject);
    const s = JSON.parse(fs.readFileSync(miSidecar, 'utf8'));
    assert(path.resolve(d.file) === path.resolve(miSidecar), 'Unexpected sidecar ' + d.file);
    assert(s.schema === 'unrealclaude.asset' && s.object_path === miObject &&
      s.class === '/Script/Engine.MaterialInstanceConstant', 'Asset schema/class');
    assert(String(s.properties.Parent).includes(parent), 'Parent reference: ' + s.properties.Parent);
    const scalars = JSON.stringify(s.properties.ScalarParameterValues);
    assert(/Roughness/.test(scalars) && /0\.6/.test(scalars), 'Scalar override missing: ' + scalars);
    assert(/Tint/.test(JSON.stringify(s.properties.VectorParameterValues)), 'Vector override missing');
    assert(s.snapshot_state === 'saved' && s.asset.hash === sha1(miFile) &&
      s.asset.file === 'Content/McpVerification/' + miName + '.uasset', 'Asset text not bound to binary');
    assert(Array.isArray(s.subobjects) && /shader code/.test(s.coverage), 'Subobjects/coverage');
    fs.writeFileSync(path.join(reportRoot, 'material-instance.json'), fs.readFileSync(miSidecar));
    return { object: miObject, sidecar: miSidecar, parent: s.properties.Parent, subobjects: s.subobjects.length };
  });

  await check('Repeated asset export is byte-identical', async () => {
    const initial = fs.readFileSync(miSidecar, 'utf8');
    await exportText(miObject);
    assert(fs.readFileSync(miSidecar, 'utf8') === initial, 'Asset export is not deterministic');
    return { bytes: Buffer.byteLength(initial) };
  });

  await check('Bad references and out-of-project content are refused without writing', async () => {
    const engineSidecar = engineRoot ? path.join(engineRoot, 'Engine/Content/BasicShapes/Cube.uasset.asset.json') : null;
    const missingSidecar = path.join(projectRoot, 'Content/McpVerification/DoesNotExist' + stamp + '.uasset.asset.json');
    const evidence = {
      missing_asset: await refused({ operation: 'export', object_path: '/Game/McpVerification/DoesNotExist' + stamp + '.DoesNotExist' + stamp }, /not found/i),
      engine_asset: await refused({ operation: 'export', object_path: '/Engine/BasicShapes/Cube.Cube' }, /outside the project/i),
      subobject: await refused({ operation: 'export', object_path: cube.object_path }, /top-level asset/i),
      relative_path: await refused({ operation: 'export', object_path: 'Reference' }, /top-level asset/i),
      unloaded_properties: await refused({ operation: 'properties', object_path: '/Game/Maps/Reference.Reference:PersistentLevel.NoSuchActor_' + stamp }, /not loaded/i),
      missing_path: await refused({ operation: 'export' }, /required/i)
    };
    assert(!fs.existsSync(missingSidecar), 'A sidecar was written for a missing asset');
    assert(!fs.existsSync(mapFile + '.asset.json'), 'A competing subobject sidecar was written next to the map');
    if (engineSidecar) assert(!fs.existsSync(engineSidecar), 'A sidecar was written into engine content');
    return evidence;
  });

  await check('export_all refreshes the manifest and the map pair', async () => {
    const r = await call('blueprint_text', { operation: 'export_all' });
    assert(!r.error && r.data.schema_version === 2 && r.data.maps.includes('Content/Maps/Reference.umap') &&
      r.data.assets.includes('Content/McpVerification/' + miName + '.uasset'), r.text);
    const s = JSON.parse(fs.readFileSync(mapSidecar, 'utf8'));
    assert(s.snapshot_state === 'saved' && s.asset.hash === sha1(mapFile), 'Map pair stale after export_all');
    const manifest = path.join(projectRoot, 'UnrealClaudeText/blueprints.json');
    fs.writeFileSync(path.join(reportRoot, 'manifest.json'), fs.readFileSync(manifest));
    return { manifest, maps: r.data.maps, asset_count: r.data.assets.length, map_hash: s.asset.hash };
  });
}
