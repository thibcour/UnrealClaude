# Lot 14 : corriger les défauts vus par Claude, puis simplifier l'usage par une IA

État au 18 novembre 2026. Point de départ : l'essai réel de Claude
(`C:\Users\thiba\Game\UCValidation\ESSAI_CLAUDE_2026-11-18.md`). Les chemins de
preuves sont relatifs à `lot0-validation/lot14/` (dossier
`…\01a1e0d0-…\lot0-validation`). Toutes les mesures ont été prises avec un
éditeur **en français** (`-culture=fr`), par le vrai pont MCP (stdio), comme
Claude Code l'utilise.

## En bref, pour un non-développeur

- Les 8 défauts trouvés par Claude sont corrigés et prouvés par de vrais essais,
  sauf les accents (A5) : **pas reproduits** côté plugin/pont ; une vérification
  automatique est ajoutée à chaque réponse (voir plus bas).
- Une modification (poser, régler, déplacer, supprimer) prend maintenant
  **environ 30 ms au lieu de 2 s**.
- La liste des outils que l'IA reçoit à chaque échange est **deux fois plus
  courte** ; l'aide détaillée d'un outil s'obtient à la demande.
- Les longues actions (partie, capture, mesure, tests) se font **en un seul
  appel** avec `wait: true`.
