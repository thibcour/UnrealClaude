// Copyright Natali Caggiano. MIT license; scripted MCP session (measures every call).
// Usage: node Mcp-Session.mjs <bridge-dir> <steps.json> <report.json>
// steps.json: [{ "name": "...", "tool": "unreal_x", "args": {...}, "poll": true, "expect_error": false }]
// "poll": follow a { request_id } receipt with operation:"status" until completed.
// "{{name.path}}" in string args is replaced by a value from an earlier step's JSON.
// "expect_contains": text(s) the final response must contain; "expect_json": {"a.b": value}.
// Every response is checked for broken text: U+FFFD or UTF-8 read as Latin-1 ("Ã©").
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { spawn } from 'node:child_process';

const [bridge, stepsFile, reportFile] = process.argv.slice(2);
const sdk = p => pathToFileURL(path.join(bridge, 'node_modules/@modelcontextprotocol/sdk/dist/esm', p));
const { Client } = await import(sdk('client/index.js'));
const { ReadBuffer, serializeMessage } = await import(sdk('shared/stdio.js'));

class Stdio {
  buffer = new ReadBuffer(); stderr = '';
  async start() {
    this.child = spawn(process.execPath, [path.join(bridge, 'index.js')], { cwd: bridge, windowsHide: true, stdio: ['pipe', 'pipe', 'pipe'],
      env: { ...process.env, UNREAL_MCP_URL: 'http://127.0.0.1:3000', INJECT_CONTEXT: 'false' } });
    this.child.stdout.on('data', d => { try { this.buffer.append(d); let m; while ((m = this.buffer.readMessage()) !== null) this.onmessage?.(m); } catch (e) { this.onerror?.(e); } });
    this.child.stderr.on('data', d => { this.stderr = (this.stderr + d.toString()).slice(-32768); });
    this.child.on('close', () => this.onclose?.());
    await new Promise((res, rej) => { this.child.once('spawn', res); this.child.once('error', rej); });
  }
  async send(m) { await new Promise((res, rej) => this.child.stdin.write(serializeMessage(m), e => e ? rej(e) : res())); }
  async close() { if (this.child?.exitCode !== null) return; this.child.stdin.end(); const t = setTimeout(() => this.child.kill(), 3000); await new Promise(r => this.child.once('close', r)); clearTimeout(t); }
}

const steps = JSON.parse(fs.readFileSync(stepsFile, 'utf8'));
const memory = {};
const lookup = (expr) => expr.split('.').reduce((o, k) => (o == null ? undefined : o[k]), memory);
const fill = v => typeof v === 'string' ? v.replace(/\{\{([^}]+)\}\}/g, (_, e) => { const r = lookup(e.trim()); return r === undefined ? '' : String(r); })
  : Array.isArray(v) ? v.map(fill) : (v && typeof v === 'object') ? Object.fromEntries(Object.entries(v).map(([k, x]) => [k, fill(x)])) : v;
const parse = text => { const part = text.split('\n\n').find(p => p.trim().startsWith('{')); try { return part ? JSON.parse(part) : null; } catch { return null; } };

