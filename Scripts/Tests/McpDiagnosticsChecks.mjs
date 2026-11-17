// Copyright Natali Caggiano. MIT license; real MCP diagnostics checks.
// Uses the fixture's deliberately broken Blueprint (UCFixture.CreateBrokenBlueprint)
// and the crash reports present in the fixture's Saved/Crashes. Synthetic reports
// written here are labelled as such and removed afterwards.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const sha1 = file => crypto.createHash('sha1').update(fs.readFileSync(file)).digest('hex');

export async function run({ call, check, assert, projectRoot, reportRoot }) {
  const broken = '/Game/Fixture/BP_FixtureBroken.BP_FixtureBroken';
  const brokenFile = path.join(projectRoot, 'Content/Fixture/BP_FixtureBroken.uasset');
  const crashes = path.join(projectRoot, 'Saved/Crashes');
  const stamp = Date.now();
  const diag = args => call('verification_diagnostics', args);
  const created = [];

  await check('Broken fixture Blueprint reports its compiler error and node', async () => {
    assert(fs.existsSync(brokenFile), 'Run UCFixture.CreateBrokenBlueprint once on this fixture first');
    const before = sha1(brokenFile);
    const r = await diag({ operation: 'blueprint_compile', blueprint_path: broken });
    assert(r.error, 'Broken Blueprint compiled successfully');
    const json = r.text.split('\n\n').find(p => p.trim().startsWith('{'));
    assert(json, 'No structured diagnostics in the error: ' + r.text.slice(0, 400));
    const d = JSON.parse(json.trim());
    const hit = (d.compile_messages || []).find(m => /UnrealClaudeMissingFunction/.test(m.message));
    assert(d.compiled === false && d.error_count > 0 && hit, 'Missing structured error: ' + json.slice(0, 600));
    assert(hit.severity && /error/i.test(hit.severity), 'Severity is not error');
    assert(hit.node, 'Compiler message has no node: ' + JSON.stringify(hit));
    assert(sha1(brokenFile) === before, 'Diagnostics changed the saved binary');
    fs.writeFileSync(path.join(reportRoot, 'broken-blueprint-diagnostics.json'), JSON.stringify(d, null, 2));
    return { error_count: d.error_count, warning_count: d.warning_count, message: hit.message, node: hit.node,
      object_path: hit.object_path ?? null, binary_unchanged: true };
  });

  await check('A valid Blueprint compiles through the same tool', async () => {
    const name = 'BP_DiagOk' + stamp;
    const c = await call('ue', { domain: 'blueprint', operation: 'create', params: { package_path: '/Game/McpVerification', blueprint_name: name, parent_class: '/Script/Engine.Actor' } });
    assert(!c.error, c.text);
    const r = await diag({ operation: 'blueprint_compile', blueprint_path: '/Game/McpVerification/' + name + '.' + name });
    assert(!r.error && r.data.compiled === true, r.text);
    return { blueprint: r.data.blueprint_path, status: r.data.compile_status };
  });

  await check('Unknown Blueprint and operation are explicit errors', async () => {
    const a = await diag({ operation: 'blueprint_compile', blueprint_path: '/Game/Fixture/DoesNotExist' + stamp });
    const b = await diag({ operation: 'nope' });
    assert(a.error && b.error && /Unknown diagnostics operation/.test(b.text), a.text + ' | ' + b.text);
    return { missing: a.text.slice(0, 200), unknown: b.text.slice(0, 200) };
  });

  await check('Real crash report is read without private machine fields', async () => {
    const dirs = fs.existsSync(crashes) ? fs.readdirSync(crashes).map(d => path.join(crashes, d, 'CrashContext.runtime-xml')).filter(f => fs.existsSync(f)) : [];
    assert(dirs.length > 0, 'No real crash report present in the fixture');
    const newest = dirs.sort((x, y) => fs.statSync(y).mtimeMs - fs.statSync(x).mtimeMs)[0];
    const r = await diag({ operation: 'last_crash' });
    assert(!r.error && r.data.found === true, r.text);
    assert(path.resolve(r.data.report) === path.resolve(newest), 'Not the newest report: ' + r.data.report);
    assert(Array.isArray(r.data.frames) && r.data.frames.length > 0 && r.data.frames.length <= 40, 'Frames missing or unbounded');
    // Private values are read locally only to prove they are absent from the tool output.
    const xml = fs.readFileSync(newest, 'utf8');
    const output = JSON.stringify(r.data);
    const leaked = [];
    for (const tag of ['MachineId', 'LoginId', 'EpicAccountId', 'CommandLine', 'UserActivityHint']) {
      const m = xml.match(new RegExp('<' + tag + '>([^<]{4,})</' + tag + '>'));
      if (m && output.includes(m[1].trim())) leaked.push(tag);
    }
    assert(leaked.length === 0, 'Private fields leaked: ' + leaked.join(','));
    assert(!/\.dmp/i.test(output), 'Minidump referenced in output');
    fs.writeFileSync(path.join(reportRoot, 'real-crash.json'), output);
    return { report: r.data.report, error_message: r.data.error_message.slice(0, 300), frame_count: r.data.frames.length,
      first_frames: r.data.frames.slice(0, 5), private_fields_checked: true };
  });

  try {
    await check('Labelled synthetic crash is read as the newest report', async () => {
      const dir = path.join(crashes, 'UCSynthetic-' + stamp); fs.mkdirSync(dir, { recursive: true }); created.push(dir);
      fs.writeFileSync(path.join(dir, 'CrashContext.runtime-xml'),
        '<?xml version="1.0" encoding="UTF-8"?>\n<FGenericCrashContext><RuntimeProperties>' +
        '<ErrorMessage>UCFixture SYNTHETIC crash report - not a real crash</ErrorMessage>' +
        '<CallStack>UCVerificationGame!SyntheticFrameA()\nUCVerificationGame!SyntheticFrameB()</CallStack>' +
        '<MachineId>SYNTHETICMACHINE0001</MachineId></RuntimeProperties></FGenericCrashContext>');
      const r = await diag({ operation: 'last_crash' });
      assert(!r.error && /SYNTHETIC/.test(r.data.error_message) && r.data.frames.length === 2 &&
        !JSON.stringify(r.data).includes('SYNTHETICMACHINE0001'), r.text);
      return { error_message: r.data.error_message, frames: r.data.frames };
    });
    await check('Crash context with a DTD/entity is refused', async () => {
      const dir = path.join(crashes, 'UCSyntheticDtd-' + (stamp + 1)); fs.mkdirSync(dir, { recursive: true }); created.push(dir);
      fs.writeFileSync(path.join(dir, 'CrashContext.runtime-xml'),
        '<?xml version="1.0"?>\n<!DOCTYPE x [<!ENTITY e SYSTEM "file:///C:/Windows/win.ini">]>' +
        '<FGenericCrashContext><RuntimeProperties><ErrorMessage>&e;</ErrorMessage></RuntimeProperties></FGenericCrashContext>');
      // Unreal's file timestamps have one-second precision; make this report clearly newest.
      const later = new Date(Date.now() + 5000);
      fs.utimesSync(path.join(dir, 'CrashContext.runtime-xml'), later, later);
      const r = await diag({ operation: 'last_crash' });
      assert(r.error && /DTD|entity/i.test(r.text), 'Hostile XML was not refused: ' + r.text.slice(0, 300));
      return { message: r.text.slice(0, 300) };
    });
  } finally {
    for (const dir of created) fs.rmSync(dir, { recursive: true, force: true });
  }
}
