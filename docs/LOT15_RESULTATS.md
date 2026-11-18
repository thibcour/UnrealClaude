# Lot 15 : des mesures de performance fiables et comparables

État au 18 novembre 2026. Point de départ : deux mesures de Claude avec
`unreal_benchmark_scene` sur le projet de test 5.8.4 (RTX 4060) :
- résultats cohérents : image 8,45 ms, CPU jeu 6,3 à 6,9 ms, GPU 2,9 ms ;
- mais la mesure se faisait dans l'éditeur, à 1014 × 550 ;
- et l'éditeur pesait plus que la scène elle-même.

Les preuves sont relatives à `lot0-validation/lot15/` (dossier
`…\01a1e0d0-…\lot0-validation`). Les preuves finales sont dans `preuves-58/` et
`preuves-57/`, avec les journaux `lot15-58-b.log` et `lot15-57-b.log`.

## En bref, pour un non-développeur

- **Les 8,45 ms de l'éditeur ne mesuraient pas la scène.** L'éditeur se limite
  volontairement à 120 images par seconde (8,33 ms), même pendant une partie. Son
  propre thread de jeu prend en plus 7 à 8,5 ms par image.
- **La même scène dans le jeu empaqueté** : 4,3 ms par image, dont 1,0 ms pour la
  logique du jeu. C'est la carte graphique qui limite.
- **Une mesure se fait maintenant en un appel**, dans l'éditeur ou dans le jeu
  empaqueté. On choisit la taille de fenêtre et la qualité ; le rapport relit ce
  qui a réellement été appliqué et conclut en une ligne sur ce qui limite le jeu.
- **On peut comparer deux mesures**, avec un verdict « plus lent », « plus rapide »
  ou « dans le bruit ». Vérifié sur les deux moteurs :
  - même scène mesurée deux fois → « dans le bruit » ;
  - 500 objets en plus dans le jeu → « plus lent » (+5 %).
- **Contrôles croisés** :
  - avec `stat unit` : écart nul ou presque ;
  - avec une trace Unreal Insights du même passage : écart de 0,001 ms sur
    l'image médiane ;
  - un passage complet a aussi été fait sur la carte Intel UHD 770.

## Ce qui a été fait