- Nouveaux outils : `unreal_batch` (plusieurs actions annulables d'un bloc) et
  `unreal_save_level`.
- Rien n'a été renommé ni retiré : les anciens appels fonctionnent toujours.

## Partie A — défauts

| # | Défaut vu par Claude | Correction | Preuve réelle | État |
|---|---|---|---|---|
| A1 | `set_property StaticMeshComponent.StaticMesh` répond « succès » mais rien n'apparaît | Valeur préparée dans un tampon, puis `SetStaticMesh` (ou `PreEditChange`/`PostEditChangeProperty`), `MarkRenderStateDirty`, puis **relecture** : si la valeur relue diffère, c'est une **erreur**, jamais un succès. Chemin d'asset inexistant → erreur. | Session `verif-defauts-b` : colonne posée, cylindre réglé, capture cadrée sur l'objet, puis même cadrage sans l'objet : **analyse automatique des pixels « visible »** (`colonne_visible`) et **contrôle négatif « non visible »** sur deux images sans l'objet (`controle_negatif`). Images copiées dans le dossier de session. | Corrigé |
| A2 | Chaque modification prend 2,0 s | Attente fixe trouvée : le pont attendait l'intervalle complet (2 s) avant le premier contrôle d'état de la tâche. Le contrôle commence à 15 ms et double jusqu'à 2 s. | 20 modifications : voir tableau avant/après | Corrigé |
| A3 | `unreal_get_project_context` : « Untitled_0 », 2 acteurs, 0 Blueprint, 0 asset | Le contexte (calculé au démarrage, avant le chargement de la carte et du registre d'assets) est recalculé à chaque appel ; le registre est parcouru s'il est encore en chargement. | `contexte_projet` : niveau Reference, acteurs, assets et Blueprints réels | Corrigé |
| A4 | `unreal_get_output_log` lit un vieux journal | Lit d'abord le journal **réellement écrit** par l'éditeur (`-abslog` compris), après vidage du tampon. | `journal_bonjour` : `log_file` = journal de la session en cours ; contient « LogBlueprintUserMessages: [Essai_Bonjour] Bonjour » | Corrigé |
| A5 | Accents cassés (« �v�nement BeginPlay ») | **Non reproduit.** Le serveur envoie `application/json;charset=utf-8` (vérifié dans le code du moteur 5.8.4) et lit les requêtes en UTF-8 ; le pont transmet de l'UTF-8. Ajout : chaque réponse de chaque session est contrôlée (caractère U+FFFD ou UTF-8 lu en Latin-1 = échec). | Éditeur en français : « Événement BeginPlay » intact dans `get_nodes`, « Serveur connecté » intact dans le journal ; **0 caractère cassé** dans toutes les réponses des sessions 5.7.4 et 5.8.4. | Pas un défaut du pont : le contre-essai de Claude a confirmé que les « � » venaient de sa console Windows. |
| A6 | `get_nodes` rend `node_id: ""` pour les évènements | Repli sur le `NodeGuid` du nœud (déjà accepté par `connect_pins`). | BeginPlay → PrintString relié **par identifiant**, compilé, partie lancée : « Bonjour » lu dans le journal (A4). | Corrigé |
| A7 | Noms de chemin incohérents | `asset_path` accepté partout comme alias de `blueprint_path` / `object_path` (y compris dans les tâches longues) ; `blueprint create` accepte un seul `asset_path` ; doc `unreal_ue` corrigée. | `bp_creer_alias`, `bp_compiler_alias`, `texte_asset_alias` ; tests C++ `UnrealClaude.MCP.ParamHelp.Aliases` | Corrigé |
| A8 | Le libellé reste « StaticMeshActor » | Le nom demandé devient aussi le libellé (`SetActorLabel`). | `pose_colonne` / `lot_echec_verif` : `label` = nom demandé | Corrigé |

## Partie B — simplifications

| # | Demande | Ce qui existe maintenant | Preuve |
|---|---|---|---|
| B1 | Actions qui attendent elles-mêmes | `wait: true` (+ `timeout_seconds`) sur `play_session`, `capture_board`, `benchmark_scene`, `automation_run` ; le pont interroge `status` jusqu'à la fin. Sans `wait`, le mode reçu + `status` est inchangé. Délai dépassé → erreur qui donne le `request_id`. | Rejeu : partie 3 s, mesure 5 s, captures en un appel chacune ; tests du pont `lot14.test.js` |
| B2 | Réponses courtes par défaut | `detail: "court"` (défaut) ou `"complet"` sur `blueprint_text` read, `asset_text` (propriétés différentes des valeurs par défaut ; export : fichier + comptes), `blueprint_query` get_nodes (identifiant, titre, graphe, liens). | Tableau avant/après ; suites MCP Asset et Blueprint vérifient les deux formes |
| B3 | Liste d'outils plus courte | Descriptions courtes, notes de paramètres courtes, annotations égales aux valeurs MCP par défaut omises. Aide complète : `unreal_get_ue_context { tool: "<nom>" }` (`"ue"` pour le routeur). | Tableau avant/après ; `doc_outil`, `doc_routeur` |
| B4 | Erreurs actionnables | Ex. « operation manquante : export, read, manifest, export_all » ; « operation « lire » inconnue : … » ; « asset_path manquant : … ». L'erreur reste une erreur. | `erreur_sans_operation`, `erreur_operation_inconnue` ; test C++ `ParamHelp.ExplainError` |
| B5 | `spawn_actor` avec `mesh` et `material` | `mesh` seul suffit (StaticMeshActor) ; maillage/matériau chargés avant la pose et relus ; échec → l'objet est retiré. | `pose_mesh_un_appel`, rejeu `pose_colonne` |
| B6 | `unreal_batch` | 1 à 100 actions spawn / set_property / move / delete, une seule transaction annulable. Un échec annule tout, **vérifie** que les acteurs et transformations sont revenus à l'identique, et nomme l'action fautive. Refusé si une autre transaction est ouverte. | `lot_ok` (3 actions), `lot_echec` (« Action 2 échouée … Tout le lot a été annulé », `restored: true`), `lot_echec_verif` (Essai_Lot_B absent, Essai_Lot_A resté à x = 650) |
| B7 | Cadrer un objet ; avant/après | Vue `{actor_name, angle: dessus\|face\|cote\|trois_quarts, distance}` calculée depuis les bornes de l'objet ; `same_as: <request_id>` reprend exactement les vues, la taille d'image et le préchauffage, et rend `pairs [{before, after}]`. | `capture_avec` / `capture_sans` / `capture_sans_2`, rejeu `capture_colonne` |
| B8 | `save_level` | Enregistre le niveau ouvert ; refusé pendant une partie ou pour une carte jamais enregistrée ; vérifie que le paquet n'est plus « modifié ». | `enregistrer_niveau` (`dirty_after: false`) |
| B9 | Carte de référence éclairée | Test de fixture `UCFixture.LightReferenceMap` (rejouable) : sol, ciel (SkyAtmosphere), lumière de ciel, soleil nommé FixtureSun. Appliqué aux projets 5.7.4 et 5.8.4 ; les cartes neuves l'ont d'office. Suites dépendantes rejouées (Capture, Asset, Benchmark). | `fixture57/`, `fixture58/` ; captures lisibles |

### Avant / après (UE 5.8.4, éditeur en français)

| Mesure | Avant | Après | Preuve après |
|---|---|---|---|
| Durée moyenne d'une modification (20 actions) | 2024 ms (min 2016, max 2033) | 32 ms (min 24, max 42) | verif-defauts-b, modif_01…20 |
| Liste des outils | 31678 car. | 14555 car. | rejeu, outils |
| Outil unreal_ue dans la liste | 5791 car. | 2605 car. | rejeu, outils |
| Lecture texte d'un Blueprint vide | 16520 car. (23 856 dans l'essai de Claude) | 568 car. (court) ; 16565 car. (complet) | rejeu, bp_vide_* |
| get_nodes d'un Blueprint neuf | 1429 car., node_id vide | 465 car., node_id rempli | rejeu, bp_noeuds |
| Capture (une vue) | reçu + suivi de status, 2024 ms | 1 appel (wait:true), 227 ms pour 2 vues | rejeu, capture_colonne |
| Contexte projet | « Untitled_0 », 2 acteurs (essai de Claude) | Level: Reference | verif-defauts-b, contexte_projet |

### C1 — rejeu de la session de Claude, UE 5.8.4

| # | Appel | Outil | Durée (ms) | Taille (car.) | Réussi |
|---|---|---|---|---|---|
| 1 | outils | #list_tools | 38 | 14555 | oui |
| 2 | etat | status | 10 | 473 | oui |
| 3 | contexte_projet | get_project_context | 19 | 489 | oui |
| 4 | pose_colonne | spawn_actor | 47 | 229 | oui |
| 5 | pose_lampe | spawn_actor | 40 | 166 | oui |
| 6 | reglage_maillage | set_property | 24 | 141 | oui |
| 7 | reglage_lampe | set_property | 32 | 135 | oui |
| 8 | deplacement | move_actor | 34 | 173 | oui |
| 9 | capture_colonne | capture_board | 227 | 1342 | oui |
| 10 | cacher_colonne | move_actor | 31 | 176 | oui |
| 11 | capture_sans_colonne | capture_board | 217 | 1923 | oui |
| 12 | remettre_colonne | move_actor | 33 | 173 | oui |
| 13 | colonne_visible_34 | #pixels | 41 | 0 | oui |
| 14 | colonne_visible_dessus | #pixels | 24 | 0 | oui |
| 15 | partie_3s_demarrer | play_session | 187 | 376 | oui |
| 16 | partie_3s_attendre | play_session | 3625 | 400 | oui |
| 17 | partie_3s_arreter | play_session | 110 | 378 | oui |
| 18 | mesure_5s | benchmark_scene | 6721 | 3460 | oui |
| 19 | bp_creer | ue | 37 | 238 | oui |
| 20 | bp_vide_exporter | blueprint_text | 46 | 681 | oui |
| 21 | bp_vide_court | blueprint_text | 41 | 568 | oui |
| 22 | bp_vide_complet | blueprint_text | 26 | 16565 | oui |
| 23 | bp_variable | ue | 46 | 211 | oui |
| 24 | bp_noeuds | ue | 32 | 465 | oui |
| 25 | bp_noeud_print | ue | 48 | 1178 | oui |
| 26 | bp_relier | ue | 50 | 331 | oui |
| 27 | bp_compiler | verification_diagnostics | 45 | 134 | oui |
| 28 | bp_exporter | blueprint_text | 33 | 748 | oui |
| 29 | bp_lire | blueprint_text | 41 | 635 | oui |
| 30 | bp_supprimer | ue | 230 | 119 | oui |
| 31 | journal | get_output_log | 59 | 2312 | oui |
| 32 | nettoyage | batch | 41 | 195 | oui |

Total : 32 appels, 32 réussis, 12588 ms de bout en bout (lancement du pont compris).

### C1 — rejeu de la session de Claude, UE 5.7.4

| # | Appel | Outil | Durée (ms) | Taille (car.) | Réussi |
|---|---|---|---|---|---|
| 1 | outils | #list_tools | 47 | 14555 | oui |
| 2 | etat | status | 11 | 473 | oui |
| 3 | contexte_projet | get_project_context | 19 | 489 | oui |
| 4 | pose_colonne | spawn_actor | 55 | 229 | oui |
| 5 | pose_lampe | spawn_actor | 40 | 166 | oui |
| 6 | reglage_maillage | set_property | 39 | 141 | oui |
| 7 | reglage_lampe | set_property | 33 | 135 | oui |
| 8 | deplacement | move_actor | 25 | 173 | oui |
| 9 | capture_colonne | capture_board | 216 | 1342 | oui |
| 10 | cacher_colonne | move_actor | 33 | 176 | oui |
| 11 | capture_sans_colonne | capture_board | 213 | 1923 | oui |
| 12 | remettre_colonne | move_actor | 32 | 173 | oui |
| 13 | colonne_visible_34 | #pixels | 38 | 0 | oui |
| 14 | colonne_visible_dessus | #pixels | 23 | 0 | oui |
| 15 | partie_3s_demarrer | play_session | 170 | 376 | oui |
| 16 | partie_3s_attendre | play_session | 3670 | 400 | oui |
| 17 | partie_3s_arreter | play_session | 127 | 377 | oui |
| 18 | mesure_5s | benchmark_scene | 6700 | 3307 | oui |
| 19 | bp_creer | ue | 35 | 238 | oui |
| 20 | bp_vide_exporter | blueprint_text | 24 | 681 | oui |
| 21 | bp_vide_court | blueprint_text | 33 | 568 | oui |
| 22 | bp_vide_complet | blueprint_text | 35 | 16567 | oui |
| 23 | bp_variable | ue | 30 | 211 | oui |
| 24 | bp_noeuds | ue | 25 | 465 | oui |
| 25 | bp_noeud_print | ue | 45 | 1178 | oui |
| 26 | bp_relier | ue | 43 | 331 | oui |
| 27 | bp_compiler | verification_diagnostics | 38 | 134 | oui |
| 28 | bp_exporter | blueprint_text | 33 | 748 | oui |
| 29 | bp_lire | blueprint_text | 33 | 635 | oui |
| 30 | bp_supprimer | ue | 182 | 119 | oui |
| 31 | journal | get_output_log | 17 | 2241 | oui |
| 32 | nettoyage | batch | 38 | 195 | oui |

Total : 32 appels, 32 réussis, 12442 ms de bout en bout (lancement du pont compris).

Vérification des défauts UE 5.8.4 : 63/63 étapes réussies, 0 caractère cassé dans toutes les réponses.
Vérification des défauts UE 5.7.4 : 63/63 étapes réussies, 0 caractère cassé dans toutes les réponses.


## Partie C — preuves globales

Vérification finale (recompilation des deux projets de test puis tout rejoué,
`lot14/run-all-final.log`) :

| Contrôle | UE 5.8.4 | UE 5.7.4 | Preuve |
|---|---|---|---|
| Suite C++ complète (rendu réel) | **294/294**, 0 manquant | **294/294**, 0 manquant | `final-58/automation/`, `final-57/automation/` |
| Suites MCP réelles | Play 13, Blueprint 8, Capture 5, Benchmark 7, Asset 10, Refusal 4, Diagnostics 6 : **toutes réussies** | idem, **toutes réussies** | `final-5x/mcp-*/` |
| Session de vérification des défauts | **63/63** | **63/63** | `final-5x/verif-defauts-b/` |
| C1 — rejeu de la session de Claude | **32/32** | **32/32** | `final-5x/rejeu-claude-lot14/` |
| Caractères cassés (toutes réponses, éditeur en français) | 0 | 0 | mêmes sessions |
| Colonne visible (pixels, vue de dessus) | visible : 21,5 % des blocs du centre changent, 2,6 % au bord ; contrôle négatif : 0 % | visible : 22,2 % / 2,6 % ; négatif : 0 % | `colonne_visible-*.png` |
| Pont (Vitest) | 268 réussis, 1 ignoré (amont) | — | `npx vitest run` |

Ancien point de comparaison : la suite C++ comptait 292 tests ; les 2 nouveaux
(`UnrealClaude.MCP.ParamHelp.*`) sont ajoutés à `Tests/ExpectedAutomationTests.txt`.
Le test `SpawnActor.GetInfo` a été adapté : `class` reste accepté mais devient
facultatif quand `mesh` est donné (assouplissement compatible).

**C3 — paquets** : final57 et final58 reconstruits par `Scripts\BuildPlugin.ps1`
depuis les sources finales ; anciens dossiers renommés `…-avant-lot14`
(`lot14/build-final57/`, `lot14/build-final58/`).


## Ce qui n'a pas pu être corrigé, et pourquoi

- **A5 (accents)** : non reproduit malgré un éditeur en français ; aucune
  correction n'a été inventée. Le contre-essai de Claude a confirmé que la cause
  était l'affichage de sa console Windows. La vérification automatique reste en place dans
  `Scripts/Tests/Mcp-Session.mjs`.
- Fichiers texte d'un Blueprint supprimé : **corrigé ensuite** (voir la dernière
  section).
