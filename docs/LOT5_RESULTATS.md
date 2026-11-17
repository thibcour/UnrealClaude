# Lot 5 — Mesures de performance

État du 17 novembre 2026 : service et adaptateur RHI compilés en 5.7.4;
**sept vérifications MCP réelles réussies sur RTX 4060 / D3D12**. Le test C++
Percentiles avait également réussi dans la suite globale. Les séries brutes
permettent de recalculer les statistiques et sont conservées avec le rapport.

Preuve : `lot0-validation/mcp-benchmark-real-57/mcp-editor-60e0629ca8ff46c8901327951d8bada2/mcp-tests.json`.
Le fichier samples.json dans ce dossier est copié depuis le rapport du moteur.
Scène : carte de référence minimale, point de départ reproductible; fenêtre de
rendu hors écran 1014×550, VSync0, t.MaxFPS0. Stabilisation2s, mesure3,007s.

| Série réellement lue | Échantillons | Médiane | p95 | p99 | Pire |
|---|---:|---:|---:|---:|---:|
| Intervalle entre fins d'images éditeur, ms |350|8,511|10,023|11,021|18,370|
| Compteur thread jeu GGameThreadTime, ms |350|8,011|9,750|11,115|17,929|
| Compteur thread rendu GRenderThreadTime, ms |273|0,0004|0,00104|0,001828|0,0023|
| Compteur GPU, ms |273|2,143|2,717|2,844|2,926|
| Triangles comptés par RHI |292|3039|3051|3051|3051|
| Appels de rendu comptés par RHI |292|140|141|141|141|

**Interprétation limitée au protocole.** La scène est très petite et ces chiffres
ne prédisent pas les performances d'un jeu. Les séries CPU/GPU/RHI sont asynchrones
et leurs nombres d'échantillons diffèrent; elles ne décrivent pas une même image
appariée. La lecture du thread de rendu est particulièrement faible ici. Le code
5.7.4 de SlateRHIRenderer met GRenderThreadTime à jour lors des présentations des
vues; ce compteur n'additionne pas tous les travaux des workers de rendu ni du
thread RHI. Il faut une trace pour expliquer cette valeur, pas l'interpréter comme
le coût CPU total de tout le rendu. Cette comparaison avec Unreal Insights reste
non vérifiée. Les unités/conversions employées sont celles de stat unit dans
Engine/Private/UnrealClient.cpp.

## Complément du 17 novembre 2026 : explication du compteur de rendu

**Cause, lue dans les sources 5.7.4 puis mesurée.**
`SlateRHIRenderer::PresentWindow_RenderThread` calcule `GRenderThreadTime` à
**chaque présentation de fenêtre** : temps écoulé depuis la présentation précédente
(un seul horodatage partagé par toutes les fenêtres) moins le temps d'attente du
thread de rendu depuis cette présentation. Quand l'éditeur présente plusieurs
fenêtres par image, la valeur lue une fois par image (celle de `stat unit`) ne
couvre que le petit intervalle entre les deux dernières présentations.

**Mesure ajoutée** (`BenchmarkService.*`), sans modifier la série existante :