| # | Demande | Résultat | Preuve |
|---|---|---|---|
| P1 | Mesure dans le jeu empaqueté | Le compagnon `UnrealClaudeTestRuntime` gagne le mode `-GameBench=<s>`. Il attend que la carte joue, préchauffe, mesure N passages, écrit un rapport JSON (mêmes champs que `benchmark_scene`) puis quitte. Codes de sortie : 0 mesure faite, 1 mesure échouée, 2 arguments invalides, 124 délai dépassé. On le lance avec `Scripts\RunGameBench.ps1`, ou par MCP avec `benchmark_scene` `target:"package"`, `package:<.exe>` (seul un exécutable de ce projet est accepté). | Tableaux ci-dessous ; `preuves-5x/paquet-*/` ; session `editeur/` (étapes `paquet_*` lancées par MCP) |
| P2 | Résolution et qualité | Paramètres `width`/`height` (1920 × 1080 par défaut) et `quality` (bas, moyen, haut, epique, cinematique). Le rapport contient la taille **relue** (`window`), `resolution_matches_request` et une note si elle diffère, ainsi que la qualité **relue** (`quality.applied`, avec chaque `sg.*`). Il indique le mode de fenêtre (fenêtre, plein écran ou hors écran) et le temps passé au premier plan, avec ou sans freinage par Unreal (`background`). Dans l'éditeur, la partie s'ouvre dans sa propre fenêtre, recalée à la taille demandée. La qualité d'origine est rétablie après la mesure (éditeur et jeu). | `window`, `quality`, `background` de chaque rapport |
| P3 | Comparaison avant / après | `benchmark_scene` `operation:"compare"` prend `before` et `after` (request_id ou chemin .json). Il donne les écarts par compteur (médiane, p95, p99) en ms et en %, et un verdict global sur l'image médiane. Paramètre `runs` (3 conseillé). Bruit retenu : le plus grand de deux valeurs. La première est la dispersion entre passages des deux rapports. La seconde est un plancher mesuré : 1 % entre deux jeux empaquetés, 3 % si l'éditeur est en jeu. Moins de 3 passages → « non concluant ». Les conditions différentes (taille, qualité, carte, cible) sont signalées. | Comparaisons ci-dessous ; tests C++ `UnrealClaude.Performance.Compare` |
| P4 | Parcours de caméra | `path` est une liste de points `{position, target}` (2 à 64), parcourue une fois par passage. Le rapport donne des mesures par segment (`segments`) et les 5 pires instants (`worst_instants`) avec temps, passage, segment et position de la caméra. Fonctionne dans l'éditeur et dans le jeu (`-GameBenchPath=<fichier>`). | Étapes `editeur_parcours`, `paquet-parcours`, `paquet-intel-parcours` |
| P5 | Ce qui limite le jeu | `limited_by.line` donne une ligne de conclusion et `limited_by.rule` la règle appliquée (voir plus bas). Le plafond d'images est détecté (`frame_cap`) : plafond de l'éditeur, `t.MaxFPS`, cadence fixe, lissage, VSync. | Colonne « Limité par » ; tests C++ `UnrealClaude.Performance.Limiter` |
| P6 | Mémoire | `memory.process` : mémoire du processus, moyenne et pic pendant la mesure. `memory.video` : mémoire vidéo **locale** et **non locale** du processus, avec son budget (DXGI `QueryVideoMemoryInfo`, sur la carte utilisée par le moteur). `memory.textures` : textures en streaming et hors streaming, taille du pool (`RHIGetTextureMemoryStats`). Sur une carte intégrée, la mémoire « locale » est de la mémoire système partagée, et le rapport le dit. | Tableau « Mémoire » |
| P7 | Vérification croisée | Avec `stat unit` (`stat_unit:true` / `-GameBenchStatUnit`), dans le même rapport. Avec Unreal Insights : trace du même passage (`RunGameBench.ps1 -Trace`), export `TimingInsights.ExportTimingEvents` de `FEngineLoop::Tick`, puis comparaison par `Scripts\Tests\Compare-InsightsTrace.cjs`. Passage complet sur Intel UHD 770 (jeu et éditeur). | Paragraphes « Contrôle » ci-dessous |

Autres ajouts :
- **Préchauffage qui attend la stabilité.** Il dure au moins `warmup_seconds`,
  puis se prolonge jusqu'à deux secondes consécutives d'image médiane à 1 % près,
  sans compilation de shaders, au plus 30 s de plus (`warmup` dans le rapport).
  Raison : sans lui, la première mesure après le démarrage de l'éditeur était
  plus lente de 5 à 6 %.
- **Noyau de mesure commun** (`UCPerfCore.h`). Le même fichier est copié dans les
  deux plugins, qui sont livrés séparément. `Scripts\Tests\Check-PerfCoreSync.ps1`
  vérifie que les deux copies sont identiques.
- **3 tests C++ ajoutés**, ce qui porte la suite à 297 tests attendus.

## Pourquoi l'éditeur pèse plus que la scène

- **Plafond de l'éditeur.** `UEditorEngine::GetMaxTickRate` limite la boucle de
  l'éditeur, partie comprise, à la borne haute de `SmoothedFrameRateRange` : 120
  dans `BaseEngine.ini`. L'image ne peut donc pas descendre sous 8,33 ms.
  Confirmation : `stat unit` y affiche exactement 8,3334 ms, et l'outil mesure
  8,4 à 8,5 ms (temps du tour de boucle).
- **Thread de jeu de l'éditeur.** Il fait tourner toute l'interface de l'éditeur.
  Il passe de 7 à 8,5 ms dans l'éditeur à 1,0 ms dans le jeu empaqueté.
- **Appels de dessin.** 145 à 161 dans l'éditeur (interface comprise), contre 45
  dans le jeu, pour la même carte.
