# Lot 16 : ce qui manquait par rapport au travail quotidien sur un jeu Godot

État au 19 novembre 2026. **Lot terminé.** Tous les points sont vérifiés par de vrais
essais, en 5.7.4 et en 5.8.4, avec et sans le serveur MCP d’Epic (voir
« Revérification finale »). Après l’essai du serveur d’Epic, le lot a été réorienté :
le fork ne refait pas ce qu’Epic fournit
([comparaison](COMPARAISON_EPIC_MCP.md)). Les preuves sont relatives à
`lot0-validation/lot16/` (dossier `…\01a1e0d0-…\lot0-validation`).

| Point | État | Accès |
|---|---|---|
| Q1 — entrées simulées (partie et jeu empaqueté) | **Vérifié** 5.7.4 et 5.8.4 | `domain:"input"` (ancien nom conservé), `UC.Input` |
| Q2 — interface (UMG) | **Vérifié** ; en 5.8, Epic le fait aussi : plus de développement | `domain:"ui"` |
| Q3 — compilation C++ | **Vérifié**, code rechargé exécuté en jeu compris | `domain:"build"` |
| Q4 — scène en texte | **Vérifié** | `unreal_scene` |
| Q5 — terrain et végétation | **Vérifié** | `domain:"terrain"` |
| Q6 — planche de modèles | **Vérifié** | `domain:"board"` |
| Q7 — import en série avec manifeste | **Vérifié** | `domain:"import"` |
| Q8 — shaders (version réduite : attente et erreurs) | **Vérifié** | `domain:"shaders"` |
| Q9 — DataTables (version réduite : export, import vérifié) | **Vérifié** | `domain:"datatable"` |
| Q10 — taille du paquet et budget | **Vérifié** | `domain:"package"` (pont) |
| Q11 — captures dans le jeu empaqueté | **Vérifié** | `UC.Capture` |
| Étapes 1 à 4 : essai d’Epic, réorientation, cohabitation, mode recherche | **Faits et vérifiés** | voir leurs sections |

## Q1 — Entrées simulées pendant une partie

**Ce qui existe**
- **Outil MCP `unreal_simulate_input`** (nouveau). Il envoie une suite d'étapes à la
  partie en cours :
  - touche (`tap`, `press`, `release`, maintien en secondes) ;
  - clic souris (gauche, droit ou milieu) à un pixel du viewport, ou sur un point
    du monde projeté à l'écran ;
  - molette ;
  - déplacement de la souris (position ou décalage) ;
  - action Enhanced Input par son nom (valeur booléenne, 1D, 2D ou 3D, durée) ;
  - attente.

  Les étapes sont espacées d'environ 0,1 s ; on obtient un reçu puis l'état, ou
  directement le résultat avec `wait:true`.
- **Comme un vrai périphérique.** Touches et souris passent par le viewport du jeu
  (`FSceneViewport::OnKeyDown`, `OnMouseButtonDown`, `OnMouseWheel`,
  `OnMouseMove`), c'est-à-dire le même point d'entrée que Slate pour un vrai
  clavier ou une vraie souris. Le jeu voit donc :
  - des entrées ordinaires (`InputKey` du PlayerController, liaisons de touches,
    correspondances Enhanced Input) ;
  - la position du curseur pour `GetHitResultUnderCursor`.

  Les actions Enhanced Input passent par `InjectInputForAction` (ou par une
  injection continue pour une durée).
- **Même code dans le jeu empaqueté**, via le scénario GameTest intégré `UC.Input`
  (`-GameTest=UC.Input -GameTestInput=<fichier>`). Avec `RunGameTest.ps1`, on passe
  le fichier par `-InputFile`. Le fichier contient les étapes et un résultat
  attendu (`expect` : étiquette et nombre d'acteurs). Le rapport donne le journal
  des étapes et les acteurs trouvés, avec leur position et leur échelle.
- **Noyau commun** `UCInputCore.h`, copie identique dans les deux plugins,
  contrôlée par `Scripts\Tests\Check-PerfCoreSync.ps1`.
- **`get_level_actors` accepte `world:"pie"`** pour lister les acteurs de la
  partie en cours.
- **Carte de test** `/Game/Maps/InputTest`, créée par le test de fixture
  `UCFixture.CreateInputTestMap` : vue de dessus.
  - un clic gauche pose une sphère sous le curseur ;
  - Delete retire la dernière ;
  - la molette agrandit la suivante (×1,5) ;
  - l'action Enhanced Input `IA_UCToutSupprimer` (touche K) retire tout.

**Preuves réelles (5.8.4)**

| Étape | Résultat (liste des acteurs de la partie) |
|---|---|
| Clic sur le point du monde (0, 0, 0), puis sur (300, 200, 0) | 2 objets, à (0, 0) et (301, 200) |
| Touche Delete | 1 objet (le dernier est retiré) |
| Molette vers le haut, puis clic sur (−300, −200, 0) | 2 objets ; le nouveau a l'échelle 1,5 |
| Capture pendant la partie | petite sphère au centre, grosse sphère à (−300, −200) |
| Action Enhanced Input `IA_UCToutSupprimer`, par son nom | 0 objet |
| Clic à un pixel de l'écran, puis touche K | 1 objet, puis 0 |
| Touche inconnue | refusée avant tout envoi, avec le nom de l'étape et de la touche |
| Jeu empaqueté, `UC.Input`, fichier `poser-supprimer.json` | réussi : 2 objets attendus, 2 trouvés, à (0, 0) et (−300, −200) avec l'échelle 1,5 ; journal du jeu : posés à (300,000, 200,000) puis supprimés par Delete |
| Jeu empaqueté, `tout-supprimer.json` (action par son nom, puis K) | réussi : 0 objet attendu, 0 trouvé |

Les preuves sont dans :
- `58-q1/session-…/` : `session.json` (21 étapes réussies), journal de l'éditeur
  et capture ;
- `paquet58-q1-poser-supprimer/` et `paquet58-q1-tout-supprimer/` : `result.json`
  et `game.log`.

Test C++ `UnrealClaude.Input.StepValidation` (298 tests attendus).

**Limites**
- Les entrées vont au viewport du jeu, pas au système : un autre programme ne les
  reçoit pas, et le curseur Windows ne bouge pas.
- Une action Enhanced Input n'est trouvée par son nom que si elle est chargée
  (c'est le cas de celles qu'utilise le jeu).
- Les coordonnées d'écran sont en pixels du viewport du jeu.
- Un plantage du code du jeu pendant la partie arrête l'éditeur (vu avec un défaut
  de la carte de test, corrigé : deux objets portaient le même nom).