- Configuration Test, Claude Code lui-même, panneau Claude interactif : inchangé
  (voir lot 12).

## Fichiers ajoutés ou modifiés

- Plugin : `MCP/MCPParamHelp.h` (alias et erreurs), `Tools/MCPTool_Batch.*`,
  `Tools/MCPTool_SaveLevel.h`, `MCPTool_SetProperty.cpp`, `MCPTool_SpawnActor.*`,
  `MCPTool_CaptureBoard.h`, `MCPTool_BlueprintText.h`, `MCPTool_BlueprintQuery.*`,
  `MCPTool_AssetText.h`, `MCPTool_GetOutputLog.cpp`, `MCPTool_MoveActor.cpp`,
  `BlueprintGraphEditor.cpp`, `ProjectContext.*`, `UnrealClaudeMCPServer.cpp`,
  `MCPToolRegistry.cpp`, `MCPTaskQueue.cpp`, tests `ParamHelpTests.cpp`.
- Pont (sous-module) : `tool-docs.js`, `tool-router.js`, `index.js`, `lib.js`,
  `tests/unit/lot14.test.js`.
- Mesure : `Scripts/Tests/Mcp-Session.mjs` (client MCP scripté qui mesure chaque
  appel), `Scripts/Tests/Run-McpSession.ps1` (lance son propre éditeur, n'arrête
  que lui), `Scripts/Tests/Check-CapturePixels.mjs` (objet visible ou non),
  sessions `Scripts/Tests/sessions/*.json`.