- **Effet sur les comparaisons.** Comme l'image est bornée par le plafond et le
  thread de jeu, ajouter 500 objets ne change pas l'image dans l'éditeur
  (« dans le bruit »), alors que le GPU (+4 %) et le rendu (+10 %) augmentent. Le
  tableau de comparaison le montre ligne par ligne. Dans le jeu empaqueté, la même
  scène donne « plus lent » (+5 %). **Pour comparer des performances, mesurer le
  jeu empaqueté.**

## Règle « limité par »

Elle s'applique aux médianes de toutes les images mesurées, dans cet ordre :
1. **Limite d'images.** Un plafond est détecté, l'image est à ±5 % de ce plafond,
   et aucun thread n'atteint 90 % de l'image.
2. **Indéterminé.** Le GPU dure plus de 1,5 fois l'image : toutes les images ne
   sont pas rendues. Cas réel : l'éditeur 5.8.4 sur Intel, image 8,4 ms pour un
   GPU à 106 ms.
3. **Carte graphique.** Le GPU occupe au moins 85 % de l'image. Le thread de rendu
   attend alors le GPU à la présentation et paraît occupé lui aussi.
4. **Thread le plus occupé.** Jeu, rendu ou GPU, s'il atteint 75 % de l'image.
5. **Indéterminé** dans les autres cas.

## Mesures (tableaux générés à partir des rapports)

### 5.8.4 — éditeur et jeu empaqueté (RTX 4060 sauf mention)

| Mesure | Fenêtre | Qualité | Image méd. / p95 / p99 (ms) | Jeu (ms) | Rendu (ms) | GPU (ms) | Appels de dessin | Limité par | Preuve |
|---|---|---|---|---|---|---|---|---|---|
| Éditeur, Reference (1re mesure) | 1920×1080 hors_ecran | mixte | 8.51 / 9.61 / 10.11 | 8.31 | 2.23 | 4.33 | 161 | game | preuves-5x/editeur |
| Éditeur, Reference | 1920×1080 hors_ecran | mixte | 8.44 / 9.48 / 10.00 | 7.10 | 2.22 | 4.32 | 145 | frame_cap | preuves-5x/editeur |
| Éditeur, Reference500 | 1920×1080 hors_ecran | mixte | 8.42 / 9.49 / 10.03 | 7.36 | 2.44 | 4.50 | 199 | frame_cap | preuves-5x/editeur |
| Éditeur, 720p bas | 1280×720 hors_ecran | bas | 8.46 / 9.42 / 9.99 | 7.02 | 1.84 | 2.82 | 129 | frame_cap | preuves-5x/editeur |
| Éditeur, parcours + stat unit | 1920×1080 hors_ecran | mixte | 8.49 / 9.49 / 10.00 | 7.28 | 2.25 | 3.40 | 153 | frame_cap | preuves-5x/editeur |
| Jeu, Reference | 1920×1080 fenetre | mixte | 4.27 / 5.75 / 5.98 | 0.98 | 4.24 | 4.04 | 45 | gpu | lot15/preuves-58/paquet-ref/game-bench-20261118T153853-0a82c6b2 |
| Jeu, Reference (2e lancement) | 1920×1080 fenetre | mixte | 4.28 / 5.70 / 5.92 | 0.98 | 4.24 | 4.04 | 45 | gpu | lot15/preuves-58/paquet-ref-bis/game-bench-20261118T153917-5e4a78c2 |
| Jeu, Reference500 | 1920×1080 fenetre | mixte | 4.48 / 4.78 / 4.96 | 1.02 | 4.47 | 4.27 | 96 | gpu | lot15/preuves-58/paquet-ref500/game-bench-20261118T153941-5b48c0fb |
| Jeu, 720p bas | 1280×720 fenetre | bas | 1.72 / 2.17 / 2.43 | 0.83 | 1.71 | 0.81 | 24 | render | lot15/preuves-58/paquet-bas720/game-bench-20261118T154005-0eb916b8 |
| Jeu, épique | 1920×1080 fenetre | epique | 6.03 / 7.46 / 7.71 | 0.99 | 6.00 | 5.81 | 45 | gpu | lot15/preuves-58/paquet-epique/game-bench-20261118T154031-9d3f7722 |
| Jeu, parcours + stat unit | 1920×1080 fenetre | mixte | 4.47 / 4.82 / 5.94 | 1.08 | 4.46 | 4.25 | 49 | gpu | lot15/preuves-58/paquet-parcours/game-bench-20261118T154055-8bf5b15e |
| Jeu, trace Insights | 1920×1080 fenetre | mixte | 4.28 / 5.75 / 5.95 | 0.98 | 4.24 | 4.05 | 45 | gpu | lot15/preuves-58/paquet-trace/game-bench-20261118T154111-b708b5ce |
| Jeu, **Intel UHD 770** | 1920×1080 fenetre | mixte | 103.65 / 109.26 / 206.96 | 1.78 | 103.31 | 101.24 | 45 | gpu | lot15/preuves-58/paquet-intel/game-bench-20261118T154128-fd78c5b2 |
| Jeu, Intel, parcours | 1920×1080 fenetre | mixte | 104.84 / 107.76 / 205.79 | 1.86 | 104.70 | 102.20 | 49 | gpu | lot15/preuves-58/paquet-intel-parcours/game-bench-20261118T154154-30a8c4ad |
| Éditeur, **Intel UHD 770** | 1920×1080 hors_ecran | mixte | 8.41 / 1000.95 / 1388.99 | 6.46 | 2.42 | 106.04 | 146 | unknown | preuves-5x/editeur-intel |

