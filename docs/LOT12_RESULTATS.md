# Lot 12 : utiliser UnrealClaude depuis Claude Code sur un vrai projet

État au 18 novembre 2026. Objectif : que Claude Code utilise le plugin et le pont sur
un vrai projet Unreal aussi simplement qu'il utilise Godot. Les chemins de preuves
sont relatifs à `lot0-validation/lot12/` (dossier `…\01a1e0d0-…\lot0-validation`).

## En bref, pour un non-développeur

1. Installer Node.js LTS (fait sur ce PC : v26.13.1, installeur officiel).
2. `Scripts\Install-IntoProject.ps1 -Project <MonJeu.uproject> -Engine 5.7|5.8`.
3. `Scripts\Doctor.ps1 -Project <MonJeu.uproject>` → « Tout est prêt. »
4. Ouvrir le projet dans Unreal, lancer `claude` à la racine du projet.

Guide : `docs/BRANCHER_CLAUDE_CODE.md`. Nouveau jeu : `Templates/ProjetJeu/README.md`.

## Ce qui a été fait et vérifié

| # | Demande | Résultat | Preuve |
|---|---|---|---|
| 1 | Remotes Git | `origin` = thibcour/UnrealClaude, `upstream` = Natfii/UnrealClaude ; sous-module : `origin` = thibcour/ue5-mcp-bridge, `upstream` = Natfii. `.gitmodules` pointe vers le fork thibcour. | `git remote -v` (dépôt et sous-module) |
| 2 | Branchement Claude Code | README du plugin et du pont corrigés (`mcpServers` dans `~/.claude/settings.json` est faux pour Claude Code). Deux méthodes : `.mcp.json` du projet, ou `claude mcp add unreal -e UNREAL_MCP_URL=… -- node <chemin>\index.js`. Modèle `Templates/mcp.json.example` (chemin relatif au projet). | docs + essai de bout en bout ci-dessous |
| 3 | `Scripts/Install-IntoProject.ps1` | Copie final57/final58, active le plugin dans le `.uproject` (copie de sauvegarde), `npm ci --ignore-scripts` si besoin, écrit `.mcp.json` sans écraser. **Sans Node : arrêt avant toute écriture** avec le lien nodejs.org (vérifié : `.uproject` inchangé, aucun fichier créé). | `bout-en-bout/*/install.log` |
| 4 | Plus de Node de Codex | Nouveau `Scripts/Prerequisites.psm1` : Node 18+ pris dans le PATH, npm via `npm.cmd`, Python fourni par Unreal. Aucune référence à `WindowsApps\OpenAI.Codex` dans les scripts. `package.json` du pont : `"engines": {"node": ">=18.0.0"}` (déjà présent ; Vitest 4 demande 20/22/24+, précisé dans le README du pont). | `offline-*.log`, `offline-vitest-node26.log` |
| 5 | `Scripts/Doctor.ps1` | OK / MANQUANT / À FAIRE en français : Node, npm, moteur, Visual Studio/MSVC/SDK (exigés seulement pour un projet C++), plugin, `node_modules` du pont, `.mcp.json`, port 3000 (libre ou serveur qui répond), Git LFS. Code 0 seulement si tout est OK. Essayé sous PowerShell 5.1 et 7. | `bout-en-bout/*/doctor-*.log` |
| 6 | `Templates/ProjetJeu/` | `CLAUDE.md`, `docs/relais.md`, `docs/plan.md`, `Scripts/tests.ps1`, README. `tests.ps1` essayé pour de vrai sur le projet de test 5.7 : **RÉUSSI** (compilation, 2 tests Automation, Fixture.Pass et Seed), **ÉCHEC** avec Fixture.Fail (code 1), **ÉCHEC** quand aucun test ne correspond (jamais de faux succès). | `modele-tests/verdict-*.json` |
| 7a | Plantage fatal réel avec symboles | Test de fixture `UCFixture.FatalCrash` (triple verrou). Vrai plantage `EXCEPTION_ACCESS_VIOLATION writing address 0x0`, éditeur sorti avec le code 3. Pile **symbolisée** : `UCFixtureDeliberateNullWrite() [FatalCrashFixture.cpp:16]` puis `RunTest() [:34]` ; frames moteur sans symboles (non installés). Lu par `Get-LastCrash.ps1` **et par MCP** (suite Diagnostics 6/6, aucune donnée privée). | `fatalcrash-run/`, `fatalcrash-getlastcrash.json`, `mcp-diagnostics-fatal-57/mcp-editor-014092d5c6084816b21480287d5642ae/` |
| 7b | Shipping 5.8.4 | Paquet construit (code 0). Lancé avec le vrai rendu : **30 s sans plantage** ; compagnon GameTest **inactif comme prévu** (aucun rapport malgré `-GameTest`) ; arrêt du seul processus lancé à l'échéance. | `game58-shipping/game-build-20261118T012959-82552ea4/`, `shipping58-launch/` |
| 7b | Test 5.8.4 | **Impossible avec ce moteur** : « Targets cannot be built in the Test configuration with this engine distribution ». Le moteur installé par le Launcher ne fournit pas la configuration Test ; il faut un moteur compilé depuis les sources. | `game58-test/game-build-20261118T013153-e3abc804/` |
| 7c | Intel UHD 770 | Jeu empaqueté 5.8.4 lancé avec `-graphicsadapter=1` : « Chosen D3D12 Adapter Id = 1 », « Name: Intel(R) UHD Graphics 770 », carte chargée, scénario réussi. **Benchmark MCP 7/7 sur Intel** dans l'éditeur 5.8.4 : GPU 45 ms/image (2,9 ms sur RTX 4060), image p95 328 ms. | `intel-jeu58/`, `mcp-benchmark-intel-58/mcp-editor-780aaf1b26284b9387c60ab083c73bc7/` |
| 7d | Bout en bout | Projet vierge → Install-IntoProject (code 0) → Doctor « Tout est prêt » → éditeur (port 3000 possédé) → pont lancé **comme l'indique `.mcp.json`** : 26 outils, `unreal_status` répond, Node v26.13.1 → Doctor : « le serveur MCP Unreal répond ». **Réussi en 5.8.4 et en 5.7.4.** | `bout-en-bout/bout-en-bout-20261118-024111/` (5.8), `…-024155/` (5.7), `…-024616/` (5.8, version finale de l'installateur) |
| 8 | Paquets | final57 et final58 reconstruits (anciens renommés `…-avant-lot12`) : bonne version moteur, DLL, `Resources\mcp-bridge\package-lock.json` présent, pas de `node_modules`, README du pont expliquant `npm ci --ignore-scripts`, pas de cache Python. | `build-final57/`, `build-final58/` |