## Q2 — Interface (UMG)

**Ce qui existe**
- **Outil `unreal_widget_blueprint`**, qui crée et modifie un Widget Blueprint comme
  le domaine blueprint :
  - `create` crée le Widget Blueprint, avec un canvas racine ;
  - `add` ajoute un widget : texte, bouton (avec son libellé), image, champ de
    saisie, canvas, boîte verticale ou horizontale, superposition, bordure, boîte
    de taille ;
  - `set` règle le texte, la taille de police, la taille, la position, l'ancrage,
    l'alignement, la taille automatique, la couleur et l'indication du champ ;
  - `remove` retire un widget, `read` lit l'arbre.

  Chaque modification compile et enregistre le Widget Blueprint.
- **Outil `unreal_ui`**, pendant une partie :
  - `tree` : arbre des widgets affichés (type, nom, texte, visible, actif,
    position et taille en pixels du viewport) ;
  - `click` : clic sur un widget par son nom, envoyé par `FSlateApplication`
    (survol, appui, relâche), donc avec le vrai routage Slate et le vrai test de
    ce qui se trouve sous la souris ;
  - `type` : saisie de caractères dans un champ, après lui avoir donné le focus,
    avec option Entrée pour valider ;
  - `screenshot` : PNG du **viewport de jeu avec son interface**. `capture_board`
    n'a pas d'interface, et cette capture n'inclut pas l'éditeur autour.

**Preuves réelles (5.8.4, session `58-q2/session-…/`, 25 étapes réussies)**

| Étape | Résultat |
|---|---|
| Création de `/Game/UI/WBP_UCTest` : panneau ancré en haut à gauche, titre, bouton, champ, pastille ancrée en haut à droite (ancrage 1,0,1,0) | compilé et enregistré à chaque étape |
| Modification du titre (« Interface de test », taille 32) ; ajout puis retrait d'un widget « Temporaire » | relu par `read` |
| Type de widget inconnu | refusé, avec la liste des types |
| Partie sur InputTest, `ui tree` | 7 widgets, avec texte et position en pixels (bouton à 20,46 ; pastille à 963,20) |
| `ui click BoutonPoser` | clic traité par Slate ; le jeu pose une sphère à (0, 300) (liste des acteurs de la partie) ; journal du jeu : « bouton BoutonPoser cliqué » |
| `ui type ChampNom "Bonjour UI"`, puis Entrée | texte relu « Bonjour UI » ; journal du jeu : « nom saisi = Bonjour UI » |
| `ui screenshot` | capture de 1013 × 550 avec l'interface, sans l'éditeur |
| Widget inexistant | refusé : « introuvable parmi les widgets affichés » |

**Limites**
- `ui` agit sur une partie lancée dans l'éditeur, pas dans le jeu empaqueté :
  pour celui-ci, Q11 est prévu.
- Le clic vise le centre du widget.
- La taille demandée dans le Widget Blueprint est mise à l'échelle par la règle DPI
  du projet ; `tree` donne les pixels réellement obtenus (420 × 260 conçus
  → 214 × 132 dans un viewport de 1013 × 550).

## Q3 — Compilation C++ depuis le pont

**Ce qui existe**
- **Outil `unreal_compile_cpp`** (nouveau), le même nom dans les deux cas :
  - **éditeur ouvert** : compilation par **Live Coding**. L’outil l’active pour la
    session si besoin, attend la fin, puis renvoie :
    - `result` : `success`, `no_changes`, `failure`, `cancelled`… ;
    - `reloaded` : vrai seulement si Live Coding annonce le correctif appliqué ;
    - `diagnostics` : liste `{file, line, column, severity, code, message}`, lue
      dans le journal d’UBT (`%LOCALAPPDATA%\UnrealBuildTool\Log.txt`) ;
    - `ubt_result` : la ligne « Result: » d’UBT ;
    - `reason` quand UBT refuse la compilation Live Coding (limite d’actions, voir
      plus bas).
  - **éditeur fermé** : c’est le pont lui-même qui lance **UBT** (`Build.bat
    <Projet>Editor Win64 Development -Project=…`). Il ne compile que le projet
    auquel il appartient : variable `UNREAL_PROJECT`, sinon le `.uproject` trouvé
    en remontant les dossiers. Le moteur vient de `UNREAL_ENGINE_ROOT`, sinon de
    l’installation du Launcher. Les arguments sont fixes ; rien d’autre n’est
    exécuté. Le résultat a la même forme (`method:"ubt"`, `reloaded:false` : le
    nouveau code sera chargé au prochain lancement de l’éditeur).
  - La sortie du compilateur est lue en UTF-8 (`chcp 65001`) : les messages
    français gardent leurs accents.
- **Outils de test** :
  - étape `#edit_file` du lanceur de sessions `Mcp-Session.mjs` (remplace un texte
    exact dans un fichier : poser puis retirer une erreur volontaire) ;
  - option `-LiveCoding` de `Run-McpSession.ps1` (l’éditeur n’est pas lancé avec
    `-NoLiveCoding`).
- **Projet de vérification** : la cible éditeur désactive l’unity adaptatif
  (`bUseAdaptiveUnityBuild = false`). Sans cela, modifier un fichier le sortait de
  son groupe unity : UBT demandait 109 actions, plus que la limite de Live Coding
  (100), et Live Coding répondait seulement « cancelled ». L’outil donne maintenant
  la raison (`reason`) dans ce cas.

**Preuves réelles (5.8.4)**

| Étape | Résultat |
|---|---|
| Live Coding, éditeur ouvert, code propre | `success` (≈ 60 s) |
| Erreur volontaire `int ErreurVolontaire = ;` posée à la ligne 93 de `InputTestFixture.cpp` | `failure`, `reloaded:false`, diagnostic : fichier `InputTestFixture.cpp`, ligne 93, colonne 25, code C2059, « erreur de syntaxe : ';' » |
| Erreur retirée, message du journal modifié | `success`, `reloaded:true` ; journal de l’éditeur : « Live coding succeeded » |
| Éditeur fermé, même erreur, UBT lancé par le pont | échec, `method:"ubt"`, code de sortie 6, même diagnostic (ligne 93, colonne 25, C2059) |
| Erreur retirée, UBT | `success` : « Result: Succeeded » ; texte du compilateur sans caractère cassé |

Les preuves sont dans :
- `58-q3-livecoding/session-20261118-204627/` : `session.json`, `editor.log` ;
- `ubt-q3/session.json` : 5 étapes réussies.