Comparaisons (5.8.4) :

| Avant → après | Image médiane (ms) | Écart | Bruit retenu | Verdict |
|---|---|---|---|---|
| Éditeur : même scène, deux mesures | 8.51 → 8.44 | -0.9 % | 0.255 ms | **dans le bruit** |
| Éditeur : Reference → Reference500 | 8.51 → 8.42 | -1.1 % | 0.255 ms | **dans le bruit** (1 avert.) |
| Jeu : même scène, deux lancements | 4.53 → 4.53 | 0.1 % | 0.045 ms | **dans le bruit** |
| Jeu : Reference → Reference500 | 4.53 → 4.76 | 5.0 % | 0.045 ms | **plus lent** (1 avert.) |
| Éditeur → jeu empaqueté | 8.51 → 4.53 | -46.8 % | 0.255 ms | **plus rapide** (2 avert.) |

Parcours de caméra, jeu 5.8.4 : segment 1 : médiane 4.46 ms, p99 5.78 ms ; segment 2 : médiane 4.48 ms, p99 6.01 ms.
Pires instants : 6.45 ms à 4.55 s (caméra -110, -859, 327) ; 6.20 ms à 5.38 s (caméra -276, -796, 369) ; 6.10 ms à 5.49 s (caméra -298, -788, 375) ; 6.07 ms à 4.36 s (caméra -72, -873, 318) ; 6.05 ms à 5.18 s (caméra -236, -812, 359).
Contrôle `stat unit` (même passage, médianes outil − stat unit) : frame_ms -0.001 ms, cpu_game_busy_ms 0.000 ms, cpu_render_busy_ms 0.000 ms, gpu_ms -0.000 ms.
Même contrôle dans l'éditeur : frame_ms 0.154 ms, cpu_game_busy_ms 0.000 ms, gpu_ms 0.000 ms.
Unreal Insights (même passage, 1869 images) : image médiane outil 4.2789 ms, Insights 4.2800 ms (écart -0.0011 ms) ; p95 5.750 / 5.756 ; p99 5.950 / 5.967. Preuve : lot15/preuves-58/paquet-trace/game-bench-20261118T154111-b708b5ce/insights-comparaison.json.
Trace : Code 777003 à l'arrêt avec la trace Insights (plantage du moteur après 'Exiting', aussi sans GameBench) : rapport et trace vérifiés à part.

Mémoire (5.8.4) :

