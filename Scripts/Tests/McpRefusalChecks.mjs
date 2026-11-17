// Copyright Natali Caggiano. MIT license; real MCP refusal checks.
// The editor is started with -unattended by TestMcpEditor.ps1: no permission
// dialog can be shown, so every script-like tool must be refused with no effect.
import fs from 'node:fs';
import path from 'node:path';

export async function run({ call, check, assert, delay, projectRoot, reportRoot }) {
  const fixtures = process.env.UC_MODEL_FIXTURES;
  const stamp = Date.now();
  const marker = path.join(reportRoot, 'script-marker-' + stamp + '.txt');
  const refusedText = /denied|refused|permission|unattended/i;
  // Script tools may answer with a queued task receipt; follow it to its end.
  const outcome = async r => {
    const id = !r.error && r.data && r.data.task_id;
    if (!id) return { error: r.error, text: r.text || JSON.stringify(r.data), task: null };
    const until = Date.now() + 60000; let status = null;
    while (Date.now() < until) {
      const s = await call('task_status', { task_id: id });
      status = s.error ? s.text : s.data;
      if (s.error || !['pending', 'running', 'queued'].includes(String(s.data.status))) break;
      await delay(250);
    }
    const res = await call('task_result', { task_id: id });
    const text = (res.text || '') + ' ' + JSON.stringify(res.data || {});
    const failed = res.error || res.data?.success === false || /"status":"(failed|error)"/.test(text) || refusedText.test(text);
    return { error: failed, text, task: id, status };
  };
  const refused = o => o.error && refusedText.test(o.text);

  await check('import_model is refused unattended and imports nothing', async () => {
    assert(fixtures && fs.existsSync(path.join(fixtures, 'box.glb')), 'UC_MODEL_FIXTURES must contain box.glb');
    const folder = 'McpRefusal' + stamp;
    const r = await outcome(await call('import_model', { recipe: { source: path.join(fixtures, 'box.glb'),
      destination: '/Game/ImportVerification/' + folder, expected_size_cm: [100, 200, 50], save: true } }));
    assert(refused(r), 'Import was not refused: ' + (r.text || '').slice(0, 400));
    const disk = path.join(projectRoot, 'Content/ImportVerification', folder);
    assert(!fs.existsSync(disk), 'Destination folder was created on disk');
    const listing = await call('ue', { domain: 'asset', operation: 'list_assets', params: { directory: '/Game/ImportVerification/' + folder } });
    const assets = listing.error ? [] : JSON.stringify(listing.data);
    assert(listing.error || !/box/i.test(assets), 'An asset was imported: ' + assets);
    return { message: r.text.slice(0, 600), task: r.task, destination_on_disk: false };
  });

  await check('execute_script is refused unattended and runs nothing', async () => {
    const code = "open(r'" + marker.replace(/'/g, "\\'") + "', 'w').write('ran')";
    const r = await outcome(await call('execute_script', { script_type: 'python', script_content: code, description: 'Refusal check marker' }));
    assert(refused(r), 'Script was not refused: ' + (r.text || '').slice(0, 400));
    assert(!fs.existsSync(marker), 'Refused script still wrote its marker file');
    return { message: r.text.slice(0, 600), task: r.task, marker_written: false };
  });

  await check('run_console_command is refused unattended', async () => {
    const r = await outcome(await call('run_console_command', { command: 'stat unit' }));
    assert(refused(r), 'Console command was not refused: ' + (r.text || '').slice(0, 400));
    return { message: r.text };
  });

  await check('Python console escape is blocked before any prompt', async () => {
    const r = await outcome(await call('run_console_command', { command: "py open(r'" + marker + "','w').write('ran')" }));
    assert(r.error && !fs.existsSync(marker), 'py console escape was not blocked: ' + (r.text || '').slice(0, 400));
    return { message: r.text };
  });
}
