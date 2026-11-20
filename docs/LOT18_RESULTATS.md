# Lot 18 : test du jeu plus sûr, et lançable par le pont MCP (résultats)

20 novembre 2026, à partir de 7ad60a0. Essais réels sur le jeu empaqueté **5.8.4**
(`jeu58`, réempaqueté avec le compagnon runtime du lot 18, RTX 4060, pilote 621.01) et
l’éditeur 5.8.4 ; plugin compilé en **5.7.4**. Preuves : `lot0-validation\lot18\`
(chemins ci-dessous relatifs à ce dossier ; preuve finale du lanceur dans `preuve`).

## Architecture

Le lanceur est désormais en **Node**, dans le pont : `game-scenario.js`. Il lance lui-même le
jeu (capture `UC.Capture`, mesure `-GameBench`, mêmes arguments et contrôles que
`RunGameTest.ps1` / `RunGameBench.ps1`) et n’arrête que l’arbre de **son** processus
(`taskkill /PID <le sien> /T`). Trois portes d’entrée, un seul code :

- `Scripts\RunGameScenario.mjs` (ligne de commande Node, mêmes options) ;
- `Scripts\RunGameScenario.ps1` (mêmes paramètres qu’au lot 17, plus `-AddMachineBaseline`) : appelle le `.mjs` ;
- le pont MCP : `unreal_ue {domain:"gametest", operation:"scenario", params:{…}}`, exécuté par
  le pont, éditeur ouvert ou non (`game-scenario-tool.js`).

`CompareImages.mjs` et `PerfHistory.mjs` gardent leurs commandes ; leur code vient du même
module. `RunGameTest.ps1` et `RunGameBench.ps1` sont inchangés.

## Points demandés

| Point | Vérifié | Preuve |
|---|---|---|
| 1. Pas de référence d’image si la partie échoue ; `-UpdateBaseline` refusé | **Oui**, jeu 5.8.4 | `poser-ailleurs` sur `refs-vides` : « pas de référence, non créée (partie en échec) », code 1, **0 fichier** créé ; avec `-UpdateBaseline` : « MISE À JOUR REFUSÉE — la partie a échoué (résultat attendu manqué) », 0 fichier. Capture uniforme et absence de rapport : tests du pont. |
| 2. Pas de mesure acceptée si la partie échoue ; `--accept` refusé ; première mesure référence seulement si tout réussit | **Oui**, jeu 5.8.4 | `poser-ailleurs` + mesure + `-AcceptPerformance` : « non mesurée (partie en échec) », « ACCEPTATION REFUSÉE », historique **2 → 2 lignes**. Première mesure non acceptée quand les images échouent : test du pont. |
| 3. Rapport toujours écrit ; codes 2 / 1 / 0 | **Oui**, jeu 5.8.4 | exécutable inexistant → `rapport.json` + `resume.txt` + `GAME_SCENARIO_REPORT=`, **code 2** ; scénario invalide → code 2 ; partie en échec → 1 ; réussite → 0. Chaque étape (partie, images, mesure, historique) est gardée : une erreur d’outil donne 2 avec rapport. |
| 4. Références par machine | **Oui**, signature réelle ; autre machine **simulée** | Chaque référence a son `<nom>.png.signature.json` (carte, pilote, RHI, qualité, fenêtre, taille) ; chaque ligne d’historique sa `signature`. Références copiées avec un autre pilote (595.02) : « RÉFÉRENCE D’UNE AUTRE MACHINE — pilote 595.02 → 621.01 » pour les images **et** la performance, code 1 ; `-AddMachineBaseline` → « référence créée pour cette machine » (`machines\NVIDIA-GeForce-RTX-4060-…\`), code 0 ; passage suivant sans option → identique, stable, code 0. |
| 5. `save_as` : noms normalisés | **Oui**, 5.8.4 et 5.7.4 | `save_path:"/Game/Maps/Lot18Copie.Lot18Copie"` → `current_map:"/Game/Maps/Lot18Copie"` ; puis `"/game/maps/lot18copie"` reconnu comme la même carte (« same map as the one open »). `Reference.umap` identique octet par octet. Test C++ `UnrealClaude.LevelPath.Normalize`. |
| 6. `asset delete` : ramasse-miettes, seconde tentative, registre vérifié | **Oui**, 5.8.4 et 5.7.4 | 5.8.4, carte ouverte juste avant (le cas qui échouait au lot 17) : `deleted:true`, `asset_registry:{asset_known:false, package_loaded:false, file_present:false, retried_after_garbage_collection:true, second_attempt:"fichier orphelin supprimé (paquet déjà déchargé)"}`, `.umap` absent. 5.7.4 : réussi du premier coup, registre vérifié aussi (`retried…:false`). |
| 7. Lancement sans PowerShell | **Oui**, jeu 5.8.4 | `node RunGameScenario.mjs` : réussi, code 0. **Par le protocole MCP**, pont seul en stdio et sans éditeur (`Mcp-Session.mjs`, `preuve\mcp-session.json`) : scénario invalide → `exit_code 2` ; partie en échec avec `update_baseline` → `exit_code 1`, 0 fichier écrit ; passage normal → `exit_code 0`, images identiques, performance stable (41 s). |
| 8. Dossier unique, `window` documenté, champs inconnus | **Oui** | Deux passages dans la même seconde : `20261120-091936` et `20261120-091936-2`. `window` décrit dans l’aide de `RunGameScenario.ps1` et validé (entiers 320..7680 × 240..4320). Scénario avec `couleur`, `captures[0].zoom`, `bench.secondes` : trois avertissements, verdict inchangé. |

## Défaut trouvé pendant le lot, et corrigé

**Le lanceur Node restait parfois bloqué après avoir écrit son rapport** (1 passage sur 3,
jamais le jeu : aucun de ses processus ne restait). Node attendait sans fin, avec 5 fils
en attente. Cause : le lanceur continuait dès l’événement `exit` du jeu, puis appelait
`process.exit` pendant que Node fermait encore la poignée de ce processus. Correction :
attendre l’événement `close`, et laisser Node se terminer de lui-même (`process.exitCode`).
Vérifié : **10 passages sur 10** sans blocage, puis toute la preuve finale.

## Tests

- C++ 5.8.4 : **300/300** (nouveau : `UnrealClaude.LevelPath.Normalize`), sur le code final.
- Pont : **314 réussis**, 1 ignoré (nouveau fichier `tests/unit/game-scenario.test.js`,
  19 tests : refus sur partie ratée, première mesure, codes de sortie, signature et autre
  machine, dossiers uniques, champs inconnus, entrée MCP).
- Compilation 5.7.4 et 5.8.4 : réussie, sans avertissement.
- Liste d’outils MCP : **15 576 caractères** (limite 18 000) avec le domaine `gametest`.

## Ce qui n’est pas vérifié

- **Une vraie seconde machine** : l’autre machine est simulée en changeant le pilote dans
  des signatures copiées. Le calcul de la signature, lui, vient du vrai jeu.
- La capture uniforme et le jeu sans rapport sont vérifiés par les tests du pont (faux jeu),
  pas par un vrai jeu cassé.
- La suite C++ n’a pas été rejouée en 5.7.4 (compilation et session `save_as` / suppression
  seulement).
- Le jeu 5.7.4 n’a pas été réempaqueté.
- Appel MCP : prouvé avec le lanceur de sessions du projet, pas depuis Claude Code (absent de
  ce PC). Un passage avec mesure dure environ 40 s : un client MCP avec un délai plus court
  que cela couperait l’appel.
- La qualité appliquée pendant la capture est celle du jeu (`res0`, résolution réduite) :
  elle fait partie de la signature, mais n’est pas imposée comme pour la mesure.