| Mesure | Processus moy. / pic (Mo) | Vidéo locale moy. / pic / budget (Mo) | Non locale moy. (Mo) | Textures streaming / hors streaming (Mo) | Remarque |
|---|---|---|---|---|---|
| Éditeur RTX 4060 | 3159 / 3160 | 896 / 896 / 7188 | 180 | 77 / 477 | Discrete GPU: 'local' is dedicated video memory, 'non_local' is system memory used by the GPU |
| Jeu RTX 4060 | 1211 / 1213 | 660 / 660 / 7188 | 160 | 14 / 311 | Discrete GPU: 'local' is dedicated video memory, 'non_local' is system memory used by the GPU |
| Éditeur Intel UHD 770 | 3988 / 4000 | 1106 / 1116 / 15498 | 0 | 156 / 380 | Integrated GPU: 'local' is the shared system memory the OS assigns to the GPU, not dedicated VRAM |
| Jeu Intel UHD 770 | 1496 / 1517 | 822 / 825 / 15498 | 0 | 20 / 320 | Integrated GPU: 'local' is the shared system memory the OS assigns to the GPU, not dedicated VRAM |

Préchauffage (éditeur, 1re mesure) : 2.0 s, stable : true ; 2e mesure : 2.0 s, stable : true. Plafond éditeur : éditeur : SmoothedFrameRateRange, 120 i/s au plus (UEditorEngine::GetMaxTickRate, partie comprise). Taille demandée 1920×1080 : 1920×1080 (conforme).
Premier plan : jeu 0 % des images ; éditeur hors écran 0 % (0 % freinées par Unreal).

### 5.7.4 — éditeur et jeu empaqueté (RTX 4060 sauf mention)

| Mesure | Fenêtre | Qualité | Image méd. / p95 / p99 (ms) | Jeu (ms) | Rendu (ms) | GPU (ms) | Appels de dessin | Limité par | Preuve |
|---|---|---|---|---|---|---|---|---|---|
| Éditeur, Reference (1re mesure) | 1920×1080 hors_ecran | mixte | 8.52 / 9.97 / 10.99 | 8.52 | 2.17 | 4.21 | 153 | game | preuves-5x/editeur |
| Éditeur, Reference | 1920×1080 hors_ecran | mixte | 8.48 / 9.51 / 10.03 | 7.08 | 2.15 | 4.21 | 137 | frame_cap | preuves-5x/editeur |
| Éditeur, Reference500 | 1920×1080 hors_ecran | mixte | 8.42 / 9.51 / 10.04 | 7.04 | 2.28 | 4.44 | 191 | frame_cap | preuves-5x/editeur |
| Éditeur, 720p bas | 1280×720 hors_ecran | bas | 8.43 / 9.48 / 9.92 | 6.80 | 1.68 | 2.85 | 130 | frame_cap | preuves-5x/editeur |
| Éditeur, parcours + stat unit | 1920×1080 hors_ecran | mixte | 8.46 / 9.49 / 9.93 | 7.08 | 2.03 | 3.31 | 143 | frame_cap | preuves-5x/editeur |
| Jeu, Reference | 1920×1080 fenetre | mixte | 4.28 / 5.64 / 5.83 | 0.88 | 4.25 | 4.07 | 37 | gpu | lot15/preuves-57/paquet-ref/game-bench-20261118T154737-8507779a |
| Jeu, Reference (2e lancement) | 1920×1080 fenetre | mixte | 4.29 / 5.63 / 5.82 | 0.87 | 4.26 | 4.08 | 37 | gpu | lot15/preuves-57/paquet-ref-bis/game-bench-20261118T154759-a7cbb705 |
| Jeu, Reference500 | 1920×1080 fenetre | mixte | 4.51 / 4.76 / 4.91 | 0.91 | 4.51 | 4.33 | 89 | gpu | lot15/preuves-57/paquet-ref500/game-bench-20261118T154822-21518c24 |
| Jeu, 720p bas | 1280×720 fenetre | bas | 1.85 / 2.23 / 2.52 | 0.74 | 1.84 | 0.83 | 25 | render | lot15/preuves-57/paquet-bas720/game-bench-20261118T154846-9999e1c5 |
| Jeu, épique | 1920×1080 fenetre | epique | 6.09 / 7.48 / 7.68 | 0.90 | 6.06 | 5.87 | 37 | gpu | lot15/preuves-57/paquet-epique/game-bench-20261118T154909-9c907bb7 |
| Jeu, parcours + stat unit | 1920×1080 fenetre | mixte | 4.51 / 4.84 / 5.94 | 0.98 | 4.50 | 4.30 | 41 | gpu | lot15/preuves-57/paquet-parcours/game-bench-20261118T154933-c852ef8b |
| Jeu, trace Insights | 1920×1080 fenetre | mixte | 4.28 / 5.67 / 5.88 | 0.88 | 4.26 | 4.07 | 37 | gpu | lot15/preuves-57/paquet-trace/game-bench-20261118T154950-1223e670 |
| Jeu, **Intel UHD 770** | 1920×1080 fenetre | mixte | 103.59 / 107.08 / 107.69 | 1.81 | 103.49 | 101.27 | 37 | gpu | lot15/preuves-57/paquet-intel/game-bench-20261118T155007-2e313aaf |
| Jeu, Intel, parcours | 1920×1080 fenetre | mixte | 104.48 / 107.41 / 108.24 | 1.71 | 104.54 | 102.40 | 41 | gpu | lot15/preuves-57/paquet-intel-parcours/game-bench-20261118T155032-cdc6aaf7 |
| Éditeur, **Intel UHD 770** | 1920×1080 hors_ecran | mixte | 107.13 / 109.68 / 110.39 | 9.30 | 105.75 | 106.00 | 144 | gpu | preuves-5x/editeur-intel |

