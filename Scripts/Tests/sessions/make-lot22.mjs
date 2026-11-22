// Lot 22: writes the two replayable sessions (build, then read back after reopening) and the
// rare-density mask. Usage: node make-lot22.mjs <project dir>
// 5 districts x 1000 houses (40 x 25 grid, 15 m apart, yaw 0 or 90 per row) on a 13.4 km landscape.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const project = process.argv[2];
if (!project) { console.error("usage: node make-lot22.mjs <project dir>"); process.exit(2); }

// Rare mask: 64 x 64, all black but one pixel -> far fewer points than asked.
const maskDir = path.join(project, "Saved", "UnrealClaude", "Lot22");
fs.mkdirSync(maskDir, { recursive: true });
const mask = Buffer.alloc(64 * 64, 0); mask[32 * 64 + 32] = 255;
fs.writeFileSync(path.join(maskDir, "rare.r8"), mask);

const centers = [[-300000, -300000], [300000, -300000], [0, 0], [-300000, 300000], [300000, 300000]];
const district = ([cx, cy]) => {
  const pts = [];
  for (let row = 0; row < 25; row++) for (let col = 0; col < 40; col++)
    pts.push([cx + (col - 19.5) * 1500, cy + (row - 12) * 1500, row % 2 ? 90 : 0]);
  return pts;
};

const MAP = "/Game/Maps/Lot22Cite";
const build = [
  { name: "outils", tool: "#list_tools" },
  { name: "carte_vierge", tool: "unreal_open_level", args: { action: "new" } },
  { name: "enregistrer_sous", tool: "unreal_open_level", args: { action: "save_as", save_path: MAP } },
  {
    name: "refus_materiau_absent", tool: "unreal_ue",
    args: { domain: "terrain", operation: "landscape", params: { heightmap: "Saved/UnrealClaude/Q5/hauteurs.r16", size_m: 13400, material: "/Game/NExistePas/M_Rien", name: "Lot22Refus" } },
    expect_error: true, expect_contains: "material introuvable",
  },
  {
    name: "terrain_13_4km", tool: "unreal_ue",
    args: { domain: "terrain", operation: "landscape", params: {
      heightmap: "Saved/UnrealClaude/Q5/hauteurs.r16", size_m: 13400, height_m: 200, components: 8, name: "Lot22Terrain",
      layers: [{ name: "Herbe", mask: "Saved/UnrealClaude/Q5/herbe.r8" }, { name: "Roche", mask: "Saved/UnrealClaude/Q5/roche.r8" }] } },
    expect_contains: ["\"size_m\":13400", "\"components\":64", "mean_weight_read_back"], keep: true,
  },
  {
    name: "fichiers_modifies_avant", tool: "unreal_ue",
    args: { domain: "asset", operation: "save_all", params: { dry_run: true } },
    expect_contains: ["LI_Herbe", "LI_Roche", MAP], keep: true,
  },
  ...centers.map((c, i) => ({
    name: `maisons_${i + 1}`, tool: "unreal_ue",
    args: { domain: "terrain", operation: "scatter", params: {
      mesh: "/Engine/BasicShapes/Cube.Cube", landscape: "Lot22Terrain", points: district(c), scale_range: [3, 3],
      require_exact: true, name: `Lot22Maisons${i + 1}` } },
    expect_contains: ["\"placed\":1000", "\"target_count\":1000", "\"shortfall\":0", "\"yaw_mode\":\"per_point\""],
  })),
  {
    name: "foret", tool: "unreal_ue",
    args: { domain: "terrain", operation: "scatter", params: {
      mesh: "/Engine/BasicShapes/Cone.Cone", landscape: "Lot22Terrain", mask: "Saved/UnrealClaude/Q5/foret.r8", count: 20000, seed: 7, scale_range: [2, 4], name: "Lot22Foret" } },
    keep: true,
  },
  {
    name: "masque_rare_manque", tool: "unreal_ue",
    args: { domain: "terrain", operation: "scatter", params: {
      mesh: "/Engine/BasicShapes/Cone.Cone", landscape: "Lot22Terrain", mask: "Saved/UnrealClaude/Lot22/rare.r8", count: 5000, seed: 3, name: "Lot22Rare" } },
    expect_contains: ["\"target_count\":5000", "ATTENTION"], keep: true,
  },
  {
    name: "refus_exact_hors_terrain", tool: "unreal_ue",
    args: { domain: "terrain", operation: "scatter", params: {
      mesh: "/Engine/BasicShapes/Cube.Cube", landscape: "Lot22Terrain", points: [[0, 0], [99999999, 0]], yaw: 45, require_exact: true, name: "Lot22Refuse" } },
    expect_error: true, expect_contains: ["require_exact", "\"shortfall\":1"],
  },
  {
    name: "instances_avant", tool: "unreal_ue",
    args: { domain: "terrain", operation: "instances", params: {} }, keep: true,
  },
  {
    name: "maisons_avant", tool: "unreal_ue",
    args: { domain: "terrain", operation: "instances", params: { name: "Lot22Maisons" } },
    expect_contains: ["\"groups\":5", "\"total_instances\":5000"], keep: true,
  },
  {
    name: "tout_enregistrer", tool: "unreal_ue",
    args: { domain: "asset", operation: "save_all", params: {} },
    expect_contains: ["\"complete\":true", "LI_Herbe"], keep: true,
  },
  {
    name: "plus_rien", tool: "unreal_ue",
    args: { domain: "asset", operation: "save_all", params: { dry_run: true } },
    expect_contains: "\"modified\":0", keep: true,
  },
];

const reread = [
  { name: "ouvrir", tool: "unreal_open_level", args: { action: "open", level_path: MAP } },
  { name: "instances_apres", tool: "unreal_ue", args: { domain: "terrain", operation: "instances", params: {} }, keep: true },
  {
    name: "maisons_apres", tool: "unreal_ue", args: { domain: "terrain", operation: "instances", params: { name: "Lot22Maisons" } },
    expect_contains: ["\"groups\":5", "\"total_instances\":5000"], keep: true,
  },
  { name: "modifies_apres_ouverture", tool: "unreal_ue", args: { domain: "asset", operation: "save_all", params: { dry_run: true } }, keep: true },
];

// One step per line (the 5 000 points would otherwise take one line each).
fs.writeFileSync(path.join(here, "lot22-construire.json"), "[\n" + build.map((s) => " " + JSON.stringify(s)).join(",\n") + "\n]\n");
fs.writeFileSync(path.join(here, "lot22-relire.json"), JSON.stringify(reread, null, 1));
console.log("sessions written; mask:", path.join(maskDir, "rare.r8"));
