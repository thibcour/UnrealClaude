// Copyright Natali Caggiano. MIT license; real editor integration test.
// Requires the disposable editor started by TestMcpEditor.ps1. No scripts run.
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { spawn } from 'node:child_process';

const [bridge, reportFile, suite = 'Play', projectPath, engineRoot] = process.argv.slice(2);
if (!bridge || !reportFile) throw new Error('bridge directory and report path required');
const { Client } = await import(pathToFileURL(path.join(bridge, 'node_modules/@modelcontextprotocol/sdk/dist/esm/client/index.js')));
const { ReadBuffer, serializeMessage } = await import(pathToFileURL(path.join(bridge, 'node_modules/@modelcontextprotocol/sdk/dist/esm/shared/stdio.js')));

// Same public MCP transport contract as the SDK's stdio client. Explicitly hide
// the Node child on Windows; do not alter the installed SDK's spawn policy.
class HiddenStdio {
  buffer = new ReadBuffer();
  stderr = '';
  async start() {
    this.child = spawn(process.execPath, [path.join(bridge, 'index.js')], {
      cwd: bridge, windowsHide: true, shell: false, stdio: ['pipe', 'pipe', 'pipe'],
      env: { ...process.env, UNREAL_MCP_URL: 'http://127.0.0.1:3000',
        MCP_POLL_INTERVAL_MS: '100', MCP_REQUEST_TIMEOUT_MS: '15000',
        MCP_ASYNC_TIMEOUT_MS: '30000', INJECT_CONTEXT: 'false' }
    });
    this.child.stdout.on('data', data => {
      try {
        this.buffer.append(data);
        let message;
        while ((message = this.buffer.readMessage()) !== null) this.onmessage?.(message);
      } catch (error) { this.onerror?.(error); }
    });
    this.child.stderr.on('data', data => { this.stderr = (this.stderr + data.toString()).slice(-65536); });
    this.child.on('error', error => this.onerror?.(error));
    this.child.on('close', () => this.onclose?.());
    await new Promise((resolve, reject) => { this.child.once('spawn', resolve); this.child.once('error', reject); });
  }
  async send(message) {
    await new Promise((resolve, reject) => this.child.stdin.write(serializeMessage(message), error => error ? reject(error) : resolve()));
  }
  async close() {
    if (!this.child || this.child.exitCode !== null) return;
    this.child.stdin.end();
    const timer = setTimeout(() => this.child.kill(), 3000);
    await new Promise(resolve => this.child.once('close', resolve));
    clearTimeout(timer);
  }
}

const result = { schema_version: 1, scope: 'Real MCP stdio bridge and Unreal editor; disposable fixture only',
  started_utc: new Date().toISOString(), status: 'running', tests: [] };
