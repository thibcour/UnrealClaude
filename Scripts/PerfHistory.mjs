// Copyright Natali Caggiano. MIT license; fork additions (lot 17).
// Performance history of a game scenario: one JSON line per measured run (RunGameBench result),
// compared with the last ACCEPTED line (the reference).
// Usage: node PerfHistory.mjs <bench result.json> <history.jsonl> <scenario> [--accept] [--min-noise=10]
// Prints one JSON line { verdict: "plus lent" | "plus rapide" | "stable" | "première mesure" | "mesure instable", ... };
// exit 1 when slower or unstable.
// Rule (same idea as lot 15's compare): a change counts only when it is larger than the noise,
// i.e. twice the spread between the runs of either measurement, and at least --min-noise (10 %).
// Lot 18: the code lives in the MCP bridge (game-scenario.js), shared with RunGameScenario, which
// also refuses to accept a measure from a failed pass and keeps one reference per machine.
import { pathToFileURL } from 'node:url';
import { summarize, verdict, record, MAX_SPREAD_PERCENT, DEFAULT_MIN_NOISE_PERCENT } from '../UnrealClaude/Resources/mcp-bridge/game-scenario.js';

export { summarize, verdict, record, MAX_SPREAD_PERCENT, DEFAULT_MIN_NOISE_PERCENT };

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const args = process.argv.slice(2); const accept = args.includes('--accept');
  const mn = args.find((a) => a.startsWith('--min-noise=')); const minNoise = mn ? Number(mn.slice(12)) : DEFAULT_MIN_NOISE_PERCENT;
  const [bench, history, scenario] = args.filter((a) => !a.startsWith('--'));
  if (!bench || !history || !scenario || !(minNoise > 0)) { console.error('Usage: node PerfHistory.mjs <bench result.json> <history.jsonl> <scenario> [--accept] [--min-noise=10]'); process.exit(2); }
  try { const r = record(bench, history, scenario, accept, '', minNoise); console.log(JSON.stringify(r)); process.exit(r.verdict === 'plus lent' || r.verdict === 'mesure instable' ? 1 : 0); }
  catch (e) { console.log(JSON.stringify({ verdict: 'erreur', reason: String(e.message || e) })); process.exit(2); }
}
