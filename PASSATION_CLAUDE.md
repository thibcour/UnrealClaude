# Passation à Claude — fork UnrealClaude

**Point de reprise : 8 décembre 2026, lot 24 terminé : commandes console par `unreal_ue {domain:"console", operation:"run"}` (fenêtre d'autorisation à chaque commande ; `run_console_command` reste masqué sous son nom) (docs/LOT24_RESULTATS.md). Attention : `C:\Users\thiba\Game\HellasUnreal` est vide au 8 décembre (projets U01 et Hellas absents de ce dossier ; peut-être déplacés, non vérifié). Lot 23 terminé : le plugin compile regroupé (« unity ») depuis le renommage de `FOnInputAction`, contrôlé par `Scripts\Tests\Test-UnityTogether.ps1` ; `unreal_ue {domain:"actor", operation:"duplicate"}` (outil `actor_copy`). Suite C++ : 309 tests attendus (docs/LOT23_RESULTATS.md). Lot 22 terminé : `asset.save_all` (tout enregistrer, relu), `terrain.instances` (compter, empreinte), `scatter` demandé/posé/orientation/`require_exact`. Suite C++ : 308 tests attendus (docs/LOT22_RESULTATS.md). Lot 21 terminé : les matériaux du moteur sont acceptés quand ils sont seulement lus (parent d'instance, matériau posé, info). Suite C++ : 305 tests attendus (docs/LOT21_RESULTATS.md). Lot 20 terminé : premier usage réel depuis l'application Claude. Paquets `final58`/`final57` reconstruits (ils dataient du lot 16) ; projet U0.1 `C:\Users\thiba\Game\HellasUnreal\U01-GrandeCite` installé ; scénario sphère réussi depuis l'application ; liste d'outils suivie à l'ouverture de l'éditeur (docs/LOT20_RESULTATS.md). Lot 19 terminé : outils visibles même si l’éditeur s’ouvre après Claude (`list_changed`), progression des scénarios longs, statistiques d’Epic coupées et avertissement Python, jeu figé arrêté en code 2 (docs/LOT19_RESULTATS.md). Lot 18 terminé : le test du jeu n’apprend plus rien d’un passage raté, références par machine, rapport toujours écrit (codes 0/1/2), lanceur Node et domaine MCP `gametest` ; `save_as` normalisé, `asset delete` avec seconde tentative (docs/LOT18_RESULTATS.md). Lots 16 et 17 terminés (docs/LOT17_RESULTATS.md, docs/LOT16_RESULTATS.md).**
Ce document décrit les fichiers effectivement présents et les tests exécutés.
Il ne faut pas recommencer le projet, réinstaller les prérequis déjà fonctionnels,
ni confondre du code écrit/compilé avec une fonctionnalité vérifiée de bout en bout.

## 0. État actuel (à lire d'abord)

- **Tous les lots 0 à 15 et le portage 5.8.4 sont faits et vérifiés** par de vrais
  essais (détails : docs/PROGRESSION.md, docs/LOT*_RESULTATS.md, PORTAGE_5.8.md).
- **Lot 24** (docs/LOT24_RESULTATS.md) : domaine `console` (op `run`, seul `command`
  transmis) dans `FORK_DOMAINS`, `DOMAIN_ONLY_OPS`. Rien retiré de `HIDDEN_TOOL_NAMES`.
  Refus réels vérifiés sans personne ; une commande acceptée par un humain reste à voir.
  Les dépendances du pont du worktree viennent de `npm ci --offline` (cache local).
- **Lot 23** (docs/LOT23_RESULTATS.md), défauts remontés par la session U0.1 du projet
  `C:\Users\thiba\Game\HellasUnreal\Hellas` :
  - `FOnInputAction` (déjà déclaré par UMG) est devenu `FOnClaudeInputAction` dans
    `SClaudeInputArea.h`. **Avant de publier un changement C++, lancer
    `Scripts\Tests\Test-UnityTogether.ps1`** en 5.8.4 et 5.7.4 : un seul fichier unity par
    module, la cible est toujours remise.
  - Le projet Hellas garde un contournement (`DisableUnityBuildForModules` dans
    `HellasEditor.Target.cs`), à retirer par sa session une fois le plugin mis à jour.
  - `actor.duplicate` : copie avec instances, `name`, `offset`, `mesh` ; chaque instance
    est comparée à la source décalée (`CountMismatches`, tolérance 0,5 cm / 0,05°).
- **Lot 22** (docs/LOT22_RESULTATS.md), issu de la revue de l'audit GPT-6.1 :
  - `asset.save_all` enregistre et relit tout fichier modifié sous `/Game/` (cartes, couches
    `LI_*`, instances de matériau) ; erreur s'il reste un fichier, ou une carte jamais
    enregistrée. **À appeler avant de fermer l'éditeur.**
  - `terrain.instances` (lecture seule) : nombre, modèle, étendue et empreinte de chaque
    groupe d'instances. `scatter` : `target_count`, `placed`, `shortfall`, `yaw`, points
    `[x,y,yaw]`, `require_exact`.
  - Preuves : terrain 13,4 km, 5 000 maisons exactes, empreintes identiques après
    réouverture ; import en lecture seule refusé proprement ; C++ **308/308** ; pont 328.
  - Restes de l'audit, volontairement différés : mode strict d'`anim.batch`, construction
    du paquet par MCP, provenance et reprises, revue complète des annotations, chemins de
    terrain limités au projet. Port réseau à contrôler pendant U0.1.
- **Lot 21** (docs/LOT21_RESULTATS.md) :
  - `FMCPParamValidator::ValidateReadableAssetPath` (accepte `/Engine/`, refuse
    `/Script/`, `..` et les caractères dangereux), à n'employer **que pour un chemin lu**.
  - Il est appliqué à 4 endroits de `MCPTool_Material.cpp` : le parent, les deux poses de
    matériau, et l'info. Les chemins écrits gardent `ValidateBlueprintPath`.
  - Preuves : MCP 13/13 en 5.8.4 ; C++ **305/305** ; compilation 5.7.4 ; pont 325 ;
    paquets `final58`/`final57` reconstruits. Plugin du projet U0.1 mis à jour.
- **Lot 20** (docs/LOT20_RESULTATS.md) :
  - **Paquets** : `final58` et `final57`, que copie `Install-IntoProject.ps1`, dataient du
    lot 16. Ils sont reconstruits depuis 3f5f463, et les anciens gardés (`*-avant-lot20`).
    **Après tout changement du C++ ou du pont, reconstruire ces paquets**
    (`Scripts\BuildPlugin.ps1`, dossier neuf, puis renommer).
  - **Modèle** : `Templates/ProjetJeu/CLAUDE.md` est enfin publié (exception au `.gitignore`).
  - **Projet U0.1** : `C:\Users\thiba\Game\HellasUnreal\U01-GrandeCite\U01GrandeCite.uproject`
    (5.8.4, sans C++, hors du dépôt Hellas, Epic avec Python masqué). Doctor : « Tout est
    prêt. ». L'éditeur PID 33040 a été laissé ouvert à la fin du lot.
  - **Essai depuis l'application, vérifié** :
    - 3 outils éditeur fermé ;
    - scénario sphère `RÉUSSI`, code 0, 51 s ;
    - 3 → 29 outils seuls à l'ouverture de l'éditeur.

    **Non observés** : écran d'approbation, progression affichée. L'application garde les
    anciennes descriptions des outils déjà chargés, et `unreal-epic` ne se reconnecte
    pas seul.