const save = () => fs.writeFileSync(reportFile, JSON.stringify(result, null, 2));
const assert = (condition, message) => { if (!condition) throw new Error(message); };
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const transport = new HiddenStdio();
const client = new Client({ name: 'UnrealClaude-editor-verification', version: '0.1.0' }, { capabilities: {} });
let startedPie = false;
async function call(name, args) {
  const raw = await client.callTool({ name: 'unreal_' + name, arguments: args }, undefined, { timeout: 45000 });
  const text = raw.content.filter(c => c.type === 'text').map(c => c.text).join('\n');
  if (raw.isError) return { error: true, text };
  const json = text.split('\n\n').find(part => part.startsWith('{'));
  if (!json) throw new Error('No structured JSON result for ' + name + ': ' + text.slice(0, 500));
  return { error: false, data: JSON.parse(json), text };
}
async function job(name, params, timeoutMs = 45000) {
  let r = await call(name, params);
  assert(!r.error, r.text);
  const id = r.data.request_id;
  assert(typeof id === 'string' && id.length > 0, 'No request receipt');
  const until = Date.now() + timeoutMs;
  while (!r.data.completed && Date.now() < until) {
    await delay(150);
    r = await call(name, { operation: 'status', request_id: id });
    assert(!r.error, r.text);
  }
  assert(r.data.completed === true, 'Job did not complete: ' + JSON.stringify(r.data));
  return r.data;
}
async function check(name, fn) {
  try {
    const evidence = await fn(); result.tests.push({ name, passed: true, evidence });
    console.log('[test] ' + name + ' : true');
  } catch (error) {
    result.tests.push({ name, passed: false, message: error.message });
    console.log('[test] ' + name + ' : false - ' + error.message);
    throw error;
  } finally { save(); }
}
save();
try {
  await client.connect(transport);
  if (suite === 'Blueprint') {
    const { run } = await import('./McpBlueprintChecks.mjs');
    await run({ call, job, check, assert, delay, projectRoot: path.dirname(projectPath), reportRoot: path.dirname(reportFile) });
  } else if (suite === 'Capture') {
    const { run } = await import('./McpCaptureChecks.mjs');
    await run({ call, job, check, assert, delay, projectRoot: path.dirname(projectPath), reportRoot: path.dirname(reportFile) });
  } else if (suite === 'Diagnostics') {
    const { run } = await import('./McpDiagnosticsChecks.mjs');
    await run({ call, job, check, assert, delay, projectRoot: path.dirname(projectPath), reportRoot: path.dirname(reportFile) });
  } else if (suite === 'Refusal') {
    const { run } = await import('./McpRefusalChecks.mjs');
    await run({ call, job, check, assert, delay, projectRoot: path.dirname(projectPath), reportRoot: path.dirname(reportFile) });
  } else if (suite === 'Asset') {
    const { run } = await import('./McpAssetChecks.mjs');
    await run({ call, job, check, assert, delay, projectRoot: path.dirname(projectPath), reportRoot: path.dirname(reportFile), engineRoot });
  } else if (suite === 'Benchmark') {
    const { run } = await import('./McpBenchmarkChecks.mjs');
    await run({ call, job, check, assert, delay, projectRoot: path.dirname(projectPath), reportRoot: path.dirname(reportFile) });
  } else {
  await check('MCP discovers verification tools', async () => {
    const list = await client.listTools();
    const names = list.tools.map(t => t.name);
    for (const name of ['play_session', 'automation_run', 'read_log', 'get_cpp_diagnostics'])
      assert(names.includes('unreal_' + name), 'Tool missing: ' + name);
    return { tool_count: names.length };
  });
  await check('Editor begins outside PIE', async () => {
    const r = await call('play_session', { operation: 'status' });
    assert(!r.error && r.data.playing === false, 'Fixture unexpectedly already playing'); return r.data;
  });
  await check('MCP starts a real PIE world', async () => {
    const r = await job('play_session', { operation: 'start', timeout_seconds: 20 });
    assert(r.passed === true, JSON.stringify(r)); startedPie = true;
    const state = await call('play_session', { operation: 'status' });
    assert(!state.error && state.data.playing === true, 'No active PIE world after start'); return r;
  });
  await check('Simulation wait advances real world ticks', async () => {
    const before = await call('play_session', { operation: 'status' });
    const r = await job('play_session', { operation: 'wait', seconds: .2, frames: 3, time_mode: 'simulation', timeout_seconds: 20 });
    const after = await call('play_session', { operation: 'status' });
    assert(r.passed === true && after.data.simulation_frames >= before.data.simulation_frames + 3, 'Simulation did not advance');
    return { request: r, ticks_before: before.data.simulation_frames, ticks_after: after.data.simulation_frames };
  });
  await check('Real-time wait reaches its duration', async () => {
    const r = await job('play_session', { operation: 'wait', seconds: .2, time_mode: 'real', timeout_seconds: 10 });
    assert(r.passed === true && r.real_seconds >= .2, 'Real wait ended too early'); return r;
  });
  await check('MCP stops its PIE session', async () => {
    const r = await job('play_session', { operation: 'stop', timeout_seconds: 20 });
    assert(r.passed === true, JSON.stringify(r)); startedPie = false;
    const state = await call('play_session', { operation: 'status' });
    assert(!state.error && !state.data.playing, 'PIE remained active'); return r;
  });
  await check('Wait without PIE is rejected', async () => {
    const r = await call('play_session', { operation: 'wait', frames: 1, timeout_seconds: 5 });
    assert(r.error && /PIE/i.test(r.text), 'Invalid wait did not fail'); return { message: r.text };
  });
  await check('Log cursor returns only later entries in the same session', async () => {
    const first = await call('read_log', { limit: 1000 });
    assert(!first.error && typeof first.data.session_id === 'string', 'Missing log session');
    const next = await call('read_log', { limit: 1000, cursor: first.data.next_cursor, session_id: first.data.session_id });
    assert(!next.error && next.data.session_id === first.data.session_id, 'Log session mismatch');
    assert(next.data.entries.every(e => e.cursor > first.data.next_cursor), 'An old log entry was repeated');
    return { session_id: next.data.session_id, first_cursor: first.data.next_cursor, next_cursor: next.data.next_cursor,
      new_entries: next.data.entries.length, dropped_before_cursor: next.data.dropped_before_cursor };
  });
  await check('Automation MCP returns successful per-test results', async () => {
    const expected = ['UnrealClaude.Diagnostics.CppLog', 'UnrealClaude.Diagnostics.CrashContext'];
    const r = await job('automation_run', { operation: 'start', prefix: 'UnrealClaude.Diagnostics', expected_tests: expected, timeout_seconds: 40 });
    assert(r.passed === true && Array.isArray(r.tests) && r.tests.length === 2 && r.tests.every(t => t.passed), JSON.stringify(r)); return r;
  });
  await check('No matching Automation test is an explicit failure', async () => {
    const prefix = 'UnrealClaude.DoesNotExist' + Date.now();
    const r = await job('automation_run', { operation: 'start', prefix, expected_tests: [prefix + '.Missing'], timeout_seconds: 40 });
    assert(r.passed === false && r.completed === true, 'Empty test discovery was accepted as success'); return r;
  });
  await check('Automation preserves a real failed test and its error', async () => {
    const r = await job('automation_run', { operation: 'start', prefix: 'UCFixture.AutomationFailure',
      expected_tests: ['UCFixture.AutomationFailure'], timeout_seconds: 40 });
    assert(r.passed === false && r.tests?.length === 1 && r.tests[0].passed === false &&
      r.tests[0].errors.some(e => e.includes('UCFixture expected failure')), JSON.stringify(r));
    return r;
  });
  await check('Automation deadline cannot be reported as success', async () => {
    const r = await job('automation_run', { operation: 'start', prefix: 'UCFixture.AutomationSlow',
      expected_tests: ['UCFixture.AutomationSlow'], timeout_seconds: 8 });
    assert(r.passed === false && r.status === 'timed_out', JSON.stringify(r)); return r;
  });
  await check('Automation cancellation targets its own running request', async () => {
    let r = await call('automation_run', { operation: 'start', prefix: 'UCFixture.AutomationSlow',
      expected_tests: ['UCFixture.AutomationSlow'], timeout_seconds: 40 });
    assert(!r.error, r.text);
    const id = r.data.request_id;
    const until = Date.now() + 20000;
    while (r.data.phase !== 'running' && !r.data.completed && Date.now() < until) {
      await delay(150); r = await call('automation_run', { operation: 'status', request_id: id });
      assert(!r.error, r.text);
    }
    assert(r.data.phase === 'running' && !r.data.completed, JSON.stringify(r));
    r = await call('automation_run', { operation: 'cancel', request_id: id });
    assert(!r.error && r.data.status === 'cancelled' && r.data.completed && r.data.passed === false, JSON.stringify(r));
    return r.data;
  });
  }
  result.status = 'passed';
} catch (error) {
  result.status = 'failed'; result.message = error.message;
} finally {
  if (startedPie) {
    try { await job('play_session', { operation: 'stop', timeout_seconds: 10 }, 15000); }
    catch (error) { result.cleanup_error = error.message; }
  }
  await client.close();
  fs.writeFileSync(path.join(path.dirname(reportFile), 'bridge-stderr.log'), transport.stderr);
  result.finished_utc = new Date().toISOString();
  result.passed = result.tests.filter(t => t.passed).length;
  result.failed = result.tests.filter(t => !t.passed).length;
  save();
}
process.exitCode = result.status === 'passed' ? 0 : 1;
