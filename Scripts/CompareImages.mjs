// Copyright Natali Caggiano. MIT license; fork additions (lot 17).
// Compares a capture with its reference image, block by block, and writes a differences image.
// Usage: node CompareImages.mjs <reference.png> <capture.png> [differences.png] [changed_blocks_percent=2] [block=16] [block_threshold=12]
// Prints one JSON line: { identical, changed_blocks_percent, changed_blocks, blocks, worst_block:{x,y,difference}, ... }.
// Per-pixel noise (dithering, grain) differs between two shots of the same scene: averaging
// 16 x 16 blocks removes it, so only real changes (an object moved, light broken) count.
// Lot 18: the code lives in the MCP bridge (game-scenario.js), shared with RunGameScenario.
import { pathToFileURL } from 'node:url';
import { compareImages, encodePng } from '../UnrealClaude/Resources/mcp-bridge/game-scenario.js';

export { compareImages, encodePng };

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [ref, cap, diff = '', pct = '2', blk = '16', thr = '12'] = process.argv.slice(2);
  if (!ref || !cap) { console.error('Usage: node CompareImages.mjs <reference.png> <capture.png> [differences.png] [changed_blocks_percent] [block] [block_threshold]'); process.exit(2); }
  try { const r = compareImages(ref, cap, { diffFile: diff, changedPercent: Number(pct), block: Number(blk), blockThreshold: Number(thr) }); console.log(JSON.stringify(r)); process.exit(r.identical ? 0 : 1); }
  catch (e) { console.log(JSON.stringify({ identical: false, reason: String(e.message || e) })); process.exit(2); }
}
