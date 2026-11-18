// Copyright Natali Caggiano. MIT license; fork test helper.
// Proves that an object is VISIBLE in a capture, not just "set" (lot 14, defect A1).
// Usage: node Check-CapturePixels.mjs <with-object.png> <without-object.png> [report.json]
// Both images must come from the same framing (capture_board same_as). The object
// is framed at the centre, so the centre must change a lot more than the border.
import fs from 'node:fs';
import zlib from 'node:zlib';

export function decodePng(file) {
  const b = fs.readFileSync(file);
  if (!b.subarray(0, 8).equals(Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]))) throw new Error('Not a PNG: ' + file);
  let pos = 8, width = 0, height = 0, depth = 0, type = 0, interlace = 0; const idat = [];
  while (pos < b.length) {
    const len = b.readUInt32BE(pos); const kind = b.toString('latin1', pos + 4, pos + 8); const data = b.subarray(pos + 8, pos + 8 + len);
    if (kind === 'IHDR') { width = data.readUInt32BE(0); height = data.readUInt32BE(4); depth = data[8]; type = data[9]; interlace = data[12]; }
    else if (kind === 'IDAT') idat.push(data);
    else if (kind === 'IEND') break;
    pos += 12 + len;
  }
  if (depth !== 8 || (type !== 2 && type !== 6) || interlace) throw new Error(`Unsupported PNG (depth ${depth}, type ${type}, interlace ${interlace})`);
  const bpp = type === 6 ? 4 : 3, stride = width * bpp;
  const raw = zlib.inflateSync(Buffer.concat(idat)); const out = Buffer.alloc(stride * height);
  for (let y = 0; y < height; y++) {
    const f = raw[y * (stride + 1)], src = raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1));
    for (let x = 0; x < stride; x++) {
      const a = x >= bpp ? out[y * stride + x - bpp] : 0, up = y ? out[(y - 1) * stride + x] : 0, c = (x >= bpp && y) ? out[(y - 1) * stride + x - bpp] : 0;
      let v = src[x];
      if (f === 1) v += a; else if (f === 2) v += up; else if (f === 3) v += (a + up) >> 1;
      else if (f === 4) { const p = a + up - c, pa = Math.abs(p - a), pb = Math.abs(p - up), pc = Math.abs(p - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? up : c; }
      out[y * stride + x] = v & 255;
    }
  }
  return { width, height, bpp, pixels: out };
}

export function compare(withFile, withoutFile) {
  const A = decodePng(withFile), B = decodePng(withoutFile);
  if (A.width !== B.width || A.height !== B.height) throw new Error('Different sizes: framing is not identical');
  const inCentre = (x, y) => Math.abs(x - A.width / 2) < A.width * 0.2 && Math.abs(y - A.height / 2) < A.height * 0.2;
  const inBorder = (x, y) => x < A.width * 0.1 || x > A.width * 0.9 || y < A.height * 0.1 || y > A.height * 0.9;
  let centre = 0, centreN = 0, border = 0, borderN = 0, changed = 0, lumA = 0;
  for (let y = 0; y < A.height; y++) for (let x = 0; x < A.width; x++) {
    const ia = (y * A.width + x) * A.bpp, ib = (y * B.width + x) * B.bpp;
    const d = (Math.abs(A.pixels[ia] - B.pixels[ib]) + Math.abs(A.pixels[ia + 1] - B.pixels[ib + 1]) + Math.abs(A.pixels[ia + 2] - B.pixels[ib + 2])) / 3;
    if (inCentre(x, y)) { centre += d; centreN++; if (d > 20) changed++; lumA += (A.pixels[ia] + A.pixels[ia + 1] + A.pixels[ia + 2]) / 3; }
    else if (inBorder(x, y)) { border += d; borderN++; }
  }
  const r = {
    with_object: withFile, without_object: withoutFile, width: A.width, height: A.height,
    centre_mean_difference: +(centre / centreN).toFixed(2), border_mean_difference: +(border / borderN).toFixed(2),
    centre_changed_pixels_percent: +(100 * changed / centreN).toFixed(1), centre_mean_brightness_with_object: +(lumA / centreN).toFixed(1),
  };
  // Per-pixel noise (floor texture, temporal dithering) differs between two shots, so
  // the decision uses 16x16 block averages: noise cancels out, a real object does not.
  const bs = 16; let cB = 0, cN = 0, eB = 0, eN = 0;
  for (let by = 0; by + bs <= A.height; by += bs) for (let bx = 0; bx + bs <= A.width; bx += bs) {
    let d = 0;
    for (let y = by; y < by + bs; y++) for (let x = bx; x < bx + bs; x++) {
      const i = (y * A.width + x) * A.bpp, j = (y * B.width + x) * B.bpp;
      d += (A.pixels[i] + A.pixels[i + 1] + A.pixels[i + 2]) - (B.pixels[j] + B.pixels[j + 1] + B.pixels[j + 2]);
    }
    const changed = Math.abs(d / (bs * bs * 3)) > 5, cx = bx + bs / 2, cy = by + bs / 2;
    if (inCentre(cx, cy)) { cN++; if (changed) cB++; } else if (inBorder(cx, cy)) { eN++; if (changed) eB++; }
  }
  r.centre_changed_blocks_percent = +(100 * cB / cN).toFixed(1);
  r.border_changed_blocks_percent = +(100 * eB / eN).toFixed(1);
  r.visible = r.centre_changed_blocks_percent >= 10 && r.border_changed_blocks_percent <= 10 &&
    r.centre_changed_blocks_percent >= 4 * Math.max(r.border_changed_blocks_percent, 1);
  return r;
}

if (process.argv[1] && import.meta.url.endsWith(process.argv[1].replace(/\\/g, '/').split('/').pop())) {
  const [withFile, withoutFile, report] = process.argv.slice(2);
  const r = compare(withFile, withoutFile);
  if (report) fs.writeFileSync(report, JSON.stringify(r, null, 2));
  console.log(JSON.stringify(r, null, 2));
  process.exitCode = r.visible ? 0 : 1;
}