Le fichier du projet de test est remis dans son état d’origine à la fin de chaque
session.

**Non vérifié : l’exécution du code rechargé.** Après un `success` de Live Coding,
la session lance une partie et vérifie que le **nouveau** message du journal
apparaît. Il n’apparaît pas : la partie exécute encore l’ancien code. Cela a été
essayé avec deux fonctions différentes, avec le même résultat (étape
`journal_code_recharge` en échec dans la preuve). La cause n’est pas trouvée :
peut-être l’éditeur lancé hors écran (`-RenderOffScreen`), ou la façon dont Live
Coding remplace les fonctions. C’est pourquoi `reloaded_note` dit : « Live Coding
annonce le correctif appliqué (son propre résultat ; l’exécution du nouveau code
n’est pas vérifiée par l’outil) ». Pour être sûr que le nouveau code tourne, fermer
l’éditeur, compiler par UBT (même outil), puis relancer l’éditeur.

**Mise à jour du 19 novembre : rechargement prouvé.** L’essai du serveur d’Epic, qui
joint la sortie Live Coding, a montré la cause. Le correctif était bien compilé, mais
son **édition de liens échouait** pour nos deux plugins (`LNK2011 objet précompilé
absent`, `LNK1120`), alors que Live Coding annonçait parfois « Success ».

Corrections :
- `compile_cpp` capte la sortie Live Coding pendant la compilation et ajoute :
  - `link_errors` (objet, code LNK, message) ;
  - `reloaded_modules` et `failed_modules` ;
  - `live_coding_output` (fin de la sortie).

  Il ne dit plus jamais « rechargé » s’il y a une erreur d’édition de liens.
- Le projet de vérification désactive aussi les PCH partagés
  (`bUseSharedPCHs = false` dans sa cible éditeur), car le correctif ne pouvait
  pas se lier avec eux.
- Cela a révélé **sept `#include` manquants** dans nos sources : les PCH partagés
  les masquaient, et ils auraient cassé la compilation chez un utilisateur
  configuré autrement. Ils sont ajoutés (`Misc/Paths.h`, `Engine/SkeletalMesh.h`,
  `Policies/CondensedJsonPrintPolicy.h` deux fois, `Math/RandomStream.h`,
  `GameFramework/Actor.h`, `Animation/AnimBlueprint.h`).

Preuve (`58-q3-livecoding/session-20261119-014613/`, **15 étapes sur 15**) :
- code propre : `success`, aucun module en échec ;
- erreur volontaire : ligne 93, C2059 ;
- correction et message modifié : `success`, `reloaded:true`, `failed_modules:[]` ;
- en partie, Delete écrit **« Delete (code rechargé) -> UCInputPlaced_0 supprimé »** :
  le nouveau code tourne sans redémarrer l’éditeur ;
- retour au message d’origine : `success`.

Le lanceur de sessions a une option `allow_error` (réponse d’erreur acceptée, les
autres attentes restent), utilisée pendant l’enquête.

**Limites**
- Les messages du compilateur dans `live_coding_output` gardent l’encodage de la
  console de l’éditeur (accents mal affichés, ex. « prÚcompilÚ »).
- Une compilation Live Coding dure environ une minute sur cette machine. Une
  compilation UBT sans changement dure quelques secondes.
- Live Coding ne prend pas en compte les changements de structure (nouvelles
  propriétés, nouvelles classes) : il faut alors fermer l’éditeur et compiler par
  UBT.
- Si UBT tourne déjà pour ce projet, le pont attend son tour (`-WaitMutex`).

## Q4 — Scène décrite en texte et appliquée

**Ce qui existe**
- **Outil `unreal_scene`** (nouveau) :
  - `export` écrit le niveau ouvert dans un fichier JSON lisible (par défaut
    `Saved/UnrealClaude/Scenes/<carte>.scene.json`, toujours dans le dossier du
    projet) ;
  - `apply` fait correspondre le niveau au fichier : il crée, modifie et supprime
    des acteurs **en une seule transaction annulable** ;
  - `apply` avec `dry_run:true` (**simulation**) liste les changements sans rien
    modifier ;
  - `undo` annule la dernière application, seulement si c’est bien la dernière
    action de l’éditeur (sinon : refus, rien n’est annulé).
- **Format** (`schema: "unrealclaude.scene"`), une entrée par acteur, repéré par son
  **label** (le nom affiché dans l’Outliner) :
  - `class` ;
  - `location`, `rotation` (tangage, lacet, roulis en degrés), `scale` (arrondis au
    millième) ;
  - `mesh` et `material` (matériau de l’emplacement 0) ;
  - `tags` ;
  - `properties` : les propriétés modifiables de l’acteur qui diffèrent de la
    valeur par défaut de sa classe ;
  - `components` : idem pour ses composants, par nom de composant.
- **Cohérent avec l’export texte existant** (`asset_text`) : même écriture JSON
  (clés triées, même indentation, même fin de ligne) et même texte de valeur des
  propriétés (ex. `"6.000000"`, `"True"`, `"(R=1,G=0,B=0,A=1)"`).
- **Règles d’application** :
  - un champ absent du fichier veut dire « ne pas toucher » ;
  - un bloc `properties` (ou un composant) présent est exact : une propriété qui
    n’y figure plus revient à sa valeur par défaut ;
  - un acteur absent du fichier est supprimé, sauf avec `delete_missing:false` ;
  - un acteur dont la classe change est remplacé ;
  - `filter` limite l’export et l’application aux labels qui commencent par un
    texte donné.
- **Sécurités** :
  - tout le fichier est vérifié avant de toucher au niveau (classe, maillage,
    matériau, propriété ou composant inconnus ; label en double ; mauvais niveau) ;
    l’erreur nomme l’acteur et le champ ;
  - après application, le niveau est relu et comparé au fichier. S’il reste une
    différence, **tout est annulé** et la différence est donnée
    (`not_matching_after_apply`) ;
  - le niveau n’est pas enregistré sur disque : on garde la main
    (`unreal_save_level`).
- `export` avec `compare_with` dit si le fichier produit est identique à un autre
  (`identical`), sinon donne la première ligne différente.
- Test C++ `UnrealClaude.Scene.FormatValidation` : fichiers invalides refusés avec
  l’acteur et le champ en cause (299 tests attendus).

**Preuves réelles (5.8.4, session `58-q4/session-20261119-003657/`, 18 étapes
réussies, éditeur en français)**

