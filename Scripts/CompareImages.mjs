// Copyright Natali Caggiano. MIT license; fork additions (lot 17).
// Compares a capture with its reference image, block by block, and writes a differences image.
// Usage: node CompareImages.mjs <reference.png> <capture.png> [differences.png] [changed_blocks_percent=2] [block=16] [block_threshold=12]
// Prints one JSON line: { identical, changed_blocks_percent, changed_blocks, blocks, worst_block:{x,y,difference}, ... }.
// Per-pixel noise (dithering, grain) differs between two shots of the same scene: averaging
// 16 x 16 blocks removes it, so only real changes (an object moved, light broken) count.
import fs from 'node:fs';
import zlib from 'node:zlib';
import { pathToFileURL } from 'node:url';
import { decodePng } from './Tests/Check-CapturePixels.mjs';

const CRC = (() => { const t = new Int32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c; } return t; })();
function crc32(buf) { let c = -1; for (const b of buf) c = CRC[(c ^ b) & 255] ^ (c >>> 8); return (c ^ -1) >>> 0; }
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, 'latin1'), data]); const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
/** Minimal RGB PNG writer (filter 0). */
export function encodePng(width, height, rgb) {
  const raw = Buffer.alloc((width * 3 + 1) * height);
  for (let y = 0; y < height; y++) { raw[y * (width * 3 + 1)] = 0; rgb.copy(raw, y * (width * 3 + 1) + 1, y * width * 3, (y + 1) * width * 3); }
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(width, 0); ihdr.writeUInt32BE(height, 4); ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}

/**
 * Block comparison. A block "changed" when its mean colour moved by more than blockThreshold
 * (0..255, mean of R, G, B). Verdict: identical when changed blocks <= changedPercent.
 */
export function compareImages(refFile, capFile, { diffFile = '', changedPercent = 2, block = 16, blockThreshold = 12 } = {}) {
  const A = decodePng(refFile), B = decodePng(capFile);
  if (A.width !== B.width || A.height !== B.height) {
    return { identical: false, reason: `tailles différentes : référence ${A.width}x${A.height}, capture ${B.width}x${B.height}`, reference: refFile, capture: capFile };
  }
  const W = A.width, H = A.height, bx = Math.ceil(W / block), by = Math.ceil(H / block);
  const diffs = new Float64Array(bx * by); let changed = 0, worst = { x: 0, y: 0, difference: 0 };
  for (let j = 0; j < by; j++) for (let i = 0; i < bx; i++) {
    let sa = [0, 0, 0], sb = [0, 0, 0], n = 0;
    for (let y = j * block; y < Math.min(H, (j + 1) * block); y++) for (let x = i * block; x < Math.min(W, (i + 1) * block); x++) {
      const p = (y * W + x) * A.bpp, q = (y * W + x) * B.bpp;
      for (let c = 0; c < 3; c++) { sa[c] += A.pixels[p + c]; sb[c] += B.pixels[q + c]; }
      n++;
    }
    const d = (Math.abs(sa[0] - sb[0]) + Math.abs(sa[1] - sb[1]) + Math.abs(sa[2] - sb[2])) / (3 * n);
    diffs[j * bx + i] = d; if (d > blockThreshold) changed++;
    if (d > worst.difference) worst = { x: i * block + Math.floor(block / 2), y: j * block + Math.floor(block / 2), difference: +d.toFixed(1) };
  }
  const percent = +(100 * changed / diffs.length).toFixed(2);
  const out = {
    identical: percent <= changedPercent, changed_blocks_percent: percent, changed_blocks: changed, blocks: diffs.length,
    tolerance_percent: changedPercent, block_size: block, block_threshold: blockThreshold, worst_block: worst,
    width: W, height: H, reference: refFile, capture: capFile,
  };
  if (diffFile) {
    // Differences image: the capture in grey, changed blocks in red (stronger = bigger change).
    const rgb = Buffer.alloc(W * H * 3);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const q = (y * W + x) * B.bpp, g = Math.round((B.pixels[q] + B.pixels[q + 1] + B.pixels[q + 2]) / 3 * 0.6);
      const d = diffs[Math.floor(y / block) * bx + Math.floor(x / block)], o = (y * W + x) * 3;
      if (d > blockThreshold) { const k = Math.min(1, d / 64); rgb[o] = Math.round(g * (1 - k) + 255 * k); rgb[o + 1] = Math.round(g * (1 - k)); rgb[o + 2] = Math.round(g * (1 - k)); }
      else { rgb[o] = rgb[o + 1] = rgb[o + 2] = g; }
    }
    fs.writeFileSync(diffFile, encodePng(W, H, rgb)); out.differences_image = diffFile;
  }
  return out;
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [ref, cap, diff = '', pct = '2', blk = '16', thr = '12'] = process.argv.slice(2);
  if (!ref || !cap) { console.error('Usage: node CompareImages.mjs <reference.png> <capture.png> [differences.png] [changed_blocks_percent] [block] [block_threshold]'); process.exit(2); }
  try { const r = compareImages(ref, cap, { diffFile: diff, changedPercent: Number(pct), block: Number(blk), blockThreshold: Number(thr) }); console.log(JSON.stringify(r)); process.exit(r.identical ? 0 : 1); }
  catch (e) { console.log(JSON.stringify({ identical: false, reason: String(e.message || e) })); process.exit(2); }
}
