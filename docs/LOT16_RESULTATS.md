# Lot 16 : ce qui manquait par rapport au travail quotidien sur un jeu Godot

État au 18 novembre 2026. Les points sont traités un par un, dans l'ordre demandé.
Chaque point n'est poussé sur `origin` qu'une fois vérifié. Les preuves sont relatives à
`lot0-validation/lot16/` (dossier `…\01a1e0d0-…\lot0-validation`).

| Point | État |
|---|---|
| Q1 — entrées simulées (partie dans l'éditeur et jeu empaqueté) | **Vérifié** (5.8.4 ; 5.7.4 à la revérification finale) |
| Q2 — interface (UMG) | **Vérifié** (5.8.4 ; 5.7.4 à la revérification finale) |
| Q3 à Q11 | voir les sections suivantes |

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