const transport = new Stdio();
const client = new Client({ name: 'UnrealClaude-session', version: '0.1.0' }, { capabilities: {} });
const report = { started_utc: new Date().toISOString(), node: process.version, calls: [] };
const t0 = Date.now();
await client.connect(transport);
report.connect_ms = Date.now() - t0;
for (const step of steps) {
  const entry = { name: step.name, tool: step.tool };
  const started = performance.now(); let calls = 0;
  try {
    if (step.tool === '#edit_file') {
      // Test harness only: replace one exact text in a file (e.g. insert then remove a deliberate C++ error).
      const a = fill(step.args); const text = fs.readFileSync(a.path, 'utf8'); calls = 0;
      if (!text.includes(a.find)) throw new Error('#edit_file: text not found in ' + a.path);
      fs.writeFileSync(a.path, text.replace(a.find, a.replace));
      const line = text.slice(0, text.indexOf(a.find)).split(String.fromCharCode(10)).length;
      entry.ok = true; entry.response_chars = 0; entry.data = { path: a.path, line }; memory[step.name] = entry.data;
    } else if (step.tool === '#copy_file') {
      // Test harness only (lot 16): copy a fixture file (binary safe).
      const a = fill(step.args); fs.mkdirSync(path.dirname(a.to), { recursive: true }); fs.copyFileSync(a.from, a.to); calls = 0;
      entry.ok = true; entry.response_chars = 0; entry.data = { from: a.from, to: a.to }; memory[step.name] = entry.data;
    } else if (step.tool === '#write_file') {
      // Test harness only (lot 16): write a test input file (e.g. a CSV with a deliberate bad value).
      const a = fill(step.args); fs.mkdirSync(path.dirname(a.path), { recursive: true }); fs.writeFileSync(a.path, a.text); calls = 0;
      entry.ok = true; entry.response_chars = 0; entry.data = { path: a.path, bytes: Buffer.byteLength(a.text) }; memory[step.name] = entry.data;
    } else if (step.tool === '#pixels') {
      // Object visible where expected: same framing with and without it (Check-CapturePixels.mjs).
      const { compare } = await import(new URL('./Check-CapturePixels.mjs', import.meta.url));
      const a = fill(step.args); const r = compare(a.with, a.without); calls = 0;
      for (const [k, f] of Object.entries({ 'avec.png': a.with, 'sans.png': a.without })) fs.copyFileSync(f, path.join(path.dirname(reportFile), step.name + '-' + k));
      entry.ok = r.visible === (step.expect_visible ?? true); entry.data = r; entry.response_chars = 0; memory[step.name] = r;
    } else if (step.tool === '#raw_tools') {
      // Unreal's own tool list (before the bridge compacts it), saved for analysis.
      const res = await fetch('http://127.0.0.1:3000/mcp/tools'); const text = await res.text(); calls = 1;
      fs.writeFileSync(path.join(path.dirname(reportFile), 'unreal-tools.json'), text);
      entry.response_chars = text.length; entry.ok = res.ok;
    } else if (step.tool === '#list_tools') {
      const list = await client.listTools(); calls = 1;
      const text = JSON.stringify(list.tools);
      entry.response_chars = text.length; entry.ok = true; entry.tool_count = list.tools.length;
      entry.per_tool_chars = Object.fromEntries(list.tools.map(t => [t.name, JSON.stringify(t).length]));
      memory[step.name] = { tools: list.tools.map(t => t.name) };
      fs.writeFileSync(path.join(path.dirname(reportFile), 'mcp-tools-list.json'), JSON.stringify(list.tools, null, 1));
    } else {
      // UC_VIA_CALL_TOOL=1 (lot 16): every call goes through the search-mode meta-tool unreal_call_tool.
      const call = async args => { calls++; const r = await client.callTool(process.env.UC_VIA_CALL_TOOL === '1' ? { name: 'unreal_call_tool', arguments: { name: step.tool, arguments: args } } : { name: step.tool, arguments: args }, undefined, { timeout: 180000 });
        const text = r.content.filter(c => c.type === 'text').map(c => c.text).join('\n'); return { error: !!r.isError, text, data: parse(text) }; };
      let r = await call(fill(step.args || {}));
      let chars = r.text.length;
      if (step.poll && !r.error && r.data?.request_id && !r.data.completed) {
        const id = r.data.request_id; const until = Date.now() + (step.timeout_ms || 120000);
        while (!r.data?.completed && Date.now() < until) { await new Promise(s => setTimeout(s, 100)); r = await call({ operation: 'status', request_id: id }); chars += r.text.length; if (r.error) break; }
      }
      // allow_error (lot 16): an error reply is accepted; the expectations below still apply.
      entry.ok = step.allow_error ? true : step.expect_error ? r.error : (!r.error && (r.data?.passed !== false));
      const wanted = [].concat(step.expect_contains || []).map(fill);
      entry.missing = wanted.filter(w => !r.text.includes(w));
      const mismatched = Object.entries(step.expect_json || {}).filter(([k, v]) => {
        const got = k.split('.').reduce((o, x) => (o == null ? undefined : o[x]), r.data);
        return JSON.stringify(got) !== JSON.stringify(fill(v)); });
      entry.mismatched = mismatched.map(([k, v]) => ({ path: k, expected: v,
        got: k.split('.').reduce((o, x) => (o == null ? undefined : o[x]), r.data) }));
      entry.replacement_chars = (r.text.match(/\uFFFD/g) || []).length;
      entry.mojibake = (r.text.match(/\u00C3[\u0080-\u00BF]|\u00E2\u20AC/g) || []).length;
      if (entry.missing.length || entry.mismatched.length || entry.replacement_chars || entry.mojibake) entry.ok = false;
      entry.error = r.error; entry.response_chars = chars; entry.calls = calls;
      entry.text_head = r.text.slice(0, 600);
      memory[step.name] = r.data ?? { text: r.text };
      if (step.keep) entry.data = r.data;
    }
  } catch (e) { entry.ok = false; entry.exception = String(e?.message || e); }
  entry.duration_ms = Math.round(performance.now() - started);
  report.calls.push(entry);
  console.log(`${entry.ok ? 'OK  ' : 'FAIL'} ${String(entry.duration_ms).padStart(6)} ms ${String(entry.response_chars ?? 0).padStart(7)} car. ${step.name}`);
}
await client.close().catch(() => {});
report.bridge_stderr_tail = transport.stderr.slice(-3000);
report.total_ms = Date.now() - t0;
fs.writeFileSync(reportFile, JSON.stringify(report, null, 2));
process.exitCode = report.calls.every(c => c.ok) ? 0 : 1;
