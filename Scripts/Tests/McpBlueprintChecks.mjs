// Copyright Natali Caggiano. MIT license; real MCP Blueprint text integration.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
export async function run({ call, check, assert, projectRoot, reportRoot }) {
  const name = 'BP_Mcp' + Date.now();
  const object = '/Game/McpVerification/' + name + '.' + name;
  const file = path.join(projectRoot, 'Content/McpVerification', name + '.uasset');
  const sidecar = file + '.json';
  const read = () => JSON.parse(fs.readFileSync(sidecar, 'utf8'));
  const tool = async (domain, operation, params) => {
    const r = await call('ue', { domain, operation, params });
    assert(!r.error, r.text); return r.data;
  };
  let before;
  await check('Creating a Blueprint automatically exports unsaved source', async () => {
    await tool('blueprint', 'create', { package_path: '/Game/McpVerification', blueprint_name: name, parent_class: '/Script/Engine.Actor' });
    const s = read();
    assert(s.object_path === object && s.snapshot_state === 'unsaved' && s.asset.hash === null, JSON.stringify(s));
    assert(Array.isArray(s.graphs) && Array.isArray(s.variables), 'Source graphs/variables missing');
    before = fs.readFileSync(sidecar, 'utf8');
    fs.writeFileSync(path.join(reportRoot, 'blueprint-before.json'), before);
    return { object, sidecar, state: s.snapshot_state };
  });
  await check('MCP variable edit updates adjacent text without saving the binary', async () => {
    await tool('blueprint', 'add_variable', { blueprint_path: object, variable_name: 'FixtureCount', variable_type: 'int32' });
    const s = read();
    assert(s.variables.some(v => v.name === 'FixtureCount') && !fs.existsSync(file), 'Automatic text export or unsaved state is wrong');
    assert(fs.readFileSync(sidecar, 'utf8') !== before, 'No readable source difference');
    fs.writeFileSync(path.join(reportRoot, 'blueprint-after.json'), fs.readFileSync(sidecar));
    return { variable: 'FixtureCount', binary_saved: false };
  });
  await check('MCP can read a newly edited Blueprint before its first binary save', async () => {
    const r = await call('blueprint_text', { operation: 'read', asset_path: object, detail: 'complet' });
    assert(!r.error && r.data.matches_binary === false && r.data.saved_snapshot === false &&
      r.data.snapshot.snapshot_state === 'unsaved' && r.data.snapshot.variables.some(v => v.name === 'FixtureCount'), r.text);
    // Default short form (lot 14): summary with the same variable, much smaller.
    const c = await call('blueprint_text', { operation: 'read', asset_path: object });
    assert(!c.error && c.data.detail === 'court' && c.data.snapshot_state === 'unsaved' &&
      c.data.summary.variables.some(v => v.startsWith('FixtureCount')) && c.text.length < r.text.length / 4, c.text);
    return { state: r.data.snapshot.snapshot_state, matches_binary: r.data.matches_binary, chars_complet: r.text.length, chars_court: c.text.length };
  });
  await check('Explicit asset save binds text to the actual binary hash', async () => {
    await tool('asset', 'save_asset', { asset_path: object });
    const s = read();
    const hash = crypto.createHash('sha1').update(fs.readFileSync(file)).digest('hex');
    assert(s.snapshot_state === 'saved' && s.asset.hash === hash, 'Text is not bound to saved binary');
    return { file, sidecar, hash };
  });
  await check('MCP can read the saved Blueprint source', async () => {
    const r = await call('blueprint_text', { operation: 'read', asset_path: object, detail: 'complet' });
    assert(!r.error && r.data.matches_binary && r.data.saved_snapshot &&
      r.data.snapshot.variables.some(v => v.name === 'FixtureCount'), r.text);
    return { matches_binary: r.data.matches_binary, saved_snapshot: r.data.saved_snapshot };
  });
  await check('Repeated exports are byte-identical', async () => {
    const initial = fs.readFileSync(sidecar, 'utf8');
    const r = await call('blueprint_text', { operation: 'export', asset_path: object });
    assert(!r.error && fs.readFileSync(sidecar, 'utf8') === initial, r.text);
    return { bytes: Buffer.byteLength(initial) };
  });
  await check('Fresh manifest includes the newly saved Blueprint', async () => {
    const r = await call('blueprint_text', { operation: 'export_all' });
    assert(!r.error && r.data.blueprints.includes('Content/McpVerification/' + name + '.uasset'), r.text);
    assert(r.data.schema_version === 2 && r.data.maps.includes('Content/Maps/Reference.umap') &&
      r.data.assets.includes('Content/McpVerification/' + name + '.uasset'), 'Full inventory/map pairing missing');
    return r.data;
  });
  await check('Failed MCP batch keeps structured rollback details and the saved source', async () => {
    const initial = fs.readFileSync(sidecar, 'utf8');
    const r = await call('ue', { domain: 'blueprint', operation: 'add_nodes', params: {
      blueprint_path: object, nodes: [{ type: 'Branch' }, { type: 'Branch' }],
      connections: [{ from_node: 0, to_node: 1, from_pin: 'MissingPin', to_pin: 'execute' }]
    } });
    assert(r.error && /"rollback"/.test(r.text) && /"restored":\s*true/.test(r.text), r.text);
    assert(fs.readFileSync(sidecar, 'utf8') === initial, 'Failed edit changed the saved readable snapshot');
    return { error: r.text, source_unchanged: true };
  });
}