Comparaisons (5.7.4) :

| Avant → après | Image médiane (ms) | Écart | Bruit retenu | Verdict |
|---|---|---|---|---|
| Éditeur : même scène, deux mesures | 8.52 → 8.48 | -0.5 % | 0.481 ms | **dans le bruit** |
| Éditeur : Reference → Reference500 | 8.52 → 8.42 | -1.3 % | 0.481 ms | **dans le bruit** (1 avert.) |
| Jeu : même scène, deux lancements | 4.53 → 4.52 | -0.1 % | 0.045 ms | **dans le bruit** |
| Jeu : Reference → Reference500 | 4.53 → 4.78 | 5.6 % | 0.045 ms | **plus lent** (1 avert.) |
| Éditeur → jeu empaqueté | 8.52 → 4.53 | -46.9 % | 0.481 ms | **plus rapide** (2 avert.) |

Parcours de caméra, jeu 5.7.4 : segment 1 : médiane 4.50 ms, p99 5.88 ms ; segment 2 : médiane 4.52 ms, p99 5.96 ms.
Pires instants : 6.24 ms à 5.46 s (caméra -292, -790, 373) ; 6.17 ms à 5.61 s (caméra -322, -779, 380) ; 6.15 ms à 3.30 s (caméra 139, -883, 317) ; 6.12 ms à 3.57 s (caméra 87, -889, 311) ; 6.10 ms à 3.39 s (caméra 123, -885, 315).
Contrôle `stat unit` (même passage, médianes outil − stat unit) : frame_ms -0.003 ms, cpu_game_busy_ms 0.000 ms, cpu_render_busy_ms 0.000 ms, gpu_ms 0.000 ms.
Même contrôle dans l'éditeur : frame_ms 0.128 ms, cpu_game_busy_ms 0.000 ms, gpu_ms 0.000 ms.
Unreal Insights (même passage, 1868 images) : image médiane outil 4.2823 ms, Insights 4.2832 ms (écart -0.0009 ms) ; p95 5.666 / 5.675 ; p99 5.880 / 5.881. Preuve : lot15/preuves-57/paquet-trace/game-bench-20261118T154950-1223e670/insights-comparaison.json.

Mémoire (5.7.4) :

