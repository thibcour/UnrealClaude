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
| 1. Pas de référence d’image si la partie échoue ; `-UpdateBaseline` refusé | **Oui**, jeu 5.8.4 | `poser-ailleurs` sur `refs-vides` : « pas de référence, non créée (partie en échec) », code 1, **0 fichier** créé ; avec `-UpdateBaseline` : « MISE À JOUR REFUSÉE — la partie a échoué (résultat attendu manqué) », 0 fichier. Capture uniforme et absence de rapport : aussi sur le vrai jeu (voir « Suite du lot 18 »). |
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

## Suite du lot 18 : points restés ouverts, vérifiés ensuite

Preuves : `preuve-suite\`, `preuve-jeu57\`, `automation57-final\`, `paquet57\`.

- **Capture uniforme, vrai jeu 5.8.4** (`Tests\VerificationGame\Scenarios\capture-uniforme.json`) :
  vue sous le sol, champ de 1° → écart de luminance 2,02 (seuil 3), « image uniforme »,
  `--update-baseline` refusé (« la partie a échoué (capture uniforme) »), code 1,
  **0 fichier** créé, pas d’historique. Une première vue collée au sol donnait 3,05 :
  elle n’était pas uniforme, et le seuil a été laissé tel quel.
- **Jeu sans rapport, vrai jeu 5.8.4** (`carte-inexistante.json`) : le jeu ne trouve pas la
  carte et quitte avec le code **0** sans écrire de rapport. Verdict « aucun rapport du jeu
  (la sortie du processus seule ne suffit pas) », mise à jour des références refusée,
  performance « non mesurée », acceptation refusée, code 1, **0 fichier** créé.
- **Suite C++ en 5.7.4** : **300/300**, sur le code final (`automation57-final`).
- **Jeu 5.7.4 réempaqueté** (`jeu57-lot18`, BuildCookRun réussi). Sur ce jeu :
  `poser-une-sphere` → références et première mesure créées, code 0. Le passage suivant
  est identique et stable (−0,66 %), code 0. `poser-ailleurs` avec `--update-baseline`
  → refusé, 0 fichier, code 1. `capture-uniforme` → refusé, 0 fichier, code 1. Aucun
  processus du jeu ne reste ouvert.

Constat : la signature du jeu 5.7.4 est **la même** que celle du jeu 5.8.4 (même carte,
pilote, RHI, qualité et fenêtre). La version du moteur n’en fait pas partie : des références
5.8.4 seraient donc comparées telles quelles à un jeu 5.7.4. C’est sans effet ici, car
chaque scénario a son propre dossier de références.

## Tests

- C++ 5.8.4 : **300/300** (nouveau : `UnrealClaude.LevelPath.Normalize`), sur le code final.
- C++ 5.7.4 : **300/300**, sur le code final (suite du lot).
- Pont : **314 réussis**, 1 ignoré (nouveau fichier `tests/unit/game-scenario.test.js`,
  19 tests : refus sur partie ratée, première mesure, codes de sortie, signature et autre
  machine, dossiers uniques, champs inconnus, entrée MCP).
- Compilation 5.7.4 et 5.8.4 : réussie, sans avertissement.
- Liste d’outils MCP : **15 576 caractères** (limite 18 000) avec le domaine `gametest`.

## Ce qui n’est pas vérifié

- **Une vraie seconde machine** : l’autre machine est simulée en changeant le pilote dans
  des signatures copiées. Le calcul de la signature, lui, vient du vrai jeu.
- Le délai dépassé (le lanceur arrête alors seulement l’arbre de son propre processus) n’est
  essayé dans ce lot ni sur un vrai jeu bloqué, ni par un test du pont.
- Appel MCP : prouvé avec le lanceur de sessions du projet, pas depuis Claude Code (absent de
  ce PC). Un passage avec mesure dure environ 40 s : un client MCP avec un délai plus court
  que cela couperait l’appel.
- La qualité appliquée pendant la capture est celle du jeu (`res0`, résolution réduite) :
  elle fait partie de la signature, mais n’est pas imposée comme pour la mesure.