Tests hors moteur rejoués avec le Node installé : PowerShell 72/72 sous 5.1 et sous 7,
Vitest 259 réussis + 1 ignoré (amont), Python 11/11 (Python d'Unreal).

## Défauts trouvés et corrigés pendant le lot

- Messages français illisibles sous Windows PowerShell 5.1 (« conseillÃ©e ») : les
  nouveaux scripts sont enregistrés en UTF-8 **avec BOM**.
- `npm.ps1` peut être bloqué par la politique d'exécution : `npm.cmd` est utilisé.
- Les avis de npm sur la sortie d'erreur devenaient des erreurs fatales quand
  l'installateur était lancé par un autre script (PowerShell 5.1) : npm passe par `cmd`.
- `tests.ps1` : message clair quand aucun test ne correspond (Unreal n'écrit alors
  aucun rapport) ; le verdict reste ÉCHEC.

## Mise à jour de sécurité des dépendances du pont (18 novembre 2026)

`npm audit fix` **sans `--force`** (mises à jour compatibles seulement) dans le pont
(commit `f66237b` de thibcour/ue5-mcp-bridge). `package.json` inchangé ; seul
`package-lock.json` change : 140 paquets, dont 19 de production. Liste complète :
`lot0-validation/lot13-audit/lockfile-diff.md`.

| npm audit | Critique | Élevé | Modéré | Total |
|---|---:|---:|---:|---:|
| Avant | 3 | 12 | 4 | 19 paquets |
| Après | 0 | 6 | 0 | 6 paquets, **tous outils de test** |
| Après, production seule (`--omit=dev`) | 0 | 0 | 0 | **0** |

Points notables : SDK MCP 1.27.1 → 1.32.2 ; `@hono/node-server` 1.19.11 → 2.1.9
(version majeure, mais déclarée acceptée par le SDK lui-même, `^1.19.9 || ^2.0.5`,
et non utilisée par le pont qui passe par stdio) ; vitest 4.0.18 → 4.1.12 (vite 7 → 8).

**Restant, non appliqué (exige `--force`)** : une seule faille, ReDoS de `picomatch`
(GHSA-fc5q-39xc-vjpf), dans la chaîne vitest → vite → tinyglobby → fdir, utilisée
uniquement pour lancer les tests. La seule correction proposée par npm rétrograderait
vitest de 4.1.12 à **3.1.4** (changement majeur en arrière) : décision laissée à
l'utilisateur.

**Décision (18 novembre 2026) : pas de `--force`.** Piste demandée : une section
`overrides` du `package.json` forçant picomatch à la première version corrigée,
avec vitest gardé en 4.1.x. **Impossible pour l'instant : aucune version corrigée
n'existe.** L'avis GHSA-fc5q-39xc-vjpf indique `first_patched_version: null` et
touche toutes les versions `<= 4.0.7` ; la dernière version publiée de picomatch
est 4.0.7 (`npm view picomatch dist-tags` : latest 4.0.7). La « correction »
proposée par npm ne met pas picomatch à jour : elle rétrograde vitest. Aucun
override n'a donc été ajouté et le pont est inchangé (situation acceptée : la
faille ne concerne que les outils de test, pas le pont utilisé par Claude). À
revoir quand picomatch publiera une version corrigée : ajouter alors
`"overrides": { "picomatch": "<version corrigée>" }`, puis `npm install`,
`npm audit` et les tests du pont.

Vérifié après mise à jour : Vitest **259 réussis + 1 ignoré** (amont) dans le plugin
(dans un clone isolé du pont, 6 tests de parité C++ s'ignorent d'eux-mêmes : normal),
bout en bout 5.8.4 réussi avec le SDK 1.32.2 installé (26 outils), suite MCP Play
**13/13** en 5.8.4. Paquets final57/final58 reconstruits avec le nouveau lockfile.

## Non vérifié / limites

- **Claude Code lui-même n'est pas installé sur ce PC** : la commande `claude mcp add`
  et l'approbation du serveur dans `/mcp` n'ont pas été essayées. Le pont a été lancé
  exactement comme le décrit `.mcp.json` (même commande, arguments, variables et
  dossier de travail), ce qui prouve la configuration, pas l'interface de Claude Code.
- Configuration Test : non constructible avec le moteur du Launcher (voir 7b).
- Le chemin relatif de `.mcp.json` suppose que `claude` est lancé depuis la racine du
  projet ; sinon, utiliser la méthode `claude mcp add` avec un chemin absolu.
- PowerShell 7 n'est présent sur ce PC que dans le dossier de Codex ; il n'a servi qu'à
  vérifier la compatibilité. Les scripts livrés n'en ont pas besoin (Windows PowerShell 5.1).
- Fenêtre d'autorisation des scripts acceptée par une personne : toujours non testée.
