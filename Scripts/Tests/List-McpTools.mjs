// Copyright Natali Caggiano. MIT license; end-to-end MCP check.
// Starts the "unreal" server exactly as declared in <project>/.mcp.json (command, args,
// env, working directory = project root, like Claude Code) and lists its tools.
// Usage: node List-McpTools.mjs <project-dir> <report.json>
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { spawn } from 'node:child_process';

const [projectDir, reportFile] = process.argv.slice(2);
if (!projectDir || !reportFile) throw new Error('project directory and report path required');
const config = JSON.parse(fs.readFileSync(path.join(projectDir, '.mcp.json'), 'utf8'));
const server = config.mcpServers?.unreal;
if (!server) throw new Error('.mcp.json has no "unreal" server');
const entry = server.args.find(a => a.endsWith('index.js'));
const bridgeDir = path.dirname(path.resolve(projectDir, entry));
const sdk = p => pathToFileURL(path.join(bridgeDir, 'node_modules/@modelcontextprotocol/sdk/dist/esm', p));
const { Client } = await import(sdk('client/index.js'));
const { ReadBuffer, serializeMessage } = await import(sdk('shared/stdio.js'));

class ProjectStdio {
  buffer = new ReadBuffer();
  stderr = '';
  async start() {
    this.child = spawn(server.command === 'node' ? process.execPath : server.command, server.args, {
      cwd: projectDir, windowsHide: true, shell: false, stdio: ['pipe', 'pipe', 'pipe'],
      env: { ...process.env, ...(server.env || {}) }
    });
    this.child.stdout.on('data', d => { try { this.buffer.append(d); let m; while ((m = this.buffer.readMessage()) !== null) this.onmessage?.(m); } catch (e) { this.onerror?.(e); } });
    this.child.stderr.on('data', d => { this.stderr = (this.stderr + d.toString()).slice(-32768); });
    this.child.on('error', e => this.onerror?.(e));
    this.child.on('close', () => this.onclose?.());
    await new Promise((resolve, reject) => { this.child.once('spawn', resolve); this.child.once('error', reject); });
  }
  async send(m) { await new Promise((res, rej) => this.child.stdin.write(serializeMessage(m), e => e ? rej(e) : res())); }
  async close() { if (!this.child || this.child.exitCode !== null) return; this.child.stdin.end(); const t = setTimeout(() => this.child.kill(), 3000); await new Promise(r => this.child.once('close', r)); clearTimeout(t); }
}

const result = { node: process.version, project: projectDir, server, started_utc: new Date().toISOString() };
const transport = new ProjectStdio();
const client = new Client({ name: 'UnrealClaude-end-to-end', version: '0.1.0' }, { capabilities: {} });
try {
  await client.connect(transport);
  const tools = (await client.listTools()).tools.map(t => t.name).sort();
  result.tool_count = tools.length;
  result.tools = tools;
  const required = ['unreal_play_session', 'unreal_automation_run', 'unreal_capture_board', 'unreal_benchmark_scene', 'unreal_asset_text', 'unreal_import_model'];
  result.missing_required = required.filter(n => !tools.includes(n));
  const status = await client.callTool({ name: 'unreal_status', arguments: {} }, undefined, { timeout: 30000 });
  result.status_text = status.content.filter(c => c.type === 'text').map(c => c.text).join('\n').slice(0, 1500);
  result.status_error = !!status.isError;
  result.passed = tools.length > 0 && result.missing_required.length === 0 && !result.status_error;
} catch (e) {
  result.passed = false; result.error = String(e?.message || e);
} finally {
  await client.close().catch(() => {});
  result.bridge_stderr_tail = transport.stderr.slice(-2000);
  fs.writeFileSync(reportFile, JSON.stringify(result, null, 2));
}
console.log((result.passed ? 'MCP_OK ' : 'MCP_FAIL ') + (result.tool_count ?? 0) + ' tools');
process.exitCode = result.passed ? 0 : 1;
