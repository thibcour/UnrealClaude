// Copyright Natali Caggiano. MIT license; real editor performance integration.
import fs from 'node:fs';
import path from 'node:path';
export async function run({ call, job, check, assert, delay, projectRoot, reportRoot }) {
  const map = '/Game/Maps/Reference'; let measured, measuredKeys;
  await check('Benchmark refuses to replace the open map implicitly', async () => {
    const r = await call('benchmark_scene', { operation: 'start', map: '/Game/DoesNotExist', seconds: 1, warmup_seconds: 1 });
    assert(r.error && /Open the requested/i.test(r.text), r.text); return { message: r.text };
  });
  await check('Real PIE benchmark returns frame CPU GPU and RHI measurements', async () => {
    const r = await job('benchmark_scene', { operation: 'start', map, seconds: 3, warmup_seconds: 2 }, 90000);
    assert(r.passed && r.seconds_measured >= 3 && r.frame_ms.count >= 10, JSON.stringify(r));
    // UE 5.7.4 publishes triangles; UE 5.8.4 only all-type primitives. Exactly one
    // geometry counter must be available, and missing triangles must say why.
    const geometry = r.triangles?.available ? 'triangles' : 'primitives';
    assert(r[geometry]?.available === true, 'No RHI geometry counter: ' + JSON.stringify({ triangles: r.triangles, primitives: r.primitives }));
    if (geometry === 'primitives') assert(/no triangle-only counter/.test(r.triangles.reason || ''), 'Missing triangles reason');
    measuredKeys = ['frame_ms','cpu_game_busy_ms','cpu_render_busy_ms','cpu_render_busy_sum_ms','presents_per_frame','gpu_ms',geometry,'draw_calls'];
    for (const key of measuredKeys) {
      assert(r[key]?.available === true && r[key].count > 0 && r[key].median > 0, key + ' unavailable: ' + JSON.stringify(r));
      assert(r[key].worst >= r[key].p99 && r[key].p99 >= r[key].p95 && r[key].p95 >= r[key].median, 'Invalid quantiles: ' + key);
    }
    assert(r.presents_per_frame.median >= 1 && r.cpu_render_busy_sum_ms.median >= r.cpu_render_busy_ms.median, 'Per-present render sum is inconsistent: ' + JSON.stringify({sum:r.cpu_render_busy_sum_ms,single:r.cpu_render_busy_ms,presents:r.presents_per_frame}));
    assert(/previous window present/.test(r.render_counter_note), 'Render counter note missing');
    assert(r.render_settings.viewport_width > 0 && r.render_settings.viewport_height > 0, 'No rendered PIE viewport');
    measured = r; return r;
  });
  await check('Raw samples reproduce all reported frame percentiles', async () => {
    const file = measured.raw_samples_file;
    assert(path.resolve(file).toLowerCase().startsWith(path.resolve(projectRoot, 'Saved').toLowerCase() + path.sep), 'Unexpected sample location');
    const raw = JSON.parse(fs.readFileSync(file, 'utf8'));
    assert(raw.samples_are_paired === false, 'Asynchronous counters mislabeled as paired frame data');
    for (const key of measuredKeys) {
      const values = raw[key].slice().sort((a,b) => a-b);
      assert(values.length === measured[key].count, 'Raw count differs: ' + key);
      const p = q => { const i=(values.length-1)*q, lo=Math.floor(i);return values[lo]+(values[Math.min(lo+1,values.length-1)]-values[lo])*(i-lo); };
      for (const [name,q] of [['median',.5],['p95',.95],['p99',.99],['worst',1]])
        assert(Math.abs(p(q)-measured[key][name]) < 1e-6, 'Raw percentile differs: ' + key + '.' + name);
    }
    fs.copyFileSync(file,path.join(reportRoot,'samples.json'));
    return { file, copied_to: path.join(reportRoot,'samples.json'), frame_count: raw.frame_ms.length };
  });
  await check('Benchmark stops its own PIE world', async () => {
    const r=await call('play_session',{operation:'status'});
    assert(!r.error && !r.data.playing,r.text);return r.data;
  });
  await check('Benchmark cancellation releases ownership and rejects competing capture', async () => {
    let r=await call('benchmark_scene',{operation:'start',map,seconds:20,warmup_seconds:10});
    assert(!r.error,r.text);const id=r.data.request_id;
    try {
      const capture=await call('capture_board',{operation:'start',views:[{position:[500,-500,350],target:[0,0,50]}]});
      assert(capture.error && /another|owns|active/i.test(capture.text),capture.text);
    } finally {r={data:await job('benchmark_scene',{operation:'cancel',request_id:id},30000)};}
    assert(r.data.status==='cancelled' && r.data.passed===false,JSON.stringify(r));
    const state=await call('play_session',{operation:'status'});assert(!state.data.playing,'Owned PIE left active after cancellation');return r.data;
  });
  await check('Benchmark preserves a PIE world started by another tool', async () => {
    const play=await job('play_session',{operation:'start',timeout_seconds:20});assert(play.passed,JSON.stringify(play));
    try {
      const r=await job('benchmark_scene',{operation:'start',map,seconds:1,warmup_seconds:1},60000);
      assert(r.passed,JSON.stringify(r));
      const state=await call('play_session',{operation:'status'});assert(state.data.playing,'Benchmark stopped a pre-existing PIE');return r;
    } finally {await job('play_session',{operation:'stop',timeout_seconds:20});}
  });
  await check('Immediate benchmark cancellation leaves no late PIE start', async () => {
    const start=await call('benchmark_scene',{operation:'start',map,seconds:20,warmup_seconds:10});assert(!start.error,start.text);
    const r=await job('benchmark_scene',{operation:'cancel',request_id:start.data.request_id},30000);
    assert(r.status==='cancelled' && r.passed===false,JSON.stringify(r));
    await delay(500);
    const state=await call('play_session',{operation:'status'});assert(!state.data.playing,'PIE started after cancellation');return r;
  });
}
