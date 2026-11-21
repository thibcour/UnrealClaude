# Lot 19 : outils visibles avant l’éditeur, appels longs, réglages d’Epic, jeu figé (résultats)

21 novembre 2026, à partir de e262ac9, d’après la demande `DEMANDE_LOT19_CLAUDE.md`
(relecture du lot 18 par Claude). Essais réels sur l’éditeur **5.8.4** et le jeu
empaqueté `jeu58` (RTX 4060). Plugin compilé en **5.7.4**. Preuves : `lot0-validation\lot19\`
(chemins ci-dessous relatifs à ce dossier).

## Points demandés

| Point | Vérifié | Preuve |
|---|---|---|
| 1.1 `tools.listChanged` et notification quand l’éditeur apparaît ou disparaît | **Oui**, vrai éditeur 5.8.4 et vrai pont | `list-changed-reel.json` : capacité `{"listChanged":true}` ; éditeur fermé (son PID) → **une** notification 2 s après ; `list-changed-reel-arrivee.json` : éditeur lancé → **une** notification 13 s après, liste complète ensuite. Aucune notification pendant 12 s sans changement, à chaque étape. Vérification toutes les 5 s (`MCP_TOOL_LIST_POLL_MS`, 0 = arrêt, 500 ms au minimum), délai de 2 s par vérification. |
| 1.2 Éditeur fermé : opérations qui marchent sans lui ; refus clair sinon | **Oui** | Liste éditeur fermé : `unreal_status`, `unreal_compile_cpp`, `unreal_ue` réduit aux domaines `gametest`, `build`, `package` (1 285 caractères). `unreal_ue {domain:"blueprint"}` → « needs the Unreal Editor, which is not connected. Open the editor… », pas « outil inconnu ». Scénario de jeu lancé éditeur fermé : réussi (point 2.3). |
| 1.3 Tests du pont | **Oui** | `tests/unit/tool-list-watch.test.js` (8 tests : première vérification sans notification, une à l’arrivée et une au départ, aucune sans changement, vérification en erreur = déconnecté, liste réduite avec le scénario, message clair). `tests/integration/list-changed.test.js` : **le vrai processus du pont** en stdio, avec un faux éditeur HTTP qui apparaît puis disparaît : 1 puis 2 notifications, jamais plus. |
| 1.4 Tailles | **Oui**, vrai éditeur | Liste éditeur ouvert : **15 566 caractères** (limite 18 000), 29 outils. Description du routeur : **3 004** (limite 3 200, test existant). |
| 2.1 Marche à suivre dans l’application de bureau | **Écrite**, pas essayée par moi | `docs/BRANCHER_CLAUDE_CODE.md` : nouvelle section en tête (place du `.mcp.json`, dossier de session, approbation, vérification). Le terminal passe en méthode de secours. |
| 2.2 Délai accordé par Claude Code, avec la source | **Oui** (documentation), parade **vérifiée** | https://code.claude.com/docs/en/mcp, section « Time limits on MCP tool calls ». `MCP_TOOL_TIMEOUT` (ms) vaut par défaut « about 28 hours ». La fenêtre d’**inactivité** (ni réponse ni progression) vaut **30 min** en stdio (`CLAUDE_CODE_MCP_TOOL_IDLE_TIMEOUT`). Au-delà de 2 min, l’appel passe en tâche de fond. Donc 40 s à 4 min ne sont pas coupés. Parade la plus simple : notifications de progression pendant le passage (chaque ligne du verdict, et toutes les 30 s). Essai réel par le pont (`progression-reel.json`) : 8 notifications en 42,6 s, dont « passage en cours (30 s) ». Mode asynchrone non nécessaire, donc non fait. |
| 2.3 Scénario prêt à jouer depuis Claude | **Prêt** et joué par le pont | `pret-pour-claude\poser-une-sphere.json` (références et première mesure créées par le passage ci-dessus, code 0). Phrase à donner à Claude dans le guide. |
| 3 Installation avec Epic : statistiques coupées, avertissement Python ; Doctor | **Oui**, éditeur 5.8.4 sur une copie neuve (`MiniEpic58-lot19`) | `epic\install-defaut.txt` : `ModelContextProtocol.EnableAnalytics=0` écrit sous `[ConsoleVariables]` de `DefaultEngine.ini`. Le compte rendu est aussi écrit dans `Saved\UnrealClaude-installation.txt`, avec un avertissement « OUTIL PYTHON D’EPIC ACTIF ». **Valeur lue dans l’éditeur par le serveur d’Epic lui-même** (`SearchCVars`) : `false` (`epic\cvar-defaut.json`). Doctor : « Statistiques d’Epic : coupées », « ATTENTION Outil Python d’Epic : ACTIF », « Tout est prêt (1 avertissement) ». Option ajoutée `-BlockEpicPython` (`+BlockedNames=ProgrammaticToolset`) : le toolset disparaît de `list_toolsets`, un appel direct répond « Toolset not found » (`epic\appel-python-bloque.json`), Doctor « masqué ». Un `+BlockedNames` déjà présent est gardé, et un troisième passage n’ajoute rien. `-KeepEpicAnalytics` garde les statistiques. |
| 4 Jeu figé : délai, seul son arbre, code 2 « délai dépassé » | **Oui**, jeu 5.8.4 | Option d’essai `--test-freeze` / `-TestFreeze` / `test_freeze` : le jeu reçoit `-ExecCmds=debug softlock`, une commande du moteur (hors Shipping), et son journal montre « Hanging the current thread ». Avec `--timeout-seconds 30`, le passage s’arrête au bout de 31 s. Seul l’arbre du PID 34636 est arrêté. **Une autre copie du jeu lancée avant, servant de témoin, reste vivante** ; je l’ai arrêtée moi-même ensuite. Rapport : code **2**, `timeout:{step:"partie", timeout_seconds:30, process_id:34636, tree:true, taskkill_exit_code:0}`, « délai dépassé (30 s) ». Avec `--update-baseline --accept-performance` : rien n’est créé ni accepté. Test du pont ajouté. |

## Fichiers

- Pont : `tool-list-watch.js` (nouveau) ; `tool-router.js` (`OFFLINE_DOMAINS`,
  `OFFLINE_ROUTER_TOOL_SCHEMA`, `editorClosedMessage`) ; `index.js` (capacité, veille,
  liste réduite, refus clair, progression du scénario) ; `game-scenario.js` (option de
  gel, délai dépassé en code 2, arbre arrêté noté) ; `game-scenario-tool.js`
  (`test_freeze`, `say`).
- Scripts : `RunGameScenario.mjs` (`--test-freeze`), `RunGameScenario.ps1` (`-TestFreeze`),
  `Install-IntoProject.ps1` (`-KeepEpicAnalytics`, `-BlockEpicPython`, compte rendu dans
  `Saved\`), `Doctor.ps1` (deux contrôles, avertissements qui ne bloquent pas).
- Docs : `BRANCHER_CLAUDE_CODE.md`, ce fichier, passation, progression.

## Tests

- Pont : **325 réussis, 1 ignoré** (11 nouveaux). Clone de publication : 312 réussis,
  14 ignorés : ceux qui ont besoin des fichiers du plugin, comme au lot 18.
- C++ : le lot ne change pas le C++. Suite 5.8.4 rejouée sur le code final : **300/300**
  (`automation58`). Compilation 5.8.4 et 5.7.4 réussie, sans avertissement
  (`build58.log`, `build57.log`).

## Ce qui n’est pas vérifié

- **L’appel depuis l’application Claude elle-même** (onglet Code) : la marche à suivre et
  le scénario sont prêts, mais l’essai est laissé à Claude au début de U0.1, comme demandé.
  Je n’ai pas vu l’écran d’approbation de l’application. Le recours
  `enabledMcpjsonServers` dans `.claude\settings.local.json` vient de la documentation,
  non essayé. Que Claude Code envoie un jeton de progression n’est pas vérifié non plus :
  sans lui, seul un passage de plus de 30 min serait coupé.
- La notification de liste est prouvée avec un client MCP du SDK, pas avec Claude Code.
  La documentation dit que Claude Code recharge la liste à sa réception.
- Le pont copié dans `MiniEpic58-lot19` par l’installation vient du paquet `final58`
  (plus ancien que le lot 19). Il n’a servi qu’au point 3 ; les preuves des points 1, 2
  et 4 utilisent le pont du lot 19.
- `npm ci` lancé par l’installation a récupéré 156 paquets (3 s, sans doute depuis le
  cache npm). Comportement inchangé depuis le lot 12.
- Le gel d’un jeu **Shipping** n’est pas possible : la commande `debug softlock` n’existe
  pas dans une version Shipping.
- Pendant le point 3, j’ai affiché par erreur le contenu de `Config\DefaultEngine.ini`
  de la copie, qui contient un jeton `SecurityToken` du serveur de fichiers Android
  (recopié de `MiniEpic58`). Il n’a été ni utilisé ni recopié ailleurs que dans la
  sortie de cette session.