| Étape | Résultat |
|---|---|
| Export de la carte Reference | 6 acteurs ; deux exports successifs identiques |
| Fichier modifié à la main : cube monté de 50 à 150 et tourné de 45°, intensité du soleil de 6 à 3, point de départ du joueur retiré, cylindre ajouté (maillage, matériau, échelle, étiquette, ombre désactivée) | — |
| Simulation (`dry_run`) | 5 changements listés (1 création, 1 suppression, 2 acteurs modifiés), avec l’ancienne et la nouvelle valeur ; nouvel export **identique à l’original** : rien n’a bougé |
| Application | 5 changements en une transaction ; relecture : le niveau correspond au fichier |
| **Réexport** | **identique au fichier modifié** (`identical: true`) |
| Liste des acteurs | `Q4Cylindre` présent, `FixturePlayerStart` absent |
| Nouvelle application du même fichier | « rien à faire », 0 changement |
| `undo` | nouvel export identique à l’original : tout est revenu en une étape |
| Fichier avec un maillage inexistant | refusé : « Q4Cylindre : mesh introuvable /Engine/BasicShapes/Inexistant.Inexistant » ; niveau identique à l’original |

Les fichiers de scène (original, modifié, exports après chaque étape) sont copiés
dans `scenes/` du dossier de la session. Le test C++ est dans
`58-q4-automation/` (réussi).

Deux défauts trouvés pendant la preuve et corrigés :
- une case à cocher à « faux » s’exportait vide : l’application était alors
  annulée par la relecture, ce qui a montré que la sécurité marche ;
- `true` était accepté là où un texte est attendu (trouvé par le test C++).

**Limites**
- Seuls les acteurs du niveau principal visibles dans l’Outliner sont couverts : ni
  les sous-niveaux en streaming, ni les cellules World Partition non chargées.
- Les composants ajoutés à la main sur un seul acteur ne sont pas recréés : le
  fichier ne peut régler que les composants que la classe crée elle-même.
- Un seul matériau (emplacement 0) par le champ `material`.
- Les références vers d’autres acteurs (ex. parent d’attache) sont des chemins
  d’objets : elles suivent mal un acteur supprimé puis recréé.
- Les composants propres à l’éditeur (icônes, flèches) sont ignorés.

## Taille de la liste d’outils (contrôle fait pendant Q4)

Mesurée avec l’éditeur 5.8.4 connecté : **17 299 caractères** avant Q4, soit déjà
au-dessus de la limite de 16 000 à cause des outils ajoutés en Q1 à Q3. Après
raccourcissement du texte seulement (descriptions courtes des cinq nouveaux outils,
description de `wait` et des paramètres obligatoires renvoyée vers
`unreal_get_ue_context`) : **16 652 caractères**, toujours **652 de trop**.

Rien de plus n’a été retiré sans accord : ce qui reste coûte de l’information. Les
deux gisements principaux :
- les indications `destructiveHint` / `openWorldHint` répétées sur chaque outil
  (environ 2 500 caractères au total) ;
- la liste complète des opérations de `unreal_ue` (environ 2 600 caractères),
  qu’un test garde entière exprès.

Preuve : `58-q4-liste-outils/` (liste complète et taille par outil).

**Décision de l’utilisateur (19 novembre)** : les indications de sécurité restent
sur chaque outil ; la limite passe à **18 000 caractères** ; les nouveaux outils
passent par le routeur `unreal_ue`, dans des domaines ; ceux de Q1 à Q3 y sont
rangés, et leurs anciens noms restent utilisables.

## Rangement des outils de Q1 à Q3 dans des domaines de `unreal_ue`

| Domaine | Opérations | Outil appelé |
|---|---|---|
| `input` | start, status, cancel | `simulate_input` |
| `ui` | tree, click, type, screenshot | `ui` |
| `ui` | create, add, set, remove, read | `widget_blueprint` |
| `build` | compile | `compile_cpp` (UBT par le pont si l’éditeur est fermé) |

- L’appel par domaine se comporte exactement comme l’appel direct : même attente
  `wait:true` (dans `params`), même compilation par UBT quand l’éditeur est fermé.
- Les anciens noms (`unreal_simulate_input`, `unreal_ui`,
  `unreal_widget_blueprint`, `unreal_compile_cpp`) restent utilisables ; ils ne
  sont plus dans la liste. Éditeur fermé, `unreal_compile_cpp` reste listé : c’est
  le seul outil utile dans ce cas.
- L’aide complète est dans `unreal_get_ue_context {tool:"ue"}` (formats des
  étapes, paramètres) et `{tool:"simulate_input"}`, etc.
- Tests du pont : routage, opération inconnue refusée avec la liste, et contrôle
  que chaque opération annoncée existe dans le code C++ (281 tests).

**Preuve réelle (5.8.4, `58-domaines/session-20261119-005445/`, 16 étapes
réussies)** :
- lecture du Widget Blueprint par `domain:"ui"` ;
- en partie : clic par `domain:"input"` (1 objet posé), Delete par l’ancien nom
  `unreal_simulate_input` (0 objet) ;
- arbre, clic sur le bouton et capture par `domain:"ui"` ;
- opération inconnue refusée avec la liste des opérations ;
- compilation Live Coding réussie par `domain:"build"`.

**Taille de la liste après ce rangement : 15 106 caractères** (limite 18 000).

| Après | Taille de la liste |
|---|---|
| Q3 | 16 788 (calculée : 17 299 moins `scene`, avant raccourcissement) |
| Q4 | 17 299, puis 16 652 après raccourcissement du texte |
| Rangement en domaines | 15 106 |

## Réorientation après l’essai du serveur MCP d’Epic (19 novembre)

Décision de l’utilisateur : le fork ne refait pas ce qu’Epic fournit. Il devient
le complément « vérifier, mesurer, capturer, versionner, sécuriser », utilisable en
même temps que le serveur d’Epic.

Essais réels et mesures : [COMPARAISON_EPIC_MCP.md](COMPARAISON_EPIC_MCP.md).

| Point | Résultat de l’essai Epic | Décision |
|---|---|---|
| Q1 entrées | partiel (pas de position d’écran au choix, pas de molette, pas d’action Enhanced Input, rien dans le jeu empaqueté) | gardé (fait) |
| Q2 UMG | réussi en 5.8 | plus de développement ; en 5.8, utiliser `UMGToolSet` et `SlateInspectorToolset` ; le nôtre reste (seul en 5.7) |
| Q3 C++ | mauvais (ni fichier ni ligne, échecs renvoyés comme succès) | gardé ; à compléter avec la sortie Live Coding |
| Q4 scène | absent | gardé (fait) |
| Q5 terrain | Landscape absent ; PCG possible mais laborieux | gardé : Landscape et dispersion simple ; règles avancées par `PCGToolset` |
| Q6, Q7, Q10, Q11 | absents | gardés |
| Q8 matériaux | non évalué | à évaluer en le reprenant |
| Q9 DataTables | partiel (valeurs invalides acceptées sans erreur, pas d’export) | gardé en version réduite (export, import avec erreurs par ligne) |