| Mesure | Processus moy. / pic (Mo) | Vidéo locale moy. / pic / budget (Mo) | Non locale moy. (Mo) | Textures streaming / hors streaming (Mo) | Remarque |
|---|---|---|---|---|---|
| Éditeur RTX 4060 | 2804 / 2804 | 899 / 899 / 7188 | 128 | 73 / 502 | Discrete GPU: 'local' is dedicated video memory, 'non_local' is system memory used by the GPU |
| Jeu RTX 4060 | 1348 / 1350 | 660 / 660 / 7188 | 141 | 13 / 320 | Discrete GPU: 'local' is dedicated video memory, 'non_local' is system memory used by the GPU |
| Éditeur Intel UHD 770 | 3532 / 3564 | 972 / 974 / 15498 | 0 | 151 / 406 | Integrated GPU: 'local' is the shared system memory the OS assigns to the GPU, not dedicated VRAM |
| Jeu Intel UHD 770 | 1529 / 1548 | 796 / 798 / 15498 | 0 | 19 / 329 | Integrated GPU: 'local' is the shared system memory the OS assigns to the GPU, not dedicated VRAM |

Préchauffage (éditeur, 1re mesure) : 2.0 s, stable : true ; 2e mesure : 2.0 s, stable : true. Plafond éditeur : éditeur : SmoothedFrameRateRange, 120 i/s au plus (UEditorEngine::GetMaxTickRate, partie comprise). Taille demandée 1920×1080 : 1920×1080 (conforme).
Premier plan : jeu 0 % des images ; éditeur hors écran 0 % (0 % freinées par Unreal).



Remarques sur ces mesures :
- **« Jeu (ms) »** est le temps où le thread de jeu travaille. **« Rendu »** est
  la somme sur les présentations de l'image (éditeur) ou le temps du thread de
  rendu (jeu) ; voir `cpu_render_ms_note`.
- **Qualité « mixte ».** C'est la qualité par défaut de ce projet (groupes `sg.*`
  différents). « bas » met aussi `sg.ResolutionQuality` à 50, c'est-à-dire un rendu
  3D à 50 % de la définition, d'où les 1,7 ms.
- **Premier plan.** L'éditeur de test tourne hors écran, donc jamais au premier
  plan. Unreal ne l'a pourtant pas freiné : `engine_throttled_percent` = 0, car le
  mode sans surveillance désactive ce freinage. Le jeu lancé par script n'était
  pas non plus au premier plan. Unreal ne le freine pas (`t.IdleWhenNotForeground`
  = 0), mais Windows peut le faire ; le rapport le signale dans `background.note`.
- **Intel UHD 770** : environ 104 ms par image, limité par la carte graphique,
  dans le jeu empaqueté (5.7.4 et 5.8.4) et dans l'éditeur 5.7.4. L'éditeur 5.8.4
  hors écran continue de tourner à 120 images par seconde sans rendre chaque
  image (GPU 106 ms, pics à 1 s) : la conclusion « indéterminé » le signale au
  lieu d'un faux verdict.

## Revalidation finale (5.8.4 et 5.7.4)

Après la dernière modification, tout a été rejoué sur les deux moteurs
(`lot15/run-all-final15.log`, rapports dans `lot14/final15-58/` et
`lot14/final15-57/`).

| Contrôle | UE 5.8.4 | UE 5.7.4 |
|---|---|---|
| Suite C++ complète (rendu réel) | **297/297**, 0 manquant | **297/297**, 0 manquant |
| Suites MCP (Play 13, Blueprint 8, Capture 5, Benchmark 7, Asset 10, Refusal 4, Diagnostics 6) | toutes réussies | toutes réussies |
| Sessions du lot 14 (défauts, rejeu de Claude, restes) | 63/63, 32/32, 18/18 | 63/63, 32/32, 18/18 |
| Preuves du lot 15 (éditeur, jeu, Intel, Insights) | toutes réussies (`preuves-58/`) | toutes réussies (`preuves-57/`) |
| Pont (Vitest) | 269 réussis, 1 ignoré (amont) | — |
| Liste d'outils mesurée | 14 597 caractères (toujours sous 15 000) | — |

Paquets **final57** et **final58** reconstruits par `Scripts\BuildPlugin.ps1`
(anciens : `…-avant-lot15`) : bonne version de moteur, noyau `UCPerfCore.h`
présent, pont du lot 15, pas de `node_modules`. Les jeux de test empaquetés sont
dans `UnrealClaudeBuilds\jeu57` et `jeu58` (cartes Reference et Reference500).