- Fixture : `Tests/VerificationGame/Source/UCVerificationGame/ReferenceMapTest.cpp`.

Rejouer une session :

```powershell
& Scripts\Tests\Run-McpSession.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.8' -ProjectPath <UCVerificationGame.uproject> -StepsFile Scripts\Tests\sessions\rejeu-claude-lot14.json -ReportRoot <dossier> -Culture fr
```

## Suite : les 4 restes du contre-essai de Claude (18 novembre, 10 h)

Le contre-essai de Claude (fin de `ESSAI_CLAUDE_2026-11-18.md`) confirme A1, A2,
A3, A6, A7, A8 et toute la partie B, et explique A5 : les « � » venaient de
l'affichage de sa console Windows, pas du pont. Il restait 4 points, tous corrigés
(preuves relatives à `lot0-validation/lot14b/` et `lot14/restes-5x/`).

| # | Reste | Correction | Preuve |
|---|---|---|---|
| 1 | `add_node` PrintString avec `node_params: {"InString": …}` : texte ignoré sans rien dire | Toute clé de `node_params` qui n'est pas une option de création (`function`, `target_class`, `event`, `variable`, `num_outputs`, `pin_values`) règle la broche d'entrée du même nom, relue ; la réponse liste `pins_set` (« set InString=Bonjour de Claude »). Clé inconnue → erreur qui liste les broches réglables, nœud non créé. Même règle pour `add_nodes`. | Session `restes-contre-essai` : « Bonjour de Claude » lu dans le journal **pendant la partie** (`[Restes_Bonjour] Bonjour de Claude`) ; clé `Texte` refusée, aucun nœud ajouté |
| 2 | Notes de paramètres coupées à 77 caractères | La coupure venait de la conversion compacte du pont. Les formats indispensables restent entiers : `actions` de `unreal_batch`, `views` de `capture_board`, `location`/`rotation`/`scale`, `property`. Liste : **14 856 caractères** (toujours sous 15 000). | Tests du pont 269 + 1 ignoré ; liste mesurée dans chaque session |
| 3 | Projets de test avec l'ancien pont | `Install-IntoProject.ps1 -Force` relancé sur les projets 5.7 et 5.8 (ancien plugin déplacé dans `Saved\UnrealClaude-avant-installation-*`) ; Doctor : « Tout est prêt ». | `install-5x.log`, `doctor-5x.log` ; session rejouée **avec le pont installé dans chaque projet** : 18/18 en 5.8.4 et 5.7.4 (`pont-projet-5x/`) |
| 4 | Fichiers texte d'un Blueprint supprimé laissés sur le disque | `asset delete` efface aussi `.json` / `.asset.json`, une fois le binaire réellement supprimé ; la réponse liste `removed_text_files`. | `bp_supprimer` puis `texte_supprime` (« Fichier texte absent ») |

Revérification complète après ces corrections, sur les deux moteurs : C++
**294/294**, 7 suites MCP réussies, sessions 63/63, 32/32 et 18/18, 0 caractère
cassé (`lot14/run-all-restes.log`). Paquets final57/final58 reconstruits (anciens :
`…-avant-restes`).