## Étape 3 — Cohabitation des deux serveurs

**Ce qui existe**
- `Install-IntoProject.ps1` :
  - **`-WithEpicMcp`** (5.8) active `ModelContextProtocol` et `AllToolsets` dans le
    `.uproject` (copie `.uproject.avant-epic-mcp`) ;
  - il règle le démarrage automatique du serveur d’Epic et son port, dans
    `Config\DefaultEditorPerProjectUserSettings.ini` ;
  - il écrit `.mcp.json` avec « unreal » et « unreal-epic » ; si l’entrée
    « unreal-mcp » qu’écrit le générateur d’Epic existe déjà avec la même
    adresse, aucun doublon n’est ajouté ;
  - en 5.7, message clair et rien d’Epic n’est activé ;
  - un avertissement rappelle l’outil Python d’Epic et ses statistiques.
- **Ports réglables** :
  - `-Port` (le nôtre), écrit dans `Config\DefaultEngine.ini` (`[UnrealClaude]
    McpPort`) ;
  - le plugin lit aussi `-UnrealClaudeMcpPort=NNNN` et la variable
    `UNREALCLAUDE_MCP_PORT` ;
  - `-EpicPort` (Epic) ;
  - deux ports identiques sont refusés.
- `Doctor.ps1` vérifie les deux serveurs : plugin activé, port qui répond, liste
  d’outils obtenue (notre statut ; pour Epic, le protocole MCP complet :
  initialize puis tools/list), et l’absence de nom d’outil commun. Il prend notre
  port dans `.mcp.json`.
- Modèle `Templates\mcp.json.avec-epic.example` ; README « Lequel utiliser pour
  quoi », avec la mise en garde sur l’outil Python d’Epic.

**Preuves réelles** (`lot16/cohabitation/`)

| Essai | Résultat |
|---|---|
| Mini-projet 5.7, `-WithEpicMcp` | message « n’existe qu’à partir d’Unreal 5.8 : -WithEpicMcp est ignoré » ; `.mcp.json` avec « unreal » seul ; Doctor : tout est prêt |
| Mini-projet 5.8, `-WithEpicMcp` | plugins activés, ini écrit, `.mcp.json` avec les deux serveurs |
| Éditeur 5.8 ouvert **sans** commande de démarrage | les deux serveurs écoutent en 26 s (le démarrage automatique d’Epic fonctionne) ; Doctor : notre serveur 40 outils sur 3000, Epic `list_toolsets, describe_toolset, call_tool` sur 8000, aucun nom commun, « Tout est prêt » |
| Projet de test lancé avec `-UnrealClaudeMcpPort=3100` | notre serveur sur 3100 (45 outils), 3000 libre |
| Générateur d’Epic (`GenerateClientConfig ClaudeCode`) sur un `.mcp.json` existant | notre entrée « unreal » conservée, « unreal-mcp » ajoutée |

Défaut corrigé pendant l’essai : la vérification de notre serveur par Doctor
échouait, car la réponse de statut (avec la liste complète des outils) n’était pas
lisible par `ConvertFrom-Json` de PowerShell 5.1. Doctor lit maintenant les deux
champs utiles directement dans le texte.

## Étape 4 — Mode « recherche d’outils » (facultatif)

**Ce qui existe**
- Réglage `UNREAL_TOOL_LIST_MODE=search`, dans l’`env` du serveur « unreal » de
  `.mcp.json`. **Par défaut, rien ne change** : la liste complète reste.
- En mode recherche, la liste ne contient que 5 outils, comme chez Epic :
  - `unreal_status` ;
  - `unreal_find_tools` : recherche par mots ; nom, description courte,
    paramètres obligatoires et **indications de sécurité de chaque outil** ;
  - `unreal_describe_tool` : schéma complet et indications ;
  - `unreal_call_tool` : appelle un outil par son nom ; il est lui-même marqué
    « peut modifier » ;
  - `unreal_get_ue_context`.
- Les indications sont toujours données en entier. Un outil qui n’en déclare pas
  est montré avec les valeurs par défaut de MCP, donc « peut détruire ».
- Tous les noms habituels restent appelables directement.
- Le lanceur de sessions a une option `UC_VIA_CALL_TOOL=1`, qui fait passer chaque
  appel par `unreal_call_tool` ; c’est elle qui sert à prouver l’équivalence.

**Preuves réelles** (`lot16/mode-recherche/`, 5.8.4)

| Essai | Résultat |
|---|---|
| Liste en mode recherche | **1 930 caractères** (contre 15 106 en mode normal) |
| `verif-defauts-b` (lot 14, nombreux outils) rejoué entièrement par `unreal_call_tool` | 63/63 |
| `lot16-q4-scene` par `unreal_call_tool` | 18/18 |
| `lot16-domaines` par `unreal_call_tool`, comparé au même jeu en mode normal | 15/16 dans les deux modes, avec **les mêmes réponses étape par étape** ; l’échec est la compilation Live Coding dans les deux modes (voir plus bas) |
| `lot16-mode-recherche` : recherche « capture », recherche complète, description, outil inconnu refusé, statut, domaine `ui` et appel direct par `unreal_call_tool` | 8/8 |

Le mode recherche est donc **prouvé équivalent** sur ces sessions. Il reste
facultatif, comme demandé, et le mode normal reste celui par défaut.

**Point ouvert découvert (Q3)** : la compilation Live Coding par `domain:"build"`
échoue maintenant dans les deux modes. UBT répond « Succeeded », sans
diagnostic, mais Live Coding renvoie « failure ». Cela concorde avec les erreurs
d’édition de liens (LNK2011) vues dans la sortie Live Coding de l’essai Epic. À
traiter avec la reprise de Q3 : lire la sortie Live Coding et en donner les
erreurs.

## Q10 — Taille du jeu empaqueté

**Ce qui existe** : `unreal_ue { domain:"package", operation:"size" }`, exécuté par le
**pont lui-même**, donc éditeur ouvert ou fermé. Paramètres :
`package` (dossier du jeu), `output` (rapport JSON), `compare_with` (rapport
précédent), `budget` (`total_mb`, `folders`, `kinds`, `files`).

