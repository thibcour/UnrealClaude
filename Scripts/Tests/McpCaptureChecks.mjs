// Copyright Natali Caggiano. MIT license; real offscreen camera integration.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
export async function run({ call, job, check, assert, projectRoot, reportRoot }) {
  const views = [
    { position: [500, -500, 350], target: [0, 0, 50], fov: 55 },
    { position: [-400, -400, 250], target: [0, 0, 50], fov: 55 }
  ];
  let before, actor, original;
  const png = (file, label, width = 1920, height = 1080) => {
    assert(path.resolve(file).toLowerCase().startsWith(path.resolve(projectRoot, 'Saved').toLowerCase() + path.sep), 'Unexpected capture location');
    const bytes = fs.readFileSync(file);
    assert(bytes.subarray(0, 8).equals(Buffer.from([137,80,78,71,13,10,26,10])) &&
      bytes.readUInt32BE(16) === width && bytes.readUInt32BE(20) === height, 'Invalid PNG or wrong resolution');
    const copy = path.join(reportRoot, label + '.png'); fs.writeFileSync(copy, bytes);
    return { file, copy, bytes: bytes.length, sha256: crypto.createHash('sha256').update(bytes).digest('hex') };
  };
  await check('Capture rejects a camera targeting its own position', async () => {
    const r = await call('capture_board', { operation: 'start', views: [{ position: [0,0,0], target: [0,0,0] }] });
    assert(r.error && /different position/i.test(r.text), r.text); return { message: r.text };
  });
  await check('MCP renders a two-view Full HD reference board', async () => {
    const r = await job('capture_board', { operation: 'start', views, warmup_frames: 12 }, 90000);
    assert(r.passed && r.images?.length === 2, JSON.stringify(r));
    const images = r.images.map((i, index) => png(i.file, 'before-view-' + index));
    before = images[0];
    fs.copyFileSync(path.join(r.directory, 'manifest.json'), path.join(reportRoot, 'capture-manifest.json'));
    return { ...r, verified_images: images };
  });
  await check('The same camera records an actual before/after scene change', async () => {
    const actors = await call('get_level_actors', { name_filter: 'FixtureCube', brief: false });
    assert(!actors.error && actors.data.actors.length === 1, actors.text);
    actor = actors.data.actors[0]; original = actor.location;
    assert(original && typeof original.z === 'number', JSON.stringify(actor));
    const name = actor.name;
    const move = await call('move_actor', { actor_name: name, location: { ...original, z: original.z + 60 } });
    assert(!move.error, move.text);
    try {
      const r = await job('capture_board', { operation: 'start', views: [views[0]], warmup_frames: 12 }, 90000);
      assert(r.passed && r.images.length === 1, JSON.stringify(r));
      const after = png(r.images[0].file, 'after-view-0');
      assert(after.sha256 !== before.sha256, 'Moving the known cube did not change the image');
      return { before, after, moved_cube_up_cm: 60 };
    } finally {
      const restore = await call('move_actor', { actor_name: name, location: original });
      assert(!restore.error, 'Fixture cube could not be restored: ' + restore.text);
    }
  });
  await check('Capture owns its lock and cancellation releases it', async () => {
    let r = await call('capture_board', { operation: 'start', views: Array.from({ length: 16 }, () => views[0]), warmup_frames: 240, width: 640, height: 360 });
    assert(!r.error && r.data.request_id, r.text); const id = r.data.request_id;
    try {
      const play = await call('play_session', { operation: 'start' });
      assert(play.error && /busy|running|owns/i.test(play.text), 'PIE changed the world during capture: ' + play.text);
      const move = await call('move_actor', { actor_name: actor.name, location: original });
      assert(move.error && /capture|benchmark/i.test(move.text), 'Mutating tool bypassed capture lock');
    } finally {
      r = await call('capture_board', { operation: 'cancel', request_id: id });
    }
    assert(!r.error && r.data.completed && r.data.status === 'cancelled' && r.data.passed === false, JSON.stringify(r));
    return r.data;
  });
  await check('A fresh capture works after cancellation', async () => {
    const r = await job('capture_board', { operation: 'start', views: [views[0]], width: 640, height: 360, warmup_frames: 2 });
    assert(r.passed && r.images.length === 1, JSON.stringify(r));
    return png(r.images[0].file, 'after-cancel', 640, 360);
  });
}