- **Lot 19** (docs/LOT19_RESULTATS.md) :
  - **Liste d'outils :** le pont déclare `tools.listChanged` et envoie
    `notifications/tools/list_changed` une fois quand l'éditeur apparaît, une fois quand il
    disparaît (`tool-list-watch.js`, toutes les 5 s, `MCP_TOOL_LIST_POLL_MS`). Éditeur fermé,
    il liste `unreal_status`, `unreal_compile_cpp` et `unreal_ue` réduit à
    `gametest`/`build`/`package` ; les autres domaines répondent « needs the Unreal Editor ».
  - **Scénario de jeu :** il envoie une progression (lignes du verdict, et toutes les 30 s).
    Claude Code coupe un appel stdio inactif 30 min ; son délai total par défaut est
    d'environ 28 h (code.claude.com/docs/en/mcp). Option d'essai `test_freeze` /
    `--test-freeze` : jeu figé, délai dépassé en code 2, seul l'arbre du processus arrêté.
  - **Serveur d'Epic :** `Install-IntoProject.ps1 -WithEpicMcp` coupe les statistiques
    d'Epic (`ModelContextProtocol.EnableAnalytics=0`, `-KeepEpicAnalytics` pour les garder)
    et avertit si l'outil Python d'Epic est actif (`-BlockEpicPython` le masque).
    `Doctor.ps1` contrôle les deux points.
  - **Correction :** Claude Code est présent sur ce PC, dans l'application de bureau
    (onglet Code). Seule la commande `claude` manque au PATH. La marche à suivre est en tête
    de docs/BRANCHER_CLAUDE_CODE.md. L'essai réel depuis l'application reste à faire par
    Claude au début de U0.1.
- **Lot 18** (docs/LOT18_RESULTATS.md) : le lanceur est en Node dans le pont
  (`game-scenario.js`) ; `RunGameScenario.ps1` et `Scripts\RunGameScenario.mjs` l’appellent,
  le pont aussi (`unreal_ue {domain:"gametest", operation:"scenario"}`, `game-scenario-tool.js`).
  Rien n’est créé ni accepté sur une partie ratée ; signature de machine par référence
  (`<nom>.png.signature.json`, `signature` dans l’historique), `-AddMachineBaseline` ; codes
  0/1/2, rapport toujours écrit. Le compagnon runtime écrit `machine` dans le détail de
  `UC.Capture` (paquet `jeu58` reconstruit). Attention : attendre `close` (pas `exit`) d’un
  processus lancé depuis Node, sinon Node peut rester bloqué à la sortie sous Windows.
  Suite C++ : **300 tests attendus** (300/300 en 5.8.4 et en 5.7.4). Paquet 5.7.4 du lot :
  `jeu57-lot18`. Scénarios cassés pour essai : `capture-uniforme.json` et
  `carte-inexistante.json` (`Tests\VerificationGame\Scenarios`). La signature ne contient
  pas la version du moteur.
- **Lot 17** (docs/LOT17_RESULTATS.md) : `Scripts\RunGameScenario.ps1 -Scenario
  <json> -Executable <jeu.exe>` joue, vérifie (`expect`), capture, compare aux
  références (`CompareImages.mjs`, image des différences), mesure et tient
  l’historique (`PerfHistory.mjs` : plancher de bruit 10 %, mesure à plus de 10 %
  d’écart entre passages = « instable », jamais référence). Scénarios dans
  `Tests\VerificationGame\Scenarios\`. Le pont ne lance pas ce script.
  - Corrigés : `open_level save_as` laisse maintenant l’éditeur **sur la copie**
    (avant, les modifications suivantes allaient dans l’original : cartes
    InputTest et Q5Terrain réparées) ; `asset delete` vérifie le fichier sur
    disque (5.8.4 répondait « supprimé » alors que le `.umap` restait).
  - Cartes du projet 5.8 : `InputTestLourd` (64 lampes mobiles) et `Q5Lourd`
    (Q5Terrain + 1 M de cônes) ; le paquet `jeu58` les contient.
  - Suite C++ toujours **299 tests**.
- **Lot 16** (docs/LOT16_RESULTATS.md, docs/COMPARAISON_EPIC_MCP.md) :
  - **Réorientation** : le fork ne refait pas ce qu’Epic fournit (serveur MCP
    expérimental d’Unreal 5.8, plugins `ModelContextProtocol` + `AllToolsets`, port
    8000, 3 méta-outils). Il fait « vérifier, mesurer, capturer, versionner,
    sécuriser ». Essais réels des deux serveurs dans le même éditeur : voir la
    comparaison.
  - **Nouveaux outils, tous par `unreal_ue` en domaines** (`FORK_DOMAINS` dans
    `tool-router.js` ; les anciens noms des outils de Q1 à Q3 restent
    utilisables) :
    - `input` (simulate_input) ; `ui` (ui + widget_blueprint) ;
    - `build` (compile_cpp : Live Coding avec erreurs d’édition de liens captées,
      UBT par le pont éditeur fermé) ;
    - `terrain` (Landscape + HISM) ; `board` (planche PNG) ;
    - `import` (dossier + manifeste) ; `shaders` (attente, erreurs) ;
    - `datatable` (CSV/JSON vérifié) ;
    - `package` (taille du paquet, **exécuté par le pont**, `package-size.js`).

    Outil de premier niveau : `scene` (Q4). Jeu empaqueté : `UC.Input` et
    `UC.Capture` (`RunGameTest.ps1 -InputFile / -CaptureFile`).
  - **Contrôle de parité** du pont : chaque opération annoncée doit exister en
    C++ (`Op == TEXT("…")`) ; ajouter le fichier dans `op-parity.test.js`.
  - **Liste d’outils** : limite 18 000 (décision de l’utilisateur) ; 15 106
    caractères en mode normal ; mode recherche facultatif
    (`UNREAL_TOOL_LIST_MODE=search`), 1 930 caractères. La description compacte du
    routeur doit rester sous 3 200 (test du lot 14) : une ligne courte par domaine,
    le détail dans `ROUTER_TOOL_DETAILS`.
  - **Cohabitation** : `Install-IntoProject.ps1 -WithEpicMcp -Port -EpicPort`,
    `Doctor.ps1` vérifie les deux serveurs ; port du plugin réglable
    (`-UnrealClaudeMcpPort`, `UNREALCLAUDE_MCP_PORT`, `DefaultEngine.ini
    [UnrealClaude] McpPort`) ; **pas de serveur MCP pendant un commandlet** (sinon
    le cook échouait si le port était pris).
  - **Projet de vérification** : cible éditeur sans unity adaptatif et **sans PCH
    partagés** (sinon les correctifs Live Coding ne se liaient pas) ;
    `Config/DefaultGame.ini` emballe `/Game/UI` ; tests de préparation
    `UCFixture.CreateInputTestMap` et `UCFixture.CreateBrokenMaterial`. Ce
    `Target.cs` et ce `DefaultGame.ini` sont à copier dans chaque projet de test
    (fait par `run-lot16.ps1`).
  - **Lanceur de sessions** (`Mcp-Session.mjs`) : étapes `#edit_file`,
    `#write_file`, `#copy_file`, option `allow_error`, mode
    `UC_VIA_CALL_TOOL=1`. Toujours passer un chemin **absolu** du pont.
  - **Suite C++ : 299 tests attendus.**
- **Lot 15** (docs/LOT15_RESULTATS.md) : `benchmark_scene` mesure aussi le jeu
  empaqueté (`target:"package"` ou `Scripts\RunGameBench.ps1`, compagnon
  `-GameBench`), avec `width`/`height`/`quality` relus, `runs`, `operation:"compare"`
  (verdict plus lent / plus rapide / dans le bruit), `path` (caméra), `limited_by`,
  `memory`, `stat_unit`. Noyau commun `UCPerfCore.h` copié dans les deux plugins :
  après modification, recopier et lancer `Scripts\Tests\Check-PerfCoreSync.ps1`.
  L'éditeur est plafonné à 120 i/s (SmoothedFrameRateRange) : comparer dans le jeu
  empaqueté. Suite C++ : **297 tests attendus**. Trace Insights en 5.8.4 : code
  777003 à l'arrêt (moteur, aussi sans GameBench). Si UBT ignore un `Build.cs`
  modifié dans un projet de test : renommer `Intermediate\Build\Win64\x64\<cible>\Development\Makefile.bin`.