Le rapport donne :
- le total ;
- les fichiers par dossier et par type ; les symboles `.pdb` sont signalés
  « inutiles aux joueurs » ;
- les conteneurs `.pak`, `.utoc` et `.ucas` ;
- le **contenu des conteneurs**, listé par l’outil `UnrealPak -List` du moteur,
  regroupé par dossier (`/Game/Maps`, `/Engine/…`, plugins) et par type
  (cartes, assets, données lourdes, code des shaders) ;
- les 15 plus gros fichiers et les 15 plus grosses entrées ;
- la comparaison avec un rapport précédent ;
- le verdict de budget, règle par règle : un dépassement est une erreur, avec les
  chiffres.

**Preuve réelle** (`lot16/q10/`, session `lot16-q10-paquet.json`, 5 étapes
réussies, éditeur fermé) :
- paquet d’avant le lot 16 : 899,69 Mo, 1 082 entrées listées ;
- paquet actuel : 900,84 Mo, 1 083 entrées. La comparaison donne +1,15 Mo, dont
  la nouvelle carte InputTest (`/Game/Maps` 0,03 → 0,04 Mo). Budget respecté
  (total 2 000 Mo, `/Game/Maps` 5 Mo, `.pdb` 400 Mo) ;
- budget dépassé, signalé en erreur : « total 900.84 Mo > 800 Mo ; fichier
  UCVerificationGame.pdb 350.93 Mo > 0 Mo » ;
- dossier absent et opération inconnue : refus clairs.

Constats utiles sur notre jeu de test :
- **351 Mo de `.pdb`**, soit 39 % du paquet, et inutiles aux joueurs ;
- 98 Mo pour le seul plugin NNEDenoiser.

**Limite** : le « type » est la nature du fichier dans le conteneur (carte, asset,
données lourdes, shaders), pas la classe Unreal (texture, maillage…). La classe
demanderait le registre d’assets de l’éditeur.

Taille de la liste d’outils : inchangée en mode recherche (1 930) ; en mode normal,
la description du routeur gagne deux lignes (environ 100 caractères, autour de
15 200).

## Q6 — Planche de modèles

**Ce qui existe** : `unreal_ue { domain:"board", operation:"contact_sheet" }` (outil
`board`) produit **une seule image PNG en grille** :
- `assets` : maillages statiques ou squelettiques, photographiés dans une **scène
  isolée**. Tous ont le même éclairage : une lumière principale, deux lumières
  d’appoint, une lumière d’ambiance, et une exposition fixe ;
- `actors` : acteurs du niveau, montrés seuls, avec l’éclairage du niveau ;
- **le nom écrit sous chaque case** ;
- cadrage automatique d’après la taille de l’objet ;
- option `angles` (trois_quarts, face, cote, dos, dessus), une colonne par angle ;
- `tile`, `columns`, `output` ;
- la réponse donne le fichier, la taille et chaque case (nom, angle, position,
  dimensions en cm). Une case sans géométrie (une lumière, par exemple) est
  signalée.

Tout est vérifié avant de rendre quoi que ce soit : un asset introuvable ou un angle
inconnu est refusé, et rien n’est capturé.

**Preuve réelle** (`58-q6/`, session `lot16-q6-planche.json`, 5 étapes
réussies ; images `q6-formes.png`, `q6-angles.png`, `q6-acteurs.png` relues à
l’œil) :
- 6 maillages (cube, sphère, cylindre, cône, plan, cube squelettique) : grille de
  3 × 2 en 0,4 s, objets entiers, toutes les faces lisibles ;
- 2 maillages × 3 angles : une ligne par maillage, une colonne par angle ;
- 3 acteurs du niveau : le cube et le sol, chacun seul ; le soleil est signalé
  sans géométrie.

Défauts trouvés en relisant les images, puis corrigés :
- cadrage trop serré au premier essai (objets coupés) ;
- faces à l’ombre invisibles sur fond noir : deux lumières d’appoint ajoutées.

**Limites**
- Fond noir pour les assets.
- Les textures en streaming n’ont que 4 images pour se charger, car la planche est
  faite d’un seul appel. Une texture très lourde peut apparaître floue.

## Q9 — DataTables (version réduite)

Epic sait créer une table et écrire des lignes. Il lui manque l’export et des erreurs
fiables. Cette version réduite fait seulement cela.

**Ce qui existe** : `unreal_ue { domain:"datatable" }` (outil `datatable`) :
- `export` : table vers un fichier `.csv` ou `.json` (le format suit l’extension) ;
- `import` : fichier vers la table, **vérifié cellule par cellule** avant tout
  changement. Chaque valeur est convertie dans le type de sa colonne ; une valeur
  invalide ou une colonne inconnue est refusée avec la ligne du fichier, la
  ligne de table, la colonne et la valeur, et **la table n’est pas touchée**.
  Puis l’import est appliqué en une étape annulable et la table est enregistrée.
  Une colonne absente du fichier n’est qu’un avertissement (valeur par défaut) ;
- `row_struct` crée une table manquante, **seulement après** une vérification
  réussie.

**Pourquoi c’est nécessaire** : l’importeur CSV du moteur lui-même accepte « abc »
pour un nombre et enregistre la valeur par défaut, sans rien signaler. C’est vu dans
notre premier essai, et c’est la cause du défaut relevé chez Epic.

**Preuve réelle** (`58-q9/`, session `lot16-q9-datatable.json`, 11 étapes
réussies) :
- table créée depuis un CSV (structure `CharacterStatsRow`), 2 lignes,
  enregistrée ;
- exports JSON et CSV ;
- CSV avec « abc » refusé : ligne 3, ligne de table `Voleur`, colonne
  `BaseHealth`, valeur « abc ». La table relue a toujours 2 lignes ;
- réimport du JSON exporté : réussi ;
- JSON refusé : « beaucoup » pour `BaseHealth` et colonne « Inconnue », ligne 3 ;
- table absente sans `row_struct` : refus clair.

## Q7 — Import en série avec manifeste

**Ce qui existe** : `unreal_ue { domain:"import", operation:"folder" }` (outil
`import_batch`) importe un dossier entier :
- fichiers glb, gltf, fbx, obj, png, jpg, tga, exr ; sous-dossiers reproduits ;
- **les mêmes réglages pour tous**, appliqués après l’import à ce que chaque
  fichier a produit :
  - maillages : `scale`, `collision_box`, `lightmap_uv`, `nanite` ;
  - textures : `srgb`, `texture_compression` ;
