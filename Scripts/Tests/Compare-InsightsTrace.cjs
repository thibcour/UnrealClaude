// Copyright Natali Caggiano. MIT license; fork additions (lot 15).
// Usage: node Compare-InsightsTrace.cjs <game-bench run folder containing bench.json and insights-enginetick.csv>
// The CSV comes from: UnrealInsights.exe -OpenTraceFile=trace.utrace -ExecOnAnalysisCompleteCmd="TimingInsights.ExportTimingEvents <csv> -threads=GameThread -timers=FEngineLoop::Tick -columns=StartTime,EndTime,Duration" -AutoQuit -NoUI
// Compare the tool's frame times with FEngineLoop::Tick intervals exported from Insights.
const fs = require('fs'); const [dir] = process.argv.slice(2);
const bench = JSON.parse(fs.readFileSync(dir + '/bench.json', 'utf8'));
const rows = fs.readFileSync(dir + '/insights-enginetick.csv', 'utf8').trim().split(/\r?\n/).slice(1).map(l => l.split(',').map(Number));
const starts = rows.map(r => r[0]); const dur = rows.map(r => r[2] * 1000);
const n = bench.frame_ms.count; // the tool measured the last n frames before it quit
let end = starts.length - 1; // the tool's last frame ends at the last tick start before shutdown
const intervals = []; for (let i = end - n + 1; i <= end; i++) intervals.push((starts[i] - starts[i - 1]) * 1000);
const busy = dur.slice(end - n, end);
const q = (a, p) => { const s = [...a].sort((x, y) => x - y); const i = (s.length - 1) * p, lo = Math.floor(i); return s[lo] + (s[Math.min(lo + 1, s.length - 1)] - s[lo]) * (i - lo); };
const out = { frames_compared: n, insights: { frame_interval_median_ms: q(intervals, .5), frame_interval_p95_ms: q(intervals, .95), frame_interval_p99_ms: q(intervals, .99), engine_tick_duration_median_ms: q(busy, .5) },
  tool: { frame_ms_median: bench.frame_ms.median, frame_ms_p95: bench.frame_ms.p95, frame_ms_p99: bench.frame_ms.p99, cpu_game_busy_ms_median: bench.cpu_game_busy_ms.median },
  method: 'Intervals between consecutive FEngineLoop::Tick starts on the GameThread (Insights trace of the same run), last N frames before the game quit, N = frames measured by the tool.' };
out.difference_median_ms = out.tool.frame_ms_median - out.insights.frame_interval_median_ms;
fs.writeFileSync(dir + '/insights-comparaison.json', JSON.stringify(out, null, 2)); console.log(JSON.stringify(out, null, 1));