- **Lot 14** (docs/LOT14_RESULTATS.md) : défauts de l'essai de Claude corrigés
  (maillage visible et relu, 2 s → ~32 ms par action, contexte projet, journal
  actif, node_id des évènements, alias `asset_path`, libellé = nom) ; accents non
  reproduits (contrôle automatique ajouté). Ajouts : `wait:true`, `detail`
  court|complet, liste d'outils ~14 600 car. (aide via `unreal_get_ue_context
  {tool}`), erreurs actionnables, `spawn_actor` mesh/material, `unreal_batch`,
  cadrage `actor_name`+`angle` et `same_as`, `unreal_save_level`, carte de
  référence éclairée (`UCFixture.LightReferenceMap`). Rejouer une session
  mesurée : `Scripts\Tests\Run-McpSession.ps1 … -Culture fr` (voir le doc).
  Suite C++ : **294 tests attendus** (`Tests\ExpectedAutomationTests.txt`).
  Contre-essai de Claude : A5 venait de sa console (pas du pont) ; ses 4 restes
  sont corrigés (add_node règle les broches de node_params, notes de paramètres
  entières, projets de test réinstallés avec le pont à jour, fichiers texte
  supprimés avec l'asset). Session : `Scripts\Tests\sessions\restes-contre-essai.json`.
  Suite Refusal : définir `$env:UC_MODEL_FIXTURES` (dossier
  `lot0-validation\model-fixtures`) avant de la lancer.
- **Dépôts privés** : `origin` = github.com/thibcour/UnrealClaude (branche master),
  `upstream` = Natfii/UnrealClaude. Sous-module `UnrealClaude/Resources/mcp-bridge` :
  `origin` = thibcour/ue5-mcp-bridge, `upstream` = Natfii. L'historique publié sur
  thibcour part d'un commit unique (b856328) : l'historique amont contient des
  binaires LFS absents de ce PC. Fusionner l'amont demandera
  `--allow-unrelated-histories`.
- **Node.js LTS v26.13.1 installé** (C:\Program Files\nodejs, via winget, accepté par
  l'utilisateur). Les scripts trouvent Node par le PATH (Scripts/Prerequisites.psm1)
  et Python dans le moteur ; plus aucune dépendance au runtime de Codex.
- **Usage sur un vrai projet** : `Scripts\Install-IntoProject.ps1`, `Scripts\Doctor.ps1`,
  guide docs/BRANCHER_CLAUDE_CODE.md, modèle Templates/ProjetJeu. Bout en bout réussi
  en 5.7.4 et 5.8.4 (docs/LOT12_RESULTATS.md).
- **Non vérifié** : Claude Code lui-même n'est pas installé sur ce PC (`claude mcp add`,
  `/mcp`) ; configuration Test impossible avec le moteur du Launcher ; fenêtre
  d'autorisation acceptée par une personne ; panneau Claude interactif.
- Les sections 1 à 11 ci-dessous gardent l'historique du 17 novembre ; quand elles
  contredisent cette section, cette section fait foi.

## 1. Résumé pour le créateur (historique du 17 novembre)

Le fork est dans une copie locale distincte de Hellas. Les compilations de
référence et du fork ont réussi sous Unreal 5.7.4. Le lancement d'une partie,
Automation, les exports Blueprint/Git, les corrections d'édition et les captures
ont des vérifications réelles. Le benchmark lit maintenant CPU/GPU, triangles et
appels RHI et conserve les mesures brutes; ses limites sont documentées.

La dernière suite C++ complète exécutée a donné **292 réussites, aucun échec**.
Depuis, la relecture d'un Blueprint non sauvegardé et l'adaptateur RHI du benchmark
ont été compilés puis testés par MCP. **La suite C++ complète n'a pas encore été
rejouée après ces deux ajouts.** Les quatre dernières suites MCP comptent au total
33 vérifications : PIE13, Blueprint8, captures5, benchmark7, toutes réussies.

Les exports génériques d'assets/niveaux, le vrai empaquetage, les scénarios du jeu,
les imports GLB/FBX et certains diagnostics doivent encore être validés/complétés.
Le portage 5.8.4 n'a pas commencé en compilation ou exécution; il reste le dernier lot.
L'estimation communiquée était environ55% et6 à10h restantes : c'était une estimation
de travail, pas une mesure ni une garantie. Le tableau ci-dessous est plus précis.

**Aucun éditeur UnrealEditor-Cmd ni serveur MCP port3000 n'est resté actif lors
du contrôle de passation. Tous nos runners en cours sont terminés.**

## 2. Demande et autorisations à conserver

- Le créateur veut tous les objectifs1 à11 du plan, puis le portage5.8.4.
- Cible de développement actuelle : **UE5.7.4**. Ne pas basculer prématurément en5.8.
- Windows11, RTX4060; prévoir aussi Intel intégrée sans dépendance NVIDIA spécifique.
- Explications et documents en français, compréhensibles par un non-développeur.
- Un lot à la fois : implémentation, compilation/tests réels, preuves et documentation
  enregistrées avant le suivant. Ne pas promettre qu'un lot est fini parce qu'il compile.
- Garder une confirmation avant les scripts. Auto-approbation désactivée par défaut.
  Un script refusé en unattended doit rester refusé; ne pas activer un contournement
  pour faire passer une intégration. Les fixtures de CI explicitement autorisées
  sont distinctes de l'outil MCP execute_script.
- Ne lire, afficher ou recopier aucune clé, mot de passe, jeton ou fichier de secret.
- Préserver les outils, noms et paramètres existants, l'attribution MIT de Natali
  Caggiano et la proximité avec l'amont. Petits changements séparables.
- Tous les lots, le contrôle du PC et les installations nécessaires ont été
  autorisés. L'utilisateur doit accepter lui-même les demandes Windows administrateur.
  Ne pas cliquer/automatiser les demandes UAC ou de sécurité.
- Aucun commit, push, tag, changement de branche ou publication n'a été fait.
  Ne pas en faire implicitement lors de la reprise. Rien n'a été modifié dans Hellas.
- Aucun processus étranger ne doit être arrêté. Nos runners ne terminent que leur
  PID/arbre. Utiliser un seul éditeur MCP sur le port3000 à la fois.

Le plan approuvé est dans docs/PLAN_FORK.md. L'objectif de ligne de commande est
**-GameTest**, nom neutre; le jeu enregistre ses propres scénarios.
Le registre des API incertaines entre5.7 et5.8 est PORTAGE_5.8.md, à maintenir.
Éviter les API obsolètes en5.7. Distinguer déclaration SDK lue, compilation et essai réel.

## 3. Emplacements exacts

```text
BASE = C:\Users\thiba\.codex\visualizations\2026\11\15\01a1e0d0-8534-73a2-b67c-c299587c5869
REPO = BASE\UnrealClaude-lot0
PREUVES = BASE\lot0-validation
INSTALLATION = BASE\prerequis-installation
PROJET = C:\Users\thiba\Game\UCValidation\UE57-00046735\UCVerificationGame.uproject
PLUGIN_DANS_PROJET = C:\Users\thiba\Game\UCValidation\UE57-00046735\Plugins\UnrealClaude
PONT = REPO\UnrealClaude\Resources\mcp-bridge
UE57 = C:\Program Files\Epic Games\UE_5.7
UE58 = C:\Program Files\Epic Games\UE_5.8
```

Le nom UnrealClaude-lot0 est historique : il contient maintenant tous les lots.
Le cwd hérité du chat peut pointer vers Hellas; préciser le dossier de travail.
Ne pas travailler dans l'ancien projet Hellas ni régénérer le plan depuis Word.

```text
Node.js = trouvé par le PATH (installé : C:\Program Files\nodejs, v26.13.1 LTS)
npm     = npm.cmd du même dossier
Python  = celui du moteur : <UE>\Engine\Binaries\ThirdParty\Python3\Win64\python.exe
PowerShell5 = C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe (suffit)
```

Ne jamais pointer les scripts vers le dossier WindowsApps\OpenAI.Codex : les premiers
lots l'avaient fait faute de Node installé ; ce n'est plus nécessaire. PowerShell 7
n'existe sur ce PC que dans ce dossier ; il ne sert qu'à vérifier la compatibilité.
Le CLI Claude n'est pas installé dans ce travail. Les tests MCP locaux n'en ont pas
besoin et n'utilisent aucune clé.
Pour utiliser le panneau Claude ensuite, l'utilisateur devra gérer son authentification.
Ne pas chercher ses identifiants dans les fichiers de son compte.

## 4. Prérequis réellement installés et Git

| Élément | État contrôlé |
|---|---|
| UE5.7 | 5.7.4, CL51494982, utilisé pour compiler et exécuter |
| UE5.8 | 5.8.4, CL58902052, fichiers/en-têtes lus uniquement |
| Visual Studio Community2022 | 17.14.45, installation17.14.37906.3 |
| MSVC | cl.exe19.44.35230.0; dossier VC\Tools\MSVC\14.44.35207 |
| Windows SDK | 10.0.22621.0 |
| .NET Framework | SDK4.8 et targeting pack installés après une vraie erreur SwarmInterface |
| .NET embarqué UE5.7 | 8.0.412, utilisé par UBT |
| Git / LFS | 2.55.0.windows.5 /3.7.1; vrais tests LFS réussis |
| Node / Vitest | 24.22.1 /4.0.18, utilisés pour les tests |
| PowerShell | 5.1.26100.9818 et7.6.9 |

Attention : ne pas conclure que MSVC est trop ancien à partir du seul dossier
14.44.35207 : le compilateur corrigé utilisé est19.44.35230 et les builds passent.
Les paragraphes anciens sur SDK absent/UAC bloqué sont historiques. Aucune nouvelle
installation n'est actuellement requise pour compiler5.7.4. Les composants sont
consignés dans UnrealClaude.vsconfig et INSTALLATION/installed-components.json.

Git local, sans modification des HEAD :

```text
Parent : branche master
HEAD 1f978379f0ff9d3af2b3e4032131cc003fa04dcb
Sous-module mcp-bridge : HEAD e7c96c617143f43070d47e41d3783a449d2519a4
```

Les changements sont **non commités**, et de nombreux nouveaux fichiers ne sont
pas suivis. git diff seul ne suffit pas à les récupérer : inclure les fichiers
non suivis, le pont et le compagnon Extras. Aucun fork GitHub n'est encore publié.
Les licences parent et pont sont conservées. Le package-lock du pont est inchangé;
les dépendances locales ont été installées par npm ci --ignore-scripts.

**184 fichiers Source du plugin ont été comparés par SHA256 avec la copie du projet
de validation : tous identiques** au checkpoint. Preuve :
PREUVES/checkpoint-sources-20261117.json. Cela ancre les sources compilées, sans
prétendre que tous les chemins de code ont été exécutés.

## 5. État par lot : fait, vérifié et restant

| Lot | Implémenté et vérifié | Reste / limites |
|---|---|---|
|0 — socle, sécurité, erreurs C++| BuildPlugin amont et fork réussis; défauts de permissions par défaut corrigés; refus unattended testé en C++; parseurs diagnostics C++ et wrappers; Node259 réussis/1 ignoré; soclePS17 sous chaque PowerShell.| Refus réel MCP console/script/import à ajouter; validation interactive du panneau Claude/authentification non faite; BuildPlugin final à refaire.|
|1 — PIE, journal, Automation|13 contrôles MCP réels réussis : démarrer/attendre secondes ou ticks/arrêter, erreur horsPIE, curseurs du journal, résultats par test, aucun test, échec volontaire, délai, annulation. RunnerCLI validé et utilisé; PS14 sous chaque version.|Rejouer la même suite lors du portage. Le filtre UI Automation est réinitialisé explicitement; sélection et nombre de passes restaurés si toujours possédés.|
|2 et10 — texte/Git| Export automatique Blueprint avant/après édition, sauvegarde explicite, empreinte et relecture, y compris avant première sauvegarde :8 contrôles MCP réussis avec rollback. Tests C++ déterminisme/liaison/non sauvegardé réussis. Manifestev2, cartes, nouveaux binaires et montages projet; Git19 parPS. Deux vraisBP et une carte préparés en LFS dans un dépôt temporaire : contrôle réussi.|Vraie fixture de contenu de plugin encore absente; WorldPartition/paquets externes non couverts universellement. Texte lisible, pas reconstruction de tous les binaires. Les binaires inconnus sont refusés par le contrôle.|
|3 — édition Blueprint| Connexions via schéma, chaînes vides, valeurs invalides, prévalidation des lots; transaction isolée et restauration après échec. Six régressions C++ réussies dont vraie compilation ratée et transaction utilisateur préservée. Détails conservés dans le pont, vérifiés par MCP.|La protection porte sur blueprint_modify existant; création d'asset, outils AnimationBlueprint spécialisés et effets externes d'un script n'ont pas une transaction universelle.|
|4 — captures|Deux tests C++ réussis;5 contrôles MCP réels. Deux vuesPNG1920×1080, avant/après déplacement du cube, contrôle visuel, annulation, verrouillage et reprise après annulation. Rendu hors écran.| Erreurs disque/GPU forcées et matériel Intel non testés. SceneCapture LDR avec qualité de la scène, sans promesse de rendu cinéma ou égalité de pixels entre matériels.|
|5 — performances|Adaptateur RHI compilé;7 contrôles MCP réels réussis sur RTX4060/D3D12. Durées/CPU/GPU/triangles/appels, données brutes et centiles recalculés, propriétéPIE/cancel immédiat testés.| **Interprétation du compteur CPU rendu à approfondir par trace**; HUD utilisateur concurrent et Intel non testés. RHI ne compte pas forcément toute géométrie GPU indirecte/Nanite.|
|6 — assets/niveaux texte|Service réfléchi compilé, test C++ propriétés d'asset réussi; décrit acteurs/composants/propriétés et scripts de niveaux chargés.|**Pas encore de suite MCP réelle dédiée**. Le tool export reste limité à /Game; élargissement aux montages projet à harmoniser avec le service commun. Couverture des données natives et cellules non chargées à expliciter.|
|7 — compilation/cuisson/paquet| BuildGame.ps1 écrit,8 cas dans la suite build/crashPS13 parversion; projetC++/compagnon compilés et carte créée.|**Aucun vrai BuildCookRun/paquet Windows validé**. Lancer la cuisson et contrôler les artefacts puis le lancement.|
|8 — GameTest| Compagnon runtime optionnel et scénarios du jeu écrits/compilés. Test registre/graine C++ réussi; runnerPS9 parversion.|**Codes réels du jeu non mesurés**, dans éditeur -game et paquet : Pass/Fail/Seed/Speed/Timeout/SaveRoundtrip/inconnu.|
|9 — import| import_model MCP sous confirmation, recette Python et launcher écrits.11 tests Python hors moteur réussis.|**Aucun vrai GLB/FBX importé**. Créer des fixtures connues, importer/réimporter, vérifier dimensions/LOD/matériaux/collision/pas de doublon et ressources incluses dans BuildPlugin.|
|11 — diagnostics restants| Parseurs C++/XML compilés; deux tests C++ diagnostics/crash réussis,5 cas XML dans PS13; outils blueprint_compile/last_crash écrits.| Vraie erreur Blueprint avec messages/nœud via MCP et lecture de rapport à valider. Aucun vrai crash provoqué/analysé; distinguer fixtures XML et crash réel.|
|Final — portage5.8.4|Moteur disponible et registre PORTAGE_5.8.md créé/tenu.| **Aucun build ou test5.8 exécuté**. Faire ce lot après les autres, puis reprendre toutes les suites et documenter les différences.|

Tests PowerShell hors moteur : **72 réussis sous5.1 et72 sous7** :
17socle +14Automation +19Git/texte +13build/crash +9GameTest.
Les runners simulés emploient du C# ou des marqueurs : ce ne sont pas des tests Unreal.
Les 11 tests Python sont de la validation de recette, pas des imports de modèles.
Le test Node ignoré vient de l'amont; ne pas l'annoncer réussi.

## 6. Preuves à conserver (chemins relatifs à PREUVES)

| Preuve | Fichier/dossier |
|---|---|
|BuildPlugin amont réussi|reference-build-ready/build-20261117T183122-84a31f0e/build-result.json|
|BuildPlugin fork réussi, avant les derniers ajouts|fork-build-linked/build-20261117T183746-1add8bbe/build-result.json|
|Dernière suite complète,292/292|ue57-suite-after-blueprints/automation-20261117T195910-e8b77ba3/automation-result.json|
|PIE/Automation/journal13/13|mcp-editor-real-57/mcp-editor-4e097a990fc6465bb1faf93eff20de3f/mcp-tests.json|
|Blueprint dernière suite8/8|mcp-blueprint-unsaved-57/mcp-editor-d84a0bd3b801474ba39dbad13040ec36/mcp-tests.json|
|Rollback viaMCP,7/7 avant ajout de relecture unsaved|mcp-blueprint-rollback-57/mcp-editor-44a3a16c0ae64297a36a1b6de7efd5c8/mcp-tests.json|
|Vraies paires Git/LFS,2BP+1carte|real-git-pairs-2fd5697241ff4976939c88eabb6fab12/pair-result.json|
|Captures5/5 et images inspectées|mcp-capture-framed-57/mcp-editor-9b7fe075bfb84c21bbda21a1e4a5f887/|
|Benchmark7/7 et samples.json|mcp-benchmark-real-57/mcp-editor-60e0629ca8ff46c8901327951d8bada2/|
|Compilations derniers ajouts|blueprint-unsaved-read-build-57.json, benchmark-rhi-build-57.json, benchmark-lifecycle-build-57.json|
|Point de départ reproductible de carte|ue57-reference-view/automation-20261117T202008-72e97698/automation-result.json|
|Node259/1ignoré|bridge-http400-native.json et.log|
|SoclePS17|lot0-netfx-ps51.log et lot0-netfx-ps7.log, chemins uniques des rapports à la fin|
|Git/textePS19|asset-text-v2-ps51.log et asset-text-v2-ps7.log|
|AutomationPS14, dernier rejeu|automation-offscreen-ps51.log et automation-offscreen-ps7.log|
|Python11|import-recipe-tests.log|
|Sources compilées comparées|checkpoint-sources-20261117.json|

Ne pas afficher tout automation-result.json : son champ process.stdout est une
très longue ligne. Parser et extraire status, results et les tests en échec.
Les essais antérieurs en échec sont conservés; ne pas les supprimer ni les compter
comme résultats actuels. L'échec matériau reproduit sur l'amont a été corrigé et
son test passe dans292/292.

**L'ancien ZIP UnrealClaude_lot0_sources_et_preuves.zip est périmé.**
Le générateur PREUVES/package_lot0.py et lot0-summary.json contiennent d'anciens
comptes/blocages : les réécrire avant usage, pas simplement les relancer.

## 7. Architecture et fichiers principaux

Les chemins Private ci-dessous sont sous UnrealClaude/Source/UnrealClaude.

- Socle : ClaudePermissionPolicy.h, ClaudeCodeRunner.cpp, ClaudeSubsystem.cpp,
  ScriptPermissionDialog.cpp, Public/IClaudeRunner.h. Le panneau ne force plus
  le bypass; bAutoApproveScripts reste false par défaut.
- Pont Node : lib.js, tool-router.js et tests. Nouveaux outils ajoutés aux noms
  simples, pas à la classification mega par défaut qui les masquait.
  Décoder l'enveloppe native async result.data.data seulement si task_id/statut
  concordent; préserver les erreurs JSON même sousHTTP400 et leurs champs data.
  Pas de relance d'une modification dont la soumission a une issue inconnue.
- MCP : MCPToolRegistry.* possède les services et coordonne l'activité PIE,
  Automation et captures/benchmark. Flush Blueprint après outils modificateurs.
- Lot1 : Verification/PlaySessionService.*, AutomationRunService.*, LogBufferService.*;
  outils MCPTool_PlaySession, AutomationRun, ReadLog.
- Texte : TextExportCommon.*, BlueprintTextService.*, AssetTextService.*;
  outils BlueprintText et AssetText. SHA1 relie une inspection au binaire;
  GitLFS garde son SHA256 normal. JSON canonique, limites explicites, fichier temporaire
  puis remplacement. États unsaved/dirty/saved; aucun save binaire implicite.
- Édition : BlueprintGraphEditor.cpp, BlueprintBatchValidation.h,
  BlueprintEditGuard.*, MCPTool_BlueprintModify.cpp, MCPBlueprintLoadContext.h.
  EndTransaction puis Undo du seul contexteGUID possédé; comparer la source et
  recompiler. Ne pas remplacer par FScopedTransaction.Cancel : cela ne restaure
  pas à lui seul la source.
- Capture : CaptureBoardService.*, MCPTool_CaptureBoard.h.
- Mesures : BenchmarkService.*, RHICounterSampler.*, MCPTool_Benchmark.h.
  Les callbacks RT gardent seulement un état partagé, aucun this/UObject.
  Le lecteur RHI utilise les copies de stats du thread jeu, pas les globals RT.
- Import : UnrealClaude/Resources/Python/import_model.py et
  Scripts/Python/import_model.py; outil MCPTool_ImportModel.h.
- Diagnostics : CppDiagnosticParser.*, CrashReportParser.*, outils GetCppDiagnostics
  et Diagnostics. ParseurPS CompilerDiagnostics.psm1, Get-LastCrash.ps1.
- Compagnon runtime : Extras/UnrealClaudeTestRuntime, distinct du pluginEditor,
  sansMCP. Désactivé par défaut, inactif sansGameTest et enShipping.
- Fixture : Tests/VerificationGame; sa copie compilée est PROJET. Les scénarios
  sont enregistrés par le jeu dans UCVerificationGame.cpp.
- Harness : Scripts/TestMcpEditor.ps1 et Scripts/Tests/Test-McpEditor.mjs,
  modules McpBlueprintChecks, McpCaptureChecks, McpBenchmarkChecks.

## 8. Prochaine étape exacte recommandée

**Mise à jour lot 20 : les étapes 1 et 2 ci-dessous sont faites** (docs/LOT20_RESULTATS.md).
Projet U0.1 : `C:\Users\thiba\Game\HellasUnreal\U01-GrandeCite`. Ouvrir une session de
l'application **directement dans ce dossier**, de préférence éditeur déjà ouvert (sinon
`/mcp` pour `unreal-epic`). La suite est l'étape 3 (U0.1 lui-même). Avant de toucher
au dépôt Hellas (tickets, `plan_unreal.md`), demander ce qui est autorisé.

**État au 21 novembre 2026 : lots 0 à 19 faits, vérifiés et publiés** (plugin
`thibcour/UnrealClaude` 1c6b690, pont `thibcour/ue5-mcp-bridge` 1e620b7). Il n'y a pas
de lot 20 demandé. La suite est le **premier vrai usage** : le prototype « grande cité »
de Hellas (tâche U0.1 du plan Unreal), mené par Claude dans l'application de bureau.

1. **Brancher Claude Code dans l'application de bureau** (onglet Code) sur le projet
   Unreal choisi pour U0.1. Suivre la section en tête de docs/BRANCHER_CLAUDE_CODE.md :
   - `.mcp.json` à la racine du projet, écrit par
     `Scripts\Install-IntoProject.ps1 -Project <.uproject> -Engine 5.8 [-WithEpicMcp]` ;
   - le dossier de la session est celui du `.uproject` ;
   - approuver `unreal` (et `unreal-epic`) ;
   - `Scripts\Doctor.ps1 -Project <.uproject>` doit dire « Tout est prêt ».
   Avec Epic : statistiques coupées par défaut ; ajouter `-BlockEpicPython` si l'outil
   Python d'Epic (sans confirmation) ne doit pas servir.
2. **Premier essai réel depuis l'application** (jamais fait par moi) : demander
   `unreal_status`, puis jouer le scénario prêt
   `lot0-validation\lot19\pret-pour-claude\poser-une-sphere.json` sur
   `C:\Users\thiba\Game\UnrealClaudeBuilds\jeu58\Windows\UCVerificationGame.exe`
   (phrase exacte dans le guide). Attendu : `VERDICT : RÉUSSI`, `exit_code 0`, 40 à 60 s.
   À noter dans le compte rendu de U0.1 :
   - si les outils apparaissent quand l'éditeur s'ouvre après l'application (`list_changed`) ;
   - si les signes de progression arrivent ;
   - à quoi ressemble l'écran d'approbation.
3. **Ensuite, U0.1 lui-même** : construire et éditer avec les outils (les nôtres, et ceux
   d'Epic en 5.8), puis vérifier à chaque étape :
   - `gametest` : partie, captures comparées, mesure ;
   - `package size` : taille et budget du paquet ;
   - `build compile` : C++, même éditeur fermé.
   Un défaut trouvé devient un lot du fork, avec les mêmes règles (section 2) : essai
   réel 5.8.4, compilation 5.7.4, suites C++ et pont vertes, compte rendu
   `docs/LOTnn_RESULTATS.md`, passation à jour.

Restes connus, non bloquants : vraie seconde machine pour les références par machine
(seulement simulée) ; gel d'un jeu Shipping impossible (`debug softlock` absent) ;
signature de machine sans version du moteur (voir section 11).

---

**Ancienne feuille de route (lots 6 à 11) : tout ce qui suit est FAIT.** Conservé
pour l'historique ; ne pas le suivre.

> **Mise à jour du 17 novembre 2026 (session Claude Code) — étapes 1 à 4 du lot 6 faites.**
> Suite MCP `-Suite Asset` : **10/10 réussis** (preuve
> `PREUVES/mcp-asset-57/mcp-editor-063c393946d44c98b536e847e4e8a4a0`). Périmètre
> d'`asset_text export` harmonisé, fixture `UCFixture.CreateProjectMaterial` ajoutée
> et exécutée, paire Reference.umap/JSON régénérée (SHA1 2d19db80…). Détails :
> docs/LOT6_RESULTATS.md. **Attention** : ces modifications sont dans le worktree
> `REPO\.claude\worktrees\passation-section-8-076855` (copie de l'état non commité
> + changements du lot 6), pas encore rapatriées dans REPO. Les sources modifiées
> ont été copiées dans PROJET/PLUGIN_DANS_PROJET et compilées.
> **Lot 7 fait ensuite** : vrai paquet Development dans
> `C:\Users\thiba\Game\UnrealClaudeBuilds\jeu57-neuf` (BuildGame.ps1 inchangé, code 0),
> lancé réellement avec Fixture.Pass sans rendu et en D3D12, code 0. Détails :
> docs/LOT7_RESULTATS.md.
> **Lot 8 fait ensuite** : 7/7 codes réels conformes dans le paquet et dans l'éditeur
> -game, après deux corrections (GameTestSubsystem.cpp : sortie forcée pour un code
> non nul; RunGameTest.ps1 : `-GameTimeoutSeconds` avec marge). Paquet à jour :
> `C:\Users\thiba\Game\UnrealClaudeBuilds\jeu57-v2` (jeu57-neuf contient l'ancien
> compagnon, gardé comme preuve). Détails : docs/LOT8_RESULTATS.md.
> **Lot 9 fait ensuite** : 7/7 imports réels (Scripts/Tests/Test-RealImport.ps1) et
> refus MCP unattended 4/4 (`-Suite Refusal`, nécessite `$env:UC_MODEL_FIXTURES`).
> Recette corrigée (échelle via pipeline Interchange). Détails : docs/LOT9_RESULTATS.md.
> **Lot 11 fait ensuite** : suite `-Suite Diagnostics` 6/6 (fixture
> `UCFixture.CreateBrokenBlueprint`, vrai rapport Ensure); lecteur de pile corrigé;
> harness taskkill corrigé. Détails : docs/LOT11_RESULTATS.md.
> **Complément du lot 5 fait ensuite** : compteur rendu expliqué et mesuré
> (`presents_per_frame`, `cpu_render_busy_sum_ms`), HUD concurrent vérifié
> (`-EditorStatCommands`). Détails : docs/LOT5_RESULTATS.md.
> **Suite C++ complète rejouée** : 292/292, 0 échec, mêmes tests
> (`PREUVES/automation-final57/automation-20261117T214352-849bf334`).
> **Portage 5.8.4 fait** : voir le bilan en tête de PORTAGE_5.8.md (tout réussi sur
> les deux moteurs; projet 5.8 séparé `UCValidation\UE58-00046735`). Scripts :
> `-ExpectedEngineVersion 5.8.4`, `RunAutomation -ExpectedTestsFile`.
> Prochain travail : livraison
> (rapatriement, BuildPlugin final, publication privée sur github.com/thibcour
> demandée par l'utilisateur, après confirmation du nom et du contenu).

**Commencer par le lot6, sans reconstruire les lots1 à4.**

1. Lire l'outil MCPTool_AssetText.h et AssetTextService.*. Le service commun accepte
   les paquets montés physiquement dans le projet, mais cet outil export refuse
   encore les chemins hors/Game. Harmoniser la description et le périmètre voulu,
   sans écrire dans le moteur ou un plugin installé hors du projet.
2. Ajouter une suite Asset au harness existant, avec des cas réels : niveau connu,
   cube/composant exact, matériau de projet, propriétés, déterminisme, mauvaises
   références et limites explicites. Les outils existants passent par unreal_ue
   avec domain/operation/params; les nouveaux simples sont unreal_asset_text, etc.
3. Regénérer l'export texte de la carte et le manifeste. **Au checkpoint, le JSON
   de Reference.umap porte saved mais son SHA1 ne correspond plus au binaire** :
   le test UpgradeReferenceView a ajouté PlayerStart après le dernier export.
   Ce n'est pas un binaire utilisateur; ne pas effacer la carte. export_all remet
   la paire à jour. Le dépôt temporaire real-git-pairs est une preuve figée valide
   de sa propre copie antérieure, pas du dernier fichier du projet de validation.
4. Enregistrer LOT6_RESULTATS et PROGRESSION après chaque résultat.

Ensuite lots7 et8 : vraie construction/cuire/empaqueter, puis vrais codes de
sortie. Le code et les wrappers existent déjà; ne pas les réécrire sans échec
observé. Le point de départ de la carte permet maintenant une vue jouable connue.
Ne pas relancer CreateReferenceMap sur la carte existante : il refuse de l'écraser.
UCFixture.UpgradeReferenceView est idempotent pour notre fixture.

Puis lot9 : produire de vrais cubes de dimensions connues GLB etFBX, pas les
marqueurs des tests de recette. Vérifier les APIPython dans le moteur. Le plugin
Python est déjà activé dans la fixture. Garder import_model soumis à permission;
le cas unattended doit être refusé. Une recette de CI directe explicitement
lancée pour ce test ne vaut pas validation du dialogue interactif.
Vérifier que Resources/Python est réellement inclus dans le package BuildPlugin.

Lot11 : conserver un Blueprint de fixture cassé pour obtenir ses diagnostics
viaMCP, sans casser un asset utilisateur. Pour les crashes, employer d'abord
un rapport synthétique balisé; ne pas appeler un tel essai un vrai crash.
Les champs privés/minidumps ne doivent pas être collectés.

Terminer le complément du lot5 : trace pour expliquer le compteur RT très bas,
coexistence du HUD et éventuellement meilleure mesure clairement séparée. Ne
pas inventer une conversion de cycles CPU physiques en cyclesQPC. Le rapport
actuel donne une série standardUnreal, pas la somme des workers/RHI.

## 9. Commandes utiles de reprise

Dans PowerShell, définir les variables ci-dessous avec des chemins absolus.
Ces variables ne sont pas des secrets. Exécuter depuis REPO.

```powershell
$repo = 'C:\Users\thiba\.codex\visualizations\2026\11\15\01a1e0d0-8534-73a2-b67c-c299587c5869\UnrealClaude-lot0'
$proof = Join-Path (Split-Path -Parent $repo) 'lot0-validation'
$engine = 'C:\Program Files\Epic Games\UE_5.7'
$project = 'C:\Users\thiba\Game\UCValidation\UE57-00046735\UCVerificationGame.uproject'
$bridge = Join-Path $repo 'UnrealClaude\Resources\mcp-bridge'
# Node et Python ne sont plus passés en paramètre : PATH et Python du moteur.
```

Usage sur un vrai projet (lot 12) :

```powershell
& "$repo\Scripts\Install-IntoProject.ps1" -Project 'D:\Jeux\MonJeu\MonJeu.uproject' -Engine 5.7
& "$repo\Scripts\Doctor.ps1" -Project 'D:\Jeux\MonJeu\MonJeu.uproject'
& "$repo\Scripts\Tests\Test-EndToEnd.ps1" -Engine 5.8 -ReportRoot "$proof\lot12\bout-en-bout"
```

Compiler le plugin complet vers un **nouveau dossier hors des sources** :

```powershell
& "$repo\Scripts\BuildPlugin.ps1" -EngineRoot $engine -PackagePath 'C:\Users\thiba\Game\UnrealClaudeBuilds\final57-neuf' -ReportRoot "$proof\build-final57"
```

Le wrapper appelle RunUAT BuildPlugin et contrôle code réel, diagnostics etDLL.
Il refuse un dossier de sortie existant. Le BuildPlugin réussi précédent est
antérieur aux derniers ajouts : le refaire depuis les sources finales.

Pour les itérations : copier uniquement les sources changées du plugin dans
PLUGIN_DANS_PROJET, puis compiler la cible Editor (pas LiveCoding) :

```powershell
& "$engine\Engine\Build\BatchFiles\Build.bat" UCVerificationGameEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE -NoLiveCoding -UTF8Output
```

Pour cacher la console et garder les sorties, utiliser Invoke-UnrealProcess
exporté par Scripts/UnrealProcess.psm1 avec -Batch et une liste d'arguments;
les runners l'utilisent déjà. Un préfixe de sortie UTF8 n'empêche pas quelques
messages MSVC français d'apparaître mal encodés; ne pas les annoncer tous corrigés.

Suite Unreal complète, avec rendu hors écran :

```powershell
& "$repo\Scripts\RunAutomation.ps1" -EngineRoot $engine -ProjectPath $project -TestPrefix UnrealClaude -WithRendering -ReportRoot "$proof\automation-final57"
```

Sans WithRendering, le script ajoute nullrhi. Les tests images demandent un vraiRHI.
Le runner retourne0 seulement si processus/rapport/tests attendus sont valides.
Un processusUE terminé avec0 ne suffit pas si un test est échoué ou absent.
Préférer ExpectedTests explicites pour éviter un faux succès de filtre.

Suites MCP déjà prêtes (une à la fois) :

```powershell
& "$repo\Scripts\TestMcpEditor.ps1" -Suite Play -EngineRoot $engine -ProjectPath $project -BridgeDirectory $bridge -ReportRoot "$proof\mcp-play"
# Suites : Play, Blueprint, Capture, Benchmark, Asset, Refusal, Diagnostics.
# 5.8.4 : -ExpectedEngineVersion 5.8.4 ; carte Intel : -GraphicsAdapter 1.
```

Ce runner est limité à la fixture UCVerificationGame et à5.7.4. Il vérifie que
le port3000 est libre, lance son éditeur -RenderOffScreen, contrôle l'appartenance
du port auPID, utilise le vrai pont stdio et arrête seulement son propre éditeur.
Les cas négatifs UCFixture.AutomationFailure/AutomationSlow sont volontairement
hors du préfixe normal UnrealClaude. Ils ne doivent pas être inclus dans une
suite normale attendue entièrement verte.

Construction du jeu, **pas encore exécutée réellement** :

```powershell
& "$repo\Scripts\BuildGame.ps1" -EngineRoot $engine -ProjectPath $project -Maps '/Game/Maps/Reference' -ArchivePath 'C:\Users\thiba\Game\UnrealClaudeBuilds\jeu57-neuf' -Configuration Development -ReportRoot "$proof\game57"
```

Scénario éditeur, **commande à essayer, résultat non encore mesuré** :

```powershell
& "$repo\Scripts\RunGameTest.ps1" -Executable "$engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ProjectPath $project -Map '/Game/Maps/Reference' -Scenario Fixture.Pass -Seed 7031 -SimSpeed 1 -ReportRoot "$proof\scenarios-editor57"
```

Le jeu reçoit -GameTest, nom neutre demandé par l'utilisateur.
Attendus encore à vérifier : Pass/Seed/Speed/SaveRoundtrip0; Fail1; inconnu2;
Timeout124. SimSpeed est consommé par la simulation du jeu; aucun time dilation
global n'est imposé par le compagnon. SaveRoundtrip est en mémoire, sans fichier
joueur. Répéter ensuite sur le véritable .exe empaqueté.

Tests hors moteur, sans passer par npm global :

```powershell
node "$bridge\node_modules\vitest\vitest.mjs" run
& "$engine\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" -I "$repo\Scripts\Tests\test_import_recipe.py"
& 'C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe' -NoProfile -ExecutionPolicy Bypass -File "$repo\Scripts\Tests\Test-Lot0.ps1" -WorkRoot $proof
# Autres suites : Test-AutomationRunner, Test-AssetText, Test-BuildAndCrash, Test-GameTestRunner.
```

Changer le dossier courant vers PONT avant Vitest. Employer aussi le vrai binaire
PowerShell7 pour la seconde variante. Indiquer un exécutable PS5 à l'outil shell
ne suffit pas toujours : lancer explicitement powershell.exe -File comme ci-dessus.
Ces tests créent leurs fixtures temporaires et, pour Git, de petits dépôts locaux
sans commit. Le groupePS13 comprend8 cas build et5 cas crash.

## 10. Portage5.8.4 et fin de livraison

À faire **après** les lots précédents :

1. Lire PORTAGE_5.8.md et les en-têtes/documentation5.8.4 pour les API en cause.
2. Créer une copie séparée du projet de validation pour5.8.4; ne pas convertir
   l'unique fixture5.7.4 et perdre la possibilité de la retester.
3. Les wrappers imposent actuellement5.7.4 : ajouter un choix explicite/contrôlé
   pour5.8.4, tout en gardant5.7.4. Ne pas supprimer la vérification des versions.
4. Lancer RunUAT BuildPlugin5.8.4, relever les vraies erreurs, les corriger et
   recompiler les deux versions après chaque modification commune importante.
5. Reprendre les suites C++, Node/PowerShell/Python et les intégrations MCP,
   imports/scénarios/paquets pertinents. Donner de vrais résultats parversion,
   sans compter les essais hors moteur comme validations Unreal.
6. Documenter ce qui marche, les changements nécessaires et différences restantes.
7. Refaire le BuildPlugin final5.7.4 aussi, actualiser les README et documents parlot,
   fournir les fichiers complets et une nouvelle archive sources/preuves. Inclure
   les fichiers non suivis et les modifications du sous-module; exclure .git,
   node_modules, caches et binaires générés des sources distribuées.

Les docs LOT6/7/8/9/11 restent des descriptions d'implémentations partielles et de
leurs vérifications; ne pas les marquer terminées sans essais réels. Les docs
LOT0 et certaines anciennes entrées du registre peuvent contenir un historique de
blocage. Le présent checkpoint et PROGRESSION décrivent l'état courant.

## 11. Limites et pièges techniques déjà identifiés

- Ne pas recommencer la compilation de référence : elle a réussi. Les anciens
  codes6/8 étaient SDKWin64 puisNetFxSDK absents, depuis résolus.
- L'ancien défaut matériau a d'abord été corrigé dans la mauvaise occurrence du
  même message. Le bon ExecuteGetMaterialInfo accepte material_path et son alias
  asset_path; le test passe maintenant. Ne pas retoucher SetMaterialParameters
  en pensant régler ce défaut.
- Une fonction K2 inconnue non connectée est éliminée par le compilateur. Le test
  de rollback utilise une connexion à BeginPlay pour provoquer une vraie erreur.
- FScopedTransaction.Cancel n'annule pas les modifications. Vérifier le contexte
  avant UndoTransaction et conserver l'échec d'origine même si le rollback réussit.
- AutomationTest est une dépendance de module nécessaire à la liaison des états.
  Le masque est EAutomationTestFlags_ApplicationContextMask global, pas membre
  EAutomationTestFlags::ApplicationContextMask.
- Ne pas utiliser PKG_Transient : le contrôle est RF_Transient sur le package.
- RHIGetGPUFrameCycles est employé à la place des variantes obsolètes en5.7.
  Stats2.h et l'ancien alias DirectStatsCommand sont évités.
- GetStatData ne couvre pas les compteurs RHI : utiliser CountersAggregate publié
  sur le thread jeu. Ne pas lire FStatsThreadState depuis le mauvais thread.
- GNumPrimitivesDrawnRHI n'est pas un nombre de triangles.
- Le tempsRT très faible observé mérite une trace; ne pas l'extrapoler en coût
  CPU total du rendu. Les données brutes et limites sont déjà dans LOT5_RESULTATS.
- Le tool run_console_command est **déjà protégé** par ScriptExecutionManager
  dans le code. Ne pas annoncer un contournement seulement parce qu'il est caché
  dans la découverte MCP; son refus réel reste à vérifier de bout en bout.
- Le source Python utilise AssetImportTask.get_objects, pas result obsolète.
  Interchange peut ignorer destination_name et des options propres à un autre
  importeur. Vérifier le résultat réel, pas seulement les options demandées.
- Le JSON d'inspection ne remplace pas les binaires Unreal et leurs ressources.
  Les cellulesWorldPartition non chargées et données natives/bulk ne sont pas
  magiquement sérialisées en source textuelle complète.

### Pièges trouvés aux lots 17 à 19

- **Node sous Windows** : continuer sur l'événement `close` d'un processus enfant, pas
  sur `exit`, et ne pas appeler `process.exit` (utiliser `process.exitCode`). Sinon Node
  reste parfois bloqué à la sortie après avoir tout écrit (1 fois sur 3, lot 18).
- **PowerShell ne distingue pas les majuscules dans les noms de variables** : `$s` et `$S`
  sont la même variable (une preuve du lot 18 s'est écrasée ainsi).
- **PowerShell 5.1** : un script contenant du français doit être en UTF-8 **avec BOM**.
  Une apostrophe typographique (’) dans une chaîne entre `'…'` casse l'analyse : éditer
  ces fichiers avec un outil d'édition, pas par remplacement en PowerShell.
- **`save_as` (lot 17)** restait sur la carte d'origine : la copie doit être rechargée
  (`LoadMap`). Les noms de paquet sont comparés après normalisation (`/Game/X`,
  `/Game/X.X`, majuscules), voir `MCPLevelPaths.h`.
- **`asset delete` en 5.8.4** : juste après l'ouverture d'une carte, le fichier peut
  rester. D'où le ramasse-miettes, puis la seconde tentative (`ObjectTools::DeleteAssets`,
  ou suppression du fichier orphelin si le paquet est déchargé). Toujours lire
  `asset_registry` dans la réponse.
- **Un jeu qui quitte avec le code 0 n'a pas forcément réussi** : une carte inexistante
  fait quitter le jeu en 0 sans rapport. Le lanceur exige le rapport du jeu.
- **Capture uniforme** : seuil d'écart de luminance 3. Une vue collée au sol donnait
  3,05 (non uniforme) ; une vue sous le sol, 2,02.
- **Signature de machine** : carte, pilote, RHI, qualité, fenêtre, mais **pas la version
  du moteur**. Les jeux 5.7.4 et 5.8.4 ont la même signature : garder un dossier de
  références par scénario et par moteur.
- **Gel volontaire du jeu** : `-ExecCmds=debug softlock` (fil principal bloqué, journal
  « Hanging the current thread »). Absent des versions Shipping. Après `taskkill /T /F`,
  le processus arrêté peut rester visible quelques secondes.
- **Liste d'outils** : un client démarré avant l'éditeur ne voyait que 2 outils jusqu'au
  lot 19. Désormais `tools.listChanged` est déclaré, et la notification part de la
  veille de connexion (`tool-list-watch.js`). L'état « vu » ne se note que lors d'un
  `tools/list`, jamais pendant un appel. Sinon le client garderait une liste périmée.
- **Délais de Claude Code** (code.claude.com/docs/en/mcp) : le délai total par défaut est
  d'environ 28 h (`MCP_TOOL_TIMEOUT`). Mais un appel stdio sans réponse **ni
  progression** est coupé au bout de 30 min (`CLAUDE_CODE_MCP_TOOL_IDLE_TIMEOUT`).
  Au-delà de 2 min, l'appel passe en tâche de fond.
- **Serveur d'Epic** :
  - `ModelContextProtocol.EnableAnalytics` est une variable de console déclarée tard.
    Le journal dit « deferred - dummy variable created », mais la valeur du `.ini`
    s'applique bien (lu `false` par `SearchCVars`) ;
  - l'outil Python se masque par `+BlockedNames=ProgrammaticToolset` dans
    `[/Script/ToolsetRegistry.ToolsetRegistrySettings]` de
    `DefaultEditorPerProjectUserSettings.ini`. Ajouter une ligne, sans remplacer les
    autres `+BlockedNames`.
- **Sous-module du pont** : dans le worktree, `UnrealClaude/Resources/mcp-bridge` n'est
  pas un dépôt Git. Publier en copiant les fichiers dans le clone
  `scratchpad\bridge-publish` (branche `unrealclaude-fork`, `git push fork
  unrealclaude-fork:main`), puis mettre à jour le lien
  (`git update-index --cacheinfo 160000,<sha>,UnrealClaude/Resources/mcp-bridge`). Ce
  clone est temporaire : il peut disparaître (dossier scratchpad).
- **Ne jamais afficher un `.ini` de projet en entier** : `DefaultEngine.ini` peut contenir
  un `SecurityToken` (serveur de fichiers Android, vu au lot 19). Chercher seulement les
  clés utiles.

### Pièges trouvés au lot 20

- **Paquets compilés oubliés** : `Install-IntoProject.ps1` copie `final58`/`final57`, pas
  le dépôt. Un lot qui change le C++ ou le pont doit les reconstruire, sinon les
  nouveaux projets reçoivent l'ancien plugin. Contrôle rapide : présence de
  `Resources\mcp-bridge\tool-list-watch.js` dans le paquet.
- **`.gitignore` amont** : la règle `CLAUDE.md` exclut tous les fichiers de ce nom. Le
  modèle a besoin de l'exception `!Templates/ProjetJeu/CLAUDE.md`.
- **Application de bureau** :
  - une session dans un worktree ne peut pas changer de dossier ;
  - après `list_changed`, les outils déjà chargés gardent leur ancienne description
    (le pont renvoie la bonne) ;
  - le serveur http d'Epic ne se reconnecte pas seul.
- **Fermer un éditeur neuf** : `taskkill /T` sans `/F` ne suffit pas (il attend une
  réponse). Pour son propre PID seulement, et sans travail à garder : `/T /F`.

### Piège trouvé au lot 21

- **`ValidateBlueprintPath` sert de contrôle d'écriture partout**, même pour des
  matériaux ou des dossiers. Avant de l'appliquer à un chemin qu'on ne fait que lire
  (un parent, une référence, une inspection), utiliser `ValidateReadableAssetPath`.
- Le pont du worktree n'a pas de `node_modules`. Pour une session MCP ou Vitest,
  prendre le pont d'un projet installé de même version (`-BridgeDirectory`).

### Pièges trouvés au lot 22

- **`save_level` ne suffit pas** : les couches de terrain (`/Game/Landscape/Layers/LI_*`)
  et d'autres assets créés par les outils restent en mémoire. Utiliser `asset.save_all`.
- **Session de 5 000 points** : générée par `Scripts/Tests/sessions/make-lot22.mjs <projet>`
  (une étape par ligne). Le même script écrit le masque `Saved/UnrealClaude/Lot22/rare.r8`.
- **Tester un enregistrement refusé** : mettre en lecture seule un fichier de test que l'on
  a créé soi-même. L'éditeur du lanceur est en `-unattended`, donc aucune fenêtre ne bloque.
  Remettre le fichier en écriture ensuite.
- **Jonction `node_modules`** dans le pont du worktree (vers celui du projet U0.1) : elle
  n'entre pas dans les paquets de BuildPlugin (vérifié). La supprimer avec `rmdir`
  (jamais `Remove-Item -Recurse`, qui viderait la cible).

### Pièges trouvés au lot 23

- **Le regroupement unity dépend du projet** : un conflit de noms peut passer chez nous
  et casser ailleurs. D'où le contrôle « un seul fichier par module ».
- **Copie de fichier = ancienne date** : UBT se croit à jour. Mettre la date à maintenant
  et vérifier `Compile [x64] Module.UnrealClaude.cpp` dans le journal.
- **Empreinte d'instances** : c'est une égalité exacte de valeurs arrondies, valable pour
  des données relues telles quelles. Après une transformation (copie décalée), une
  orientation au bord d'un arrondi la fait basculer. Comparer alors avec `CountMismatches`.

**Point de reprise net (8 décembre 2026) : lots 0 à 24 faits. Le prochain travail est
U0.1 lui-même (section 8, étape 3), dans le projet `HellasUnreal\U01-GrandeCite`.**