- tâches d’import natives du moteur : ni script, ni dialogue ;
- un **manifeste** (`Saved/UnrealClaude/ImportManifests/`) garde, par fichier,
  l’empreinte SHA-1 de la source, l’empreinte des réglages et les assets produits.
  L’essai suivant ne réimporte que ce qui a changé, et dit pourquoi (« source
  modifiée » ou « réglages modifiés ») ;
- **rapport par fichier** : created, reimported, unchanged ou error. Un fichier en
  erreur n’empêche pas les autres ;
- `dry_run` liste ce qui se passerait, sans rien importer.

**Preuve réelle** (`58-q7/`, session `lot16-q7-import.json`, **14 étapes
réussies**) :
- dossier avec box.fbx (sous-dossier), box.glb et une texture PNG :
  - simulation : 3 « would_be_created » ;
  - premier import (échelle 2, collision) : 3 créés, matériaux du glb compris ;
    **taille mesurée 200 × 400 × 100 cm** pour une boîte source de
    100 × 200 × 50 ;
  - nouvel import : 3 inchangés ;
- texture remplacée : 1 réimporté (« source modifiée »), 2 inchangés ;
- réglages changés (échelle 1) : 3 réimportés (« réglages modifiés »), taille
  remesurée 100 × 200 × 50 cm, donc l’échelle ne s’additionne pas ;
- faux fichier `casse.fbx` : erreur pour lui seul, les 3 autres inchangés ;
- réglage inconnu : refusé avant tout import.

Défaut trouvé par la mesure, puis corrigé : le réglage d’échelle de compilation
(`BuildScale3D`) était annoncé comme appliqué mais **ignoré** pour les maillages
importés par Interchange (la taille restait 100 × 200 × 50). L’échelle est
maintenant appliquée à la géométrie elle-même, et la réponse donne la taille
obtenue (`size_cm`).

**Limite** : les réglages d’import propres à chaque format (options FBX ou
Interchange) ne sont pas exposés ; ce sont les réglages communs ci-dessus qui
sont appliqués après l’import.

## Q5 — Terrain et végétation

Le serveur d’Epic n’a **aucun outil de Landscape**. Pour des règles de dispersion
avancées, il faut utiliser son `PCGToolset`. Ce point fait le reste.

**Ce qui existe** : `unreal_ue { domain:"terrain" }` (outil `terrain`) :
- `landscape` : Landscape créé depuis une **carte de hauteurs 16 bits**
  (`.r16`/`.raw` carré, ou PNG en niveaux de gris) :
  - taille en mètres (`size_m`) et dénivelé (`height_m`) ;
  - nombre de composants, la carte étant ramenée à une résolution valide ;
  - **couches peintes depuis des masques** (`layers: [{name, mask}]`) : les
    objets de couche sont créés, puis les poids relus après fusion ;
  - matériau en option ;
  - la réponse donne des hauteurs relues à quelques points et le poids moyen
    de chaque couche ;
- `scatter` : instances dans **un seul composant HISM** (instanciation
  hiérarchique), posées à la hauteur du terrain, avec rotation aléatoire,
  `seed` et `scale_range` :
  - soit depuis une **liste de points** ;
  - soit depuis un **masque de densité** et un nombre voulu ;
  - les points hors du terrain sont comptés.

**Preuve réelle** (`58-q5/`, session `lot16-q5-terrain.json`, **14 étapes
réussies**) :
- carte vierge avec soleil, atmosphère et lumière du ciel, enregistrée sous
  `/Game/Maps/Q5Terrain` ;
- **terrain de 2 km**, 1 009 × 1 009 sommets, 64 composants, dénivelé 200 m :
  - hauteur relue au centre : −16,03 m, exactement la valeur attendue d’après
    la carte ;
  - couches « Herbe » et « Roche » : poids moyens relus **0,784 et 0,215**,
    identiques aux masques ;
- **10 000 arbres** (cônes de 2 à 4 m) répandus d’après un masque de forêt :
  10 000 instances, aucune hors du terrain ;
- 4 points posés à la main : 3 posés, 1 signalé hors du terrain ;
- captures en vue haute et en vue basse (`terrain-vue-haute.png`,
  `terrain-vue-basse.png`) : collines et arbres visibles ;
- **mesure de performance** en partie dans l’éditeur, en 1920 × 1080 : image
  médiane 30,9 ms (p95 46,5), **limitée par le thread de jeu** (31,2 ms), GPU
  10,9 ms, 238 appels de dessin ;
- carte de hauteurs absente et opération inconnue : refus clairs.

Défaut trouvé pendant la preuve, puis corrigé : les poids des couches relus
valaient 0. Les poids importés restent dans la couche d’édition jusqu’à leur
fusion : l’outil force maintenant cette fusion avant de relire.

**Limites**
- Pas de matériau de terrain fourni : sans matériau, les couches sont peintes et
  relues, mais pas visibles à l’écran.
- Le terrain est une seule pièce, sans World Partition ni régions.
- La mesure dans l’éditeur ajoute la charge de l’éditeur au thread de jeu. **Dans
  le jeu empaqueté** (`58-q5/paquet/`, 3 passages de 10 s, 1920 × 1080), le même
  terrain avec ses 10 000 arbres donne **4,59 ms** par image en médiane (p95
  4,82 ms), limité par la carte graphique (4,40 ms).

## Q8 — Matériaux et shaders (version réduite)

**Essai d’Epic** : `MaterialTools.recompile` renvoie bien l’erreur d’un matériau,
avec le texte HLSL (« expected expression »), en 1,2 s. Ce qui lui manque, c’est
d’**attendre la fin de la compilation** avant une capture ou une mesure. C’est
aussi indispensable en 5.7, où Epic n’existe pas.

**Ce qui existe** : `unreal_ue { domain:"shaders" }` (outil `shaders`) :
- `status` : nombre de compilations de shaders et d’assets en cours ;
- `wait` : attend qu’il n’en reste plus (avec `timeout_seconds`) et dit combien
  de temps cela a pris ;
- `compile` : recompile **réellement** un matériau (comme le bouton Appliquer de
  l’éditeur de matériau), attend la fin, et rend ses erreurs.

**Preuve réelle** (`58-q8/`, session `lot16-q8-shaders.json`, **8 étapes
réussies**) :
- matériau volontairement cassé `M_UCShaderErreur` (nœud Custom avec
  `return 1 +;`, créé par le test de préparation
  `UCFixture.CreateBrokenMaterial`) : **6 erreurs** rendues en 0,73 s, dont
  « error: expected expression / return 1 +; » ;