## Ce qui n'est pas vérifié, ou limites connues

- **Configuration Shipping.** Le mode `-GameBench` est inactif en Shipping, comme
  `-GameTest`, car le moteur n'y publie pas ses compteurs. Les mesures empaquetées
  sont faites en Development.
- **Trace Insights en 5.8.4.** Le moteur plante pendant son arrêt quand la trace
  est active : code 777003 après « Exiting ». Cela se produit aussi **sans**
  `-GameBench`, avec le scénario `Fixture.Pass` (`trace-sans-gamebench/`), et pas
  sans la trace. La mesure et la trace sont complètes : `RunGameBench.ps1`
  n'accepte ce code que dans ce cas précis, et avec un avertissement. En 5.7.4 :
  sortie normale.
- **Jeu empaqueté lancé par MCP.** L'éditeur reste ouvert et affiche ses fenêtres
  pendant la mesure. Pour une mesure sans éditeur, utiliser `RunGameBench.ps1`.
- **Plancher de bruit.** Il est fondé sur les écarts mesurés sur ce PC entre deux
  lancements d'une même scène : jusqu'à 0,35 % pour le jeu, jusqu'à 3,1 % pour
  l'éditeur. Une autre machine peut demander une autre valeur ; la règle figure
  dans chaque comparaison.
- **VSync.** Sans fréquence d'écran disponible côté moteur, un VSync actif est
  supposé à 60 Hz, et le rapport le dit. Non mesuré avec VSync actif.
- **Mémoire vidéo.** C'est celle du **processus** (DXGI), pas celle de toute la
  carte. Sur une carte intégrée, les champs « dedicated » valent 128 Mo, valeur
  donnée par le pilote.
- **Projet de test reconstruit.** Après un changement de `Build.cs`, UBT a gardé
  un ancien `Makefile.bin` : les fichiers ont été écartés (renommés
  `…avant-lot15`) dans les projets de test.

## Fichiers ajoutés ou modifiés

- **Plugin d'éditeur** :
  - `Verification/UCPerfCore.h` (noyau commun) ;
  - `Verification/BenchmarkService.*` (options, fenêtre de partie à la taille
    demandée, plafond, préchauffage, enregistrement image par image) ;
  - `Verification/PackagedBenchRunner.*` (lancement du jeu empaqueté) ;
  - `MCP/Tools/MCPTool_Benchmark.h` (nouveaux paramètres, `target`, `compare`) ;
  - `Tests/PerfCoreTests.cpp`.
- **Compagnon runtime** : `GameBenchSubsystem.*`, copie de `UCPerfCore.h`,
  `Build.cs` (RHI, RenderCore, ApplicationCore, Slate, dxgi).
- **Scripts** :
  - `Scripts/RunGameBench.ps1` ;
  - `Scripts/Tests/Check-PerfCoreSync.ps1` ;
  - `Scripts/Tests/Compare-InsightsTrace.cjs` ;
  - `Run-McpSession.ps1 -GraphicsAdapter` ;
  - sessions `perf-*.json`.
- **Pont** : description et notes de `benchmark_scene`, attente `wait:true` selon
  le nombre de passages et le préchauffage.

## Rejouer

```powershell
# Jeu empaqueté, 3 passages de 5 s, 1920 x 1080, qualité haute
.\Scripts\RunGameBench.ps1 -Executable <Paquet>\Windows\UCVerificationGame.exe -Map /Game/Maps/Reference -Seconds 5 -Runs 3 -Quality haut
# Même chose avec une trace Insights, puis comparaison avec l'outil
.\Scripts\RunGameBench.ps1 -Executable <...> -Map /Game/Maps/Reference -Runs 1 -Seconds 8 -Trace
```

Par MCP :

```json
{"operation":"start","map":"/Game/Maps/Reference","runs":3,"seconds":5,"wait":true}
{"operation":"start","map":"/Game/Maps/Reference","target":"package","package":"D:/Paquet/Windows/MonJeu.exe","runs":3,"wait":true}
{"operation":"compare","before":"<request_id>","after":"<request_id ou chemin .json>"}
```
