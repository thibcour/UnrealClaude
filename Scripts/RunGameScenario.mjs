// Copyright Natali Caggiano. MIT license; fork additions (lot 18).
// Tests the packaged game in one command, without PowerShell (same code as the MCP bridge's
// unreal_ue {domain:"gametest", operation:"scenario"} and as RunGameScenario.ps1).
//
// Usage: node RunGameScenario.mjs --scenario <file.json> --executable <game.exe>
//          [--baseline-dir <dir>] [--history-file <file.jsonl>] [--report-root <dir>]
//          [--update-baseline] [--accept-performance] [--add-machine-baseline] [--skip-bench]
//          [--test-freeze]  (lot 19, test only: freezes the game thread to check the timeout)
//          [--timeout-seconds 240]
// Exit code: 0 passed, 1 test failed, 2 invalid scenario / executable or tool error.
// rapport.json and resume.txt are always written; the last line is GAME_SCENARIO_REPORT=<path>.
import { runScenario } from '../UnrealClaude/Resources/mcp-bridge/game-scenario.js';

const FLAGS = { '--update-baseline': 'updateBaseline', '--accept-performance': 'acceptPerformance', '--add-machine-baseline': 'addMachineBaseline', '--skip-bench': 'skipBench', '--test-freeze': 'testFreeze' };
const VALUES = { '--scenario': 'scenario', '--executable': 'executable', '--baseline-dir': 'baselineDir', '--history-file': 'historyFile', '--report-root': 'reportRoot', '--timeout-seconds': 'timeoutSeconds' };

const o = { say: (t) => console.log(t) };
const args = process.argv.slice(2);
const bad = [];
for (let i = 0; i < args.length; i++) {
  const a = args[i];
  if (FLAGS[a]) o[FLAGS[a]] = true;
  else if (VALUES[a] && i + 1 < args.length) o[VALUES[a]] = args[++i];
  else bad.push(a);
}
if (o.timeoutSeconds !== undefined) {
  o.timeoutSeconds = Number(o.timeoutSeconds);
  if (!Number.isInteger(o.timeoutSeconds) || o.timeoutSeconds < 30 || o.timeoutSeconds > 3600) bad.push('--timeout-seconds (30 à 3600)');
}
if (bad.length || !o.scenario || !o.executable) {
  console.error('Usage: node RunGameScenario.mjs --scenario <file.json> --executable <game.exe> [--baseline-dir d] [--history-file f] [--report-root d] [--update-baseline] [--accept-performance] [--add-machine-baseline] [--skip-bench] [--test-freeze] [--timeout-seconds 240]');
  if (bad.length) console.error('Option(s) invalide(s) : ' + bad.join(', '));
  // Still a report when the scenario is known, so callers always find one.
  if (o.scenario) o.invalidReason = 'options invalides : ' + (bad.length ? bad.join(', ') : '--executable manquant');
  else process.exit(2);
}
// Lot 18: Node ends by itself once nothing is left open (no process.exit, which could hang on
// Windows while the game's process handle was still closing).
try {
  const r = await runScenario(o);
  process.exitCode = bad.length ? 2 : r.exitCode;
} catch (e) {
  console.log('ERREUR : ' + (e.message || e));
  process.exitCode = 2;
}