- matériau sain : compilé sans erreur, file vide ;
- ouverture de la carte du terrain (Q5), puis `wait` : 1 compilation d’asset en
  attente au départ, aucune après 0,06 s ; capture prise ensuite ;
- matériau absent et opération inconnue : refus clairs.

Défaut trouvé pendant la preuve, puis corrigé : le premier `compile` répondait
« sans erreur » en 0,01 s sur le matériau cassé. La simple notification de
modification ne recompilait rien ; l’outil force maintenant la recompilation du
rendu et attend sa fin.

## Défaut corrigé : empaquetage impossible quand le port 3000 est pris

Pendant la cuisson (cook), le moteur charge notre plugin, qui démarrait son serveur
MCP. Comme un éditeur occupait déjà le port 3000, le moteur a compté une erreur,
« HttpListener unable to bind », et l’empaquetage a échoué (code 25). Chez un
utilisateur, cela arrive dès qu’il empaquette avec l’éditeur ouvert. Le serveur
MCP ne démarre plus pendant un commandlet (cook, resave…).

## Q11 — Captures dans le jeu empaqueté

**Ce qui existe** : scénario GameTest intégré **`UC.Capture`**
(`-GameTest=UC.Capture -GameTestCapture=<fichier>`, ou `RunGameTest.ps1
-CaptureFile`). Le fichier JSON contient :
- des étapes d’entrée facultatives, jouées avant les captures (comme `UC.Input`) ;
- les vues :
  - `{"screen": true}` : **l’écran du joueur avec son interface** ;
  - `{"position", "target", "fov"}` : caméra placée, sans interface ;
- la taille et le dossier de sortie.

Chaque PNG est contrôlé : une image uniforme (noire, vide) fait **échouer** le
scénario. Le contrôle mesure l’écart de luminosité entre 144 blocs moyennés, ce
qui ne se laisse pas tromper par le grain de l’image.

**Preuve réelle** (`q11/`, jeu 5.8.4 empaqueté, carte InputTest) :
- clic simulé, puis 3 captures :
  - écran du joueur en 1920 × 1080, **avec l’interface** (titre « Interface de
    test », bouton « Poser une sphère », champ « Votre nom », pastille) et la
    sphère posée par le clic ;
  - deux vues placées en 960 × 540 ;
  - écarts 30,1, 9,98 et 32,0 : aucune image uniforme, scénario réussi ;
- vue tournée vers le vide : écart 1,43, image jugée uniforme, **scénario en
  échec**, comme attendu.

Défauts trouvés pendant la preuve, puis corrigés :
- l’interface n’apparaissait pas dans le jeu empaqueté. Le Widget Blueprint de
  test n’est chargé que par son chemin, donc rien ne le référence et le paquet ne
  le contenait pas. Le projet de vérification a maintenant un `DefaultGame.ini`
  qui fait toujours emballer `/Game/UI` ;
- la première détection d’image vide se laissait tromper par le grain : un ciel
  bleu nuit uni passait. Elle mesure maintenant des blocs moyennés.

## Revérification finale (19 novembre, 02:41 – 03:32)

Les trois configurations ont été rejouées depuis le même code : compilation, suite
C++ complète, 7 suites MCP réelles et 14 sessions de rejeu (lots 14 et 16). Script
local `run-lot16.ps1`. Preuves : `lot16/final-57/`, `final-58/` et
`final-epic/`, chacun avec son `resume.txt`.

| Vérification | 5.7.4 | 5.8.4 sans Epic | 5.8.4 avec Epic (serveur d’Epic actif sur 8000) |
|---|---|---|---|
| Compilation (sans PCH partagés) | réussie | réussie | réussie |
| Suite C++ | **299/299** | **299/299** | **299/299** |
| Suites MCP Play, Blueprint, Capture, Benchmark, Asset, Refusal, Diagnostics | 7/7 | 7/7 | 7/7 (*) |
| Sessions lot 14 (verif-defauts-b 63, rejeu-claude-lot14 32, restes-contre-essai 18) | toutes réussies | toutes réussies | toutes réussies |
| Sessions lot 16 (Q1 21, Q2 25, Q3 Live Coding 15, Q4 18, Q5 14, Q6 5, Q7 14, Q8 8, Q9 11, domaines 16, mode recherche 8) | toutes réussies | toutes réussies (**) | toutes réussies |
| Éditeur fermé : Q3 par UBT (5), Q10 taille du paquet (5) | — | réussies | — |

(*) Diagnostics a d’abord échoué avec Epic : la copie du projet n’avait pas de
rapport de plantage de test (dossier `Saved` non copié). Après copie de ce
rapport, 6/6.

(**) Q2 a d’abord échoué sur ses 6 étapes de création : le Widget Blueprint
existait déjà depuis l’essai précédent et l’outil refuse, à juste titre, de
l’écraser. Le script efface maintenant cet asset de test avant les sessions ;
rejouée, Q2 est entièrement réussie.

Défauts trouvés pendant cette revérification, puis corrigés :
- en 5.7, sans PCH partagés, trois `#include` manquaient encore
  (`WeakObjectPtr`, `Blueprint`, `EdGraphSchema`) ;
- le test de préparation du matériau cassé **plantait** quand le matériau
  existait déjà. Il est maintenant réutilisé.

**Taille de la liste d’outils, finale** : 15 485 caractères en mode normal (29
entrées), 1 930 en mode recherche, sous la limite de 18 000, identique sur les
trois configurations.

| Après | Mode normal | Mode recherche |
|---|---|---|
| Q3 | ≈ 16 800 | — |
| Q4 (puis raccourcissement) | 17 299, puis 16 652 | — |
| Rangement en domaines | 15 106 | — |
| Mode recherche (étape 4) | 15 106 | 1 930 |
| Q10, Q6, Q9, Q7, Q5, Q8 (une ligne de routeur par domaine, raccourcies) | 15 485 | 1 930 |

## Paquets finaux

`final57` (5.7) et `final58` (5.8) ont été reconstruits par `BuildPlugin.ps1` (03:39 et 03:40) :
statut « passed », **0 erreur et 0 avertissement**. Une première construction avait montré
un avertissement de dépréciation (`UStaticMesh::NaniteSettings` dans `import_batch`) : il est
corrigé par l’accesseur `GetNaniteSettings()`. Les paquets précédents sont gardés sous
`final5x-avant-lot16` (et `-b` pour celui de la construction avec l’avertissement). Rapports :
`lot16/build-final57/` et `lot16/build-final58/`.

Rien ne reste à faire pour ce lot.
