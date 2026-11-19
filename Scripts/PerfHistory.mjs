// Copyright Natali Caggiano. MIT license; fork additions (lot 17).
// Performance history of a game scenario: one JSON line per measured run (RunGameBench result),
// compared with the last ACCEPTED line (the reference).
// Usage: node PerfHistory.mjs <bench result.json> <history.jsonl> <scenario> [--accept] [--min-noise=10]
// Prints one JSON line { verdict: "plus lent" | "plus rapide" | "stable" | "première mesure" | "mesure instable", ... };
// exit 1 when slower or unstable.
// Rule (same idea as lot 15's compare): a change counts only when it is larger than the noise,
// i.e. twice the spread between the runs of either measurement, and at least --min-noise (10 %).
import fs from 'node:fs';
import { pathToFileURL } from 'node:url';

const round = (v, d = 3) => Math.round(v * 10 ** d) / 10 ** d;
/** Above this spread between runs, a measure is "instable" (lot 15 saw 0.5 to 4 % on a calm PC). */
export const MAX_SPREAD_PERCENT = 10;
/**
 * Smallest change that counts. Runs of ONE launch agree within 0.2-3 %, but two launches of the
 * same packaged game differed by 8 % on this PC (7.415 then 6.872 ms, same map): the floor
 * covers that, so only real regressions fail. Settable per scenario (tolerance.performance_percent).
 */
export const DEFAULT_MIN_NOISE_PERCENT = 10;

/** Summary of a RunGameBench result.json (packaged game). */
export function summarize(result) {
  const r = result.runtime || result;
  const fm = r.frame_ms || {};
  const medians = (r.runs || []).map((x) => x.frame_ms?.median).filter((v) => typeof v === 'number');
  const spread = medians.length > 1 ? (Math.max(...medians) - Math.min(...medians)) / (medians.reduce((a, b) => a + b, 0) / medians.length) * 100 : 0;
  return {
    map: r.map, median_ms: round(fm.median), p95_ms: round(fm.p95), p99_ms: round(fm.p99),
    run_medians_ms: medians.map((v) => round(v)), spread_percent: round(spread, 2),
    gpu_ms: round(r.gpu_ms?.median ?? NaN), game_ms: round(r.cpu_game_busy_ms?.median ?? NaN),
    limited_by: r.limited_by?.code || '', adapter: r.render_settings?.adapter || '', resolution: r.resolution_requested ? `${r.resolution_requested.width}x${r.resolution_requested.height}` : '',
    quality: r.quality?.applied?.name || r.quality?.requested || '',
  };
}

/** Verdict of a measure against a reference measure. */
export function verdict(current, reference, minNoise = DEFAULT_MIN_NOISE_PERCENT) {
  if (!reference) return { verdict: 'première mesure', delta_percent: 0, noise_percent: 0 };
  const delta = (current.median_ms - reference.median_ms) / reference.median_ms * 100;
  const noise = Math.max(minNoise, 2 * Math.max(current.spread_percent || 0, reference.spread_percent || 0));
  const v = delta > noise ? 'plus lent' : delta < -noise ? 'plus rapide' : 'stable';
  const comparable = current.resolution === reference.resolution && current.adapter === reference.adapter && (current.quality || '') === (reference.quality || '');
  return { verdict: v, delta_percent: round(delta, 2), noise_percent: round(noise, 2), reference_median_ms: reference.median_ms, comparable, ...(comparable ? {} : { warning: 'résolution, qualité ou carte graphique différente de la référence : comparaison à prendre avec prudence' }) };
}

/** Appends the measure to the history and returns the verdict. */
export function record(benchFile, historyFile, scenario, accept = false, label = '', minNoise = DEFAULT_MIN_NOISE_PERCENT) {
  const current = { utc: new Date().toISOString(), scenario, label, accepted: !!accept, bench: benchFile, ...summarize(JSON.parse(fs.readFileSync(benchFile, 'utf8'))) };
  if (!(current.median_ms > 0)) throw new Error('Mesure sans image médiane : ' + benchFile);
  const lines = fs.existsSync(historyFile) ? fs.readFileSync(historyFile, 'utf8').split(/\r?\n/).filter(Boolean).map((l) => JSON.parse(l)) : [];
  const reference = [...lines].reverse().find((l) => l.scenario === scenario && l.accepted) || null;
  let v = verdict(current, reference, minNoise);
  // A measure whose runs disagree too much says nothing (seen for real: first launch after a
  // repackage, runs 31.9 / 36.3 / 40.1 ms, then 31.4 ms three times). It is kept in the history
  // but never becomes the reference by itself; --accept still forces it.
  if (current.spread_percent > MAX_SPREAD_PERCENT) {
    v = { ...v, verdict: 'mesure instable', reason: `écart de ${current.spread_percent} % entre les passages (plus de ${MAX_SPREAD_PERCENT} %) : mesure à refaire, non retenue comme référence` };
  } else if (!reference) current.accepted = true; // The first measure of a scenario becomes its reference.
  current.verdict = v.verdict; current.delta_percent = v.delta_percent;
  fs.appendFileSync(historyFile, JSON.stringify(current) + '\n');
  return { ...v, current, history: historyFile, measures_in_history: lines.filter((l) => l.scenario === scenario).length + 1 };
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const args = process.argv.slice(2); const accept = args.includes('--accept');
  const mn = args.find((a) => a.startsWith('--min-noise=')); const minNoise = mn ? Number(mn.slice(12)) : DEFAULT_MIN_NOISE_PERCENT;
  const [bench, history, scenario] = args.filter((a) => !a.startsWith('--'));
  if (!bench || !history || !scenario || !(minNoise > 0)) { console.error('Usage: node PerfHistory.mjs <bench result.json> <history.jsonl> <scenario> [--accept] [--min-noise=10]'); process.exit(2); }
  try { const r = record(bench, history, scenario, accept, '', minNoise);console.log(JSON.stringify(r)); process.exit(r.verdict === 'plus lent' || r.verdict === 'mesure instable' ? 1 : 0); }
  catch (e) { console.log(JSON.stringify({ verdict: 'erreur', reason: String(e.message || e) })); process.exit(2); }
}