- `presents_per_frame` : nombre de présentations Slate par image, compté sur le
  thread de rendu via `OnBackBufferReadyToPresent` (délégué thread-safe; le rappel
  ne garde qu'un état partagé, jamais le service ni un UObject);
- `cpu_render_busy_sum_ms` : somme de `GRenderThreadTime` sur toutes les
  présentations de l'image = temps actif du thread de rendu sur toute l'image,
  attentes exclues (décalée d'une présentation, mêmes intervalles au total);
- `render_counter_note` dans le rapport explique les deux séries.

Ni l'une ni l'autre n'inclut les workers de rendu parallèles ni le thread RHI.

| Essai réel (RTX 4060, même protocole) | Présentations/image | `cpu_render_busy_ms` (stat unit) | `cpu_render_busy_sum_ms` | GPU | Image |
|---|---:|---:|---:|---:|---:|
| Sans HUD | 3 (toujours) | 0,0003 | **2,34** (p95 3,09) | 2,92 | 8,53 |
| Avec HUD `stat unit, stat rhi` | 4 | 0,0003 | **3,20** | — | — |

Preuves : `lot0-validation/mcp-benchmark-presents-57/mcp-editor-70799657913643f782738052576cfb12/`
et `lot0-validation/mcp-benchmark-hud-57/mcp-editor-d0ac90f38dda47169b953a47dbeea4de/`
(7/7 contrôles chacun; nouvelles séries incluses dans le recalcul des centiles
depuis les données brutes). Compilation : `benchmark-presents-build-57.log`.

Ce n'est pas une trace Unreal Insights : c'est la même grandeur que le moteur
calcule, additionnée sur toute l'image. Une comparaison avec Insights reste à faire
si une mesure plus fine (workers, RHI) est nécessaire.

## Complément : HUD utilisateur concurrent

Le lanceur accepte maintenant `-EditorStatCommands 'stat unit, stat rhi'` (seules des
commandes `stat <groupe>` sont admises) pour démarrer l'éditeur avec un HUD actif.
Résultat réel : 7/7; le service **détecte** le HUD RHI existant (« Existing RHI HUD
aggregates; its history window is unchanged ») et **n'envoie aucune commande
`stat`** (journal : seules les deux commandes de l'utilisateur), donc ne modifie pas
son affichage. Le HUD **change la mesure** : une présentation de plus, triangles
7 108 au lieu de 3 039, appels 176 au lieu de 140 (moyennes de la fenêtre
d'historique du HUD), rendu cumulé 3,2 ms au lieu de 2,3. Les mesures avec et
sans HUD ne doivent pas être comparées.

## Ce qui fonctionne et a été testé

1. Refus d'ouvrir implicitement une autre carte.
2. Mesure réelle des durées et compteurs sur la carte connue.
3. Recalcul indépendant des médiane/p95/p99/pire de toutes les séries depuis les
   données brutes : égalité à moins de 1e-6.
4. Arrêt de la seule partie créée par le benchmark.
5. Refus d'une capture concurrente; annulation et libération du verrou.
6. Conservation d'une partie déjà démarrée par un autre outil.
7. Annulation immédiate sans démarrage tardif de PIE.

## Source des triangles et appels

FRHICounterSampler lit les copies publiées sur le thread jeu par le système de
statistiques public d'Unreal : CountersAggregate, STAT_RHITriangles et
STAT_RHIDrawPrimitiveCalls. GetStatData ne suffit pas car il indexe un autre
ensemble. Les globals modifiés par le thread RHI ne sont pas lus directement.
Les primitives ne sont pas assimilées à des triangles.

Sur un éditeur sans groupe HUD actif, un consommateur virtuel active RHI avec
une fenêtre d'une image de statistiques, sans afficher le HUD ni changer la
liste des statistiques des vraies vues. Il retire ses délégués et désactive sa
participation à la fin/annulation. Un consommateur RHI déjà présent reste actif.
Si d'autres groupes sont actifs sans RHI, le service conserve leur réglage global
et annonce le compteur indisponible, avec la raison. Si RHI existait déjà, son
agrégation est lue sans changer sa fenêtre d'historique. Le cas HUD utilisateur
concurrent est vérifié par l'essai avec `-EditorStatCommands` (voir complément).

Les valeurs portent sur le processus éditeur et les passes comptées par le RHI.
La géométrie générée ou indirecte sur GPU, notamment Nanite, peut être incomplète
avec ces compteurs. Le rapport le dit. Les statistiques absentes ont available
false; elles ne sont pas remplacées par des zéros inventés.

## Utilisation, fichiers et vérification

unreal_benchmark_scene : start/status/cancel. Ouvrir la carte de référence avant
le départ; 1..30s de stabilisation, 1..120s de mesure. Interroger request_id jusqu'à
completed, puis contrôler passed et les capacités disponibles. Résultats dans
Saved/UnrealClaude/Benchmarks : result.json et samples.json. Ce dernier porte
samples_are_paired false. Les limites, carte, moteur, adaptateur, RHI, réglages
bruts et taille de vue sont enregistrés.

```json
{"operation":"start","map":"/Game/Maps/Reference","seconds":20,"warmup_seconds":5}
```

Compilation et essai automatique :

```powershell
.\Scripts\BuildPlugin.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -PackagePath 'C:\UEBuilds\Plugin-neuf' -ReportRoot 'C:\UEBuilds\Rapports'
.\Scripts\TestMcpEditor.ps1 -Suite Benchmark -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -ProjectPath 'C:\Users\thiba\Game\UCValidation\UE57-00046735\UCVerificationGame.uproject' -NodeExecutable 'C:\Program Files\nodejs\node.exe' -BridgeDirectory 'CHEMIN_DU_FORK\UnrealClaude\Resources\mcp-bridge' -ReportRoot 'C:\UEBuilds\MCP'
```

Le Node de la commande est à adapter; les essais réels utilisent le Node24.22.1
embarqué dans le runtime Codex. Attendu : sept contrôles réussis, code0, données
brutes et résultats structurés. Compilations réelles : benchmark-rhi-build-57.json
et benchmark-lifecycle-build-57.json dans lot0-validation.
Fichiers : Private/Verification/BenchmarkService.*, RHICounterSampler.*, outil
MCPTool_Benchmark.h et Scripts/Tests/McpBenchmarkChecks.mjs.

## Non vérifié pour ce lot

Carte Intel réelle, comparaison au jeu empaqueté, traces Insights (workers et thread RHI), charges Nanite.
Le HUD concurrent est vérifié (complément ci-dessus). Une qualité graphique ou une résolution différente
constitue un protocole différent; les résultats ne doivent pas être mélangés.

## Texte court pour le README

benchmark_scene mesure une scène PIE et conserve les données brutes, les centiles
et les réglages du protocole. CPU/GPU et compteurs RHI sont vérifiés sur RTX4060
par sept cas MCP; leurs limites, l'asynchronisme et les compteurs indisponibles
sont explicites. La mesure du processus éditeur demande une interprétation adaptée.