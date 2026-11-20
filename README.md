# UnrealClaude

> **Fork de vérification pour UE 5.7.4 et 5.8.4**, validé par de vrais essais
> sur les deux moteurs : 299 tests C++ réussis, 7 suites MCP réelles réussies,
> jeu empaqueté, scénarios GameTest, imports GLB/FBX.
> [État détaillé](docs/PROGRESSION.md) · [Portage 5.8.4](PORTAGE_5.8.md)
> · [Passation](PASSATION_CLAUDE.md)
>
> **Démarrage rapide (Windows, en français)**
> 1. Installer Node.js LTS (https://nodejs.org).
> 2. `Scripts\Install-IntoProject.ps1 -Project C:\...\MonJeu.uproject -Engine 5.7`
>    (ou `5.8`) : copie le plugin, installe le pont, écrit `.mcp.json`.
> 3. `Scripts\Doctor.ps1 -Project C:\...\MonJeu.uproject` : tout doit être « OK ».
> 4. Ouvrir le projet dans Unreal, puis lancer `claude` à la racine du projet.
>
> Guide : [Brancher Claude Code](docs/BRANCHER_CLAUDE_CODE.md) · Nouveau jeu :
> [modèle de projet](Templates/ProjetJeu/README.md). Les descriptions amont plus
> bas (en anglais) décrivent le plugin d'origine.

### Ce qui simplifie le travail d'une IA (lot 14)

Aucun outil ni paramètre existant n'a été renommé ou retiré ; tout ce qui suit
s'ajoute. Détails et mesures : [résultats du lot 14](docs/LOT14_RESULTATS.md).

| Ajout | Effet |
|---|---|
| `wait: true` (+ `timeout_seconds`) sur `play_session`, `capture_board`, `benchmark_scene`, `automation_run` | un seul appel renvoie le résultat final ; le mode reçu + `status` reste disponible |
| `detail: "court"` (par défaut) ou `"complet"` sur `blueprint_text` read, `asset_text`, `blueprint_query` get_nodes | réponses courtes : la lecture d'un Blueprint vide passe de 16 500–23 900 à ~570 caractères |
| `asset_path` partout (alias de `blueprint_path` / `object_path`) ; `create` accepte `asset_path` seul | un seul nom de chemin à retenir |
| `spawn_actor` : `mesh` et `material` ; le nom demandé devient aussi le libellé | un objet visible en un appel |
| `unreal_batch` | plusieurs spawn / set_property / move / delete en une transaction annulable ; un échec annule tout et nomme l'action fautive |
| `capture_board` : vue `{actor_name, angle: dessus\|face\|cote\|trois_quarts}` et `same_as: <request_id>` | cadrer un objet sans calculer de coordonnées ; avant/après au cadrage identique (`pairs`) |
| `unreal_save_level` | enregistrer le niveau ouvert |
| `unreal_get_ue_context { tool: "<nom>" }` | aide complète d'un outil (la liste d'outils est passée de 31 678 à 14 856 caractères ; les formats de `batch` et des vues de capture y restent entiers) |
| erreurs actionnables | ex. « operation manquante : export, read, manifest, export_all » |

### Mesures de performance fiables (lot 15)

`unreal_benchmark_scene` garde ses paramètres et en gagne ; détails et chiffres :
[résultats du lot 15](docs/LOT15_RESULTATS.md).

| Ajout | Effet |
|---|---|
| `target: "package"` + `package: <.exe>` (ou `Scripts\RunGameBench.ps1`) | mesure dans le **jeu empaqueté** (compagnon `-GameBench`), sans le poids de l'éditeur |
| `width` / `height` (défaut 1920 × 1080), `quality` (bas, moyen, haut, epique) | taille et qualité **relues** après réglage ; fenêtre réelle ou hors écran indiquée ; écart signalé |
| `runs` (≥ 3 conseillé) et `operation: "compare"` (`before` / `after` : request_id ou fichier) | écarts médiane / p95 / p99 en ms et %, verdict « plus lent », « plus rapide » ou « dans le bruit » selon la dispersion entre passages |
| `path` : `[{position, target}, ...]` | la caméra suit le trajet ; résultats par segment et 5 pires instants avec la position de la caméra |
| `limited_by` | une ligne : logique du jeu, préparation du rendu, carte graphique ou limite d'images (dont le plafond de 120 i/s de l'éditeur), avec la règle |
| `memory` | mémoire vidéo utilisée et budget (DXGI), mémoire du processus (moyenne, pic), textures en streaming |
| `stat_unit: true` | contrôle croisé avec `stat unit` dans le même rapport |

### Tester un jeu comme un joueur, interface, compilation C++ (lot 16)

Points Q1 à Q11 faits et vérifiés en 5.7.4, en 5.8.4 et en 5.8.4 avec le serveur
d’Epic. Détails, preuves et limites :
[résultats du lot 16](docs/LOT16_RESULTATS.md).

| Ajout | Effet |
|---|---|
| `unreal_simulate_input` | touches, clics (pixel ou point du monde), molette, souris, actions Enhanced Input, envoyés au viewport de la partie en cours comme un vrai périphérique |
| scénario GameTest `UC.Input` (`Scripts\RunGameTest.ps1 -InputFile <json>`) | les mêmes étapes dans le **jeu empaqueté**, avec un résultat attendu (étiquette, nombre d'objets) |
| `get_level_actors` avec `world: "pie"` | liste des acteurs de la partie en cours |
| `unreal_widget_blueprint` | créer et modifier un Widget Blueprint (texte, bouton, image, champ, boîtes, ancrages…), compilé et enregistré à chaque étape |
| `unreal_ui` | pendant la partie : arbre des widgets avec leurs pixels, clic et saisie de texte par le nom, capture du jeu **avec** son interface |
| `unreal_compile_cpp` | compile le C++ : Live Coding si l'éditeur est ouvert, UBT par le pont s'il est fermé ; erreurs `{file, line, column, code, message}` ; dit si Live Coding annonce le code rechargé (exécution du nouveau code non vérifiée, voir le doc) |
| `unreal_scene` | le niveau en fichier JSON lisible (`export`) ; `apply` fait correspondre le niveau au fichier (créer, modifier, supprimer) en une transaction annulable, `dry_run` liste les changements sans les faire, `undo` annule |

Depuis le rangement en domaines, les outils de Q1 à Q3 s’appellent aussi par
`unreal_ue` : `domain:"input"`, `"ui"` et `"build"`. Les anciens noms
ci-dessus restent utilisables. Les ajouts suivants passent tous par
`unreal_ue` ; l’aide complète s’obtient par `unreal_get_ue_context {tool:"ue"}`.

| Domaine de `unreal_ue` | Effet |
|---|---|
| `terrain` (landscape, scatter) | Landscape depuis une carte de hauteurs 16 bits (taille, dénivelé, couches peintes depuis des masques) ; instances (HISM) posées sur le terrain depuis des points ou un masque de densité |
| `board` (contact_sheet) | une seule image PNG en grille de modèles, même éclairage, nom sous chaque case, plusieurs angles |
| `import` (folder) | import d’un dossier entier, mêmes réglages pour tous, manifeste : seul ce qui a changé est réimporté ; rapport par fichier |
| `shaders` (status, wait, compile) | attendre la fin de la compilation avant une capture ou une mesure ; erreurs d’un matériau |
| `datatable` (export, import) | DataTable en CSV ou JSON ; import vérifié cellule par cellule (ligne, colonne, valeur), table intacte en cas d’erreur |
| `package` (size) | poids du jeu empaqueté par dossier, type et conteneur ; comparaison avec un paquet précédent ; budget avec verdict (exécuté par le pont, éditeur fermé possible) |

Jeu empaqueté : scénario GameTest `UC.Capture` (`RunGameTest.ps1 -CaptureFile`),
qui produit des captures de l’écran du joueur avec son interface, ou de caméras
placées. Liste d’outils : mode « recherche d’outils » facultatif
(`UNREAL_TOOL_LIST_MODE=search` dans l’`env` du serveur), 5 outils au lieu de 25.

### Tester le jeu empaqueté en une commande (lot 17)

Un fichier de scénario (`Tests\VerificationGame\Scenarios\*.json`) décrit une
partie : carte, gestes du joueur, résultat attendu, captures, mesure. Une seule
commande joue, vérifie, capture, compare et mesure, puis donne un verdict :

```powershell
.\Scripts\RunGameScenario.ps1 -Scenario Tests\VerificationGame\Scenarios\poser-une-sphere.json -Executable <jeu>\Windows\UCVerificationGame.exe
```

| Étape | Ce qui est vérifié |
|---|---|
| partie | gestes envoyés au jeu empaqueté (`UC.Input`), puis résultat attendu : étiquette et nombre d’objets (`expect`) |
| images | chaque capture est comparée à sa **référence** (`<scénario>.references\<nom>.png`) par blocs de 16 × 16 pixels, ce qui ignore le grain ; une **image des différences** montre en rouge ce qui a changé. Sans référence, elle est créée. `-UpdateBaseline` accepte les nouvelles images. |
| performance | mesure dans le jeu (`RunGameBench`), ajoutée à l’**historique** `<scénario>.performances.jsonl` ; verdict « plus lent », « plus rapide » ou « stable » par rapport à la dernière mesure acceptée, au-delà du bruit : deux fois l’écart entre passages, et au moins 10 % (deux lancements du même jeu varient jusqu’à 8 % sur ce PC ; réglable par `tolerance.performance_percent`). Une mesure dont les passages s’écartent de plus de 10 % est « instable » : notée, jamais prise comme référence. `-AcceptPerformance` fait de la mesure la nouvelle référence. |

Sortie : `rapport.json`, `resume.txt` en français, code 0 seulement si tout va
bien ; sinon chaque problème est nommé. La fenêtre du jeu est fixe (1280 × 720 par
défaut, `window` dans le scénario) pour que deux passages donnent la même image.
Le pont MCP ne lance pas de script PowerShell (il faudrait contourner la politique
d’exécution) ; depuis le lot 18 il lance le même test en Node (ci-dessous). Détails et
preuves : [résultats du lot 17](docs/LOT17_RESULTATS.md).

#### Lot 18 : plus sûr, et lançable par le pont MCP

- **Rien n’est appris d’un passage raté** : si la partie échoue (résultat attendu manqué,
  capture uniforme, pas de rapport), aucune image de référence n’est créée ni modifiée,
  le jeu n’est pas mesuré, et `-UpdateBaseline` / `-AcceptPerformance` sont refusés avec un
  message clair. La première mesure ne devient la référence que si tout le passage réussit.
- **Références par machine** : chaque référence porte la signature de la machine (carte
  graphique, pilote, RHI, qualité, taille). Celle d’une autre machine donne « référence
  d’une autre machine » au lieu de « différente » ou « plus lent » ; `-AddMachineBaseline`
  crée celles de cette machine (`<références>\machines\<clé>\`).
- **Toujours un rapport** : `rapport.json`, `resume.txt` et `GAME_SCENARIO_REPORT=` sont
  écrits dans tous les cas ; code **0** réussi, **1** test en échec, **2** scénario,
  exécutable ou outil invalide. Un champ inconnu du scénario donne un avertissement.
- **Sans PowerShell** : `node Scripts\RunGameScenario.mjs --scenario … --executable …`
  (mêmes options), ou depuis Claude par le pont MCP :
  `unreal_ue {domain:"gametest", operation:"scenario", params:{scenario, executable}}`
  (éditeur ouvert ou non ; seul un jeu Unreal empaqueté est lancé). `RunGameScenario.ps1`
  appelle ce même code. Détails : [résultats du lot 18](docs/LOT18_RESULTATS.md).

### Avec le serveur MCP d’Epic (Unreal 5.8) : lequel utiliser pour quoi

Unreal 5.8 fournit son propre serveur MCP (plugins expérimentaux
`ModelContextProtocol` et `AllToolsets`, port 8000). Il est absent de la 5.7. Les
deux serveurs **fonctionnent ensemble** dans le même éditeur. Essais réels et
mesures : [comparaison](docs/COMPARAISON_EPIC_MCP.md).

| Pour… | Utiliser |
|---|---|
| **Construire et éditer** : Widget Blueprints, PCG, matériaux, Blueprints, Niagara, Sequencer, DataTables (création et lignes), réglages, plug-ins | **Epic** : par exemple `UMGToolSet`, `PCGToolset`, `editor_toolset…DataTableTools`, `SlateInspectorToolset` pour l’interface de l’éditeur et de la partie |
| **Tester** : entrées de joueur (pixel, point du monde, molette, Enhanced Input), jeu empaqueté (GameTest), tests d’automatisation avec rapport | **notre fork** |
| **Mesurer** : performances (éditeur et jeu empaqueté, comparaison avec verdict) | **notre fork** |
| **Capturer** : planches de captures avant/après, capture du jeu avec son interface | **notre fork** |
| **Versionner** : niveau et Blueprints en texte lisible (`unreal_scene`, `asset_text`, `blueprint_text`) | **notre fork** |
| **Compiler le C++** avec l’erreur à la bonne ligne, éditeur ouvert ou fermé | **notre fork** (`domain:"build"`) |
| Unreal **5.7** | **notre fork** seulement |

Installation des deux :

```powershell
.\Scripts\Install-IntoProject.ps1 -Project C:\...\MonJeu.uproject -Engine 5.8 -WithEpicMcp
.\Scripts\Doctor.ps1 -Project C:\...\MonJeu.uproject
```

`-WithEpicMcp` :
- active les deux plugins d’Epic ;
- règle le démarrage automatique de leur serveur ;
- écrit dans `.mcp.json` les serveurs « unreal » (le nôtre, port 3000) et
  « unreal-epic » (Epic, port 8000).

Les ports se règlent avec `-Port` et `-EpicPort`. En 5.7, l’option est ignorée
avec un message. `Doctor.ps1` vérifie les deux serveurs : plugin activé, port qui
répond, liste d’outils obtenue, aucun nom d’outil en commun.

> **Mise en garde sur le serveur d’Epic.**
> - Son outil Python (`execute_tool_script`) s’exécute **sans seconde
>   confirmation** : un script peut appeler n’importe quel outil, y compris ceux
>   qui modifient ou suppriment, et peut lire des fichiers du disque.
> - Ses trois méta-outils n’ont aucune indication de sécurité. Autoriser
>   `call_tool` une fois revient à tout autoriser.
> - Il envoie des statistiques d’utilisation, actives par défaut
>   (`ModelContextProtocol.EnableAnalytics`).
>
> Chez nous, les scripts gardent une confirmation dans l’éditeur.

![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.7-313131?style=flat&logo=unrealengine&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat&logo=c%2B%2B&logoColor=white)
![Platform](https://img.shields.io/badge/Platform-Win64%20%7C%20Linux%20%7C%20Mac-0078D6?style=flat&logo=windows&logoColor=white)
![Claude Code](https://img.shields.io/badge/Claude%20Code-Integration-D97757?style=flat&logo=anthropic&logoColor=white)
![MCP](https://img.shields.io/badge/MCP-20%2B%20Tools-8A2BE2?style=flat)
![License](https://img.shields.io/badge/License-MIT-green?style=flat)

**Claude Code CLI integration for Unreal Engine 5.7** - Get AI coding assistance with built-in UE5.7 documentation context directly in the editor.

> **Supported Platforms:** Windows (Win64), Linux, and macOS (Apple Silicon). Claude Opus 4.7 and its Claude Code release supported.
## Overview

UnrealClaude integrates the [Claude Code CLI](https://docs.anthropic.com/en/docs/claude-code) directly into the Unreal Engine 5.7 Editor and runs a MCP server for access to other coding agents.

<p align="center">
  <img width="45%" height="400" alt="Screenshot in editor chat" src="https://github.com/user-attachments/assets/5eff6f0d-8900-485c-b692-141bfb45d397" />
  <img width="45%" height="500" alt="Screenshot claude code" src="https://github.com/user-attachments/assets/abcd41ce-7caf-4e7b-87b8-39a406d29cd5" />
</p>


**Key Features:**
- **Native Editor Integration** - Chat panel docked in your editor with live streaming responses, tool call grouping, and code block rendering
- **MCP Server** - 20+ Model Context Protocol tools for actor manipulation, Blueprint editing, level management, materials, input, and more
- **Dynamic UE 5.7 Context System** - The MCP bridge includes a dynamic context loader that provides accurate UE 5.7 API documentation on demand
- **Blueprint Editing** - Create and modify Blueprints, Animation Blueprints, state machines (Few bugs still, don't rely on fully)
- **Level Management** - Open, create, and manage levels and map templates programmatically
- **Asset Management** - Search assets, query dependencies and referencers
- **Async Task Queue** - Long-running operations won't timeout
- **Script Execution** - Claude can write, compile (via Live Coding), and execute scripts with your permission
- **Session Persistence** - Conversation history saved across editor sessions
- **Project-Aware** - Automatically gathers project context (modules, plugins, assets) and is able to see editor viewports
- **Uses Claude Code Auth** - No separate API key management needed

## Prerequisites

### 1. Install Claude Code CLI

```bash
npm install -g @anthropic-ai/claude-code
```

### 2. Authenticate Claude Code

```bash
claude auth login
```

This will open a browser window to authenticate with your Anthropic account (Claude Pro/Max subscription) or set up API access.

### 3. Verify Installation

```bash
claude --version
claude -p "Hello, can you see me?"
```

## Installation

<img width="1222" height="99" alt="Screenshot 2026-02-06 112433" src="https://github.com/user-attachments/assets/61d72364-f7bc-4f34-a768-aedc0f5cea2e" />

(Check the Editor category in the plugin browser. You might need to scroll down for it if search doesn't pick it up)

### Step 1: Clone and Build

This plugin must be built from source for your platform and engine version. No prebuilt binaries are included.

1. Clone this repository (includes the MCP bridge submodule):
   ```bash
   git clone --recurse-submodules https://github.com/Natfii/UnrealClaude.git
   ```
   If you already cloned without `--recurse-submodules`, run:
   ```bash
   cd UnrealClaude
   git submodule update --init
   ```

2. Build the plugin:

   **Windows:**
   ```bash
   Engine\Build\BatchFiles\RunUAT.bat BuildPlugin -Plugin="PATH\TO\UnrealClaude\UnrealClaude\UnrealClaude.uplugin" -Package="OUTPUT\PATH" -TargetPlatforms=Win64
   ```

   **Linux:**
   ```bash
   Engine/Build/BatchFiles/RunUAT.sh BuildPlugin -Plugin="/path/to/UnrealClaude/UnrealClaude/UnrealClaude.uplugin" -Package="/output/path" -TargetPlatforms=Linux
   ```

   **macOS:**
   ```bash
   Engine/Build/BatchFiles/RunUAT.sh BuildPlugin -Plugin="/path/to/UnrealClaude/UnrealClaude/UnrealClaude.uplugin" -Package="/output/path" -TargetPlatforms=Mac
   ```

### Step 2: Install the Plugin

Copy the built plugin to either your **project** or **engine** plugins folder.

**Option A: Project Plugin (Recommended)**

Copy the build output to your project's `Plugins` directory:
```
YourProject/
├── Content/
├── Source/
└── Plugins/
    └── UnrealClaude/
        ├── Binaries/
        ├── Source/
        ├── Resources/
        ├── Config/
        └── UnrealClaude.uplugin
```

**Option B: Engine Plugin (All Projects)**

Copy to your engine's plugins folder:

**Windows:**
```
C:\Program Files\Epic Games\UE_5.7\Engine\Plugins\Marketplace\UnrealClaude\
```

**Linux:**
```
/path/to/UnrealEngine/Engine/Plugins/Marketplace/UnrealClaude/
```

### Step 3: Install MCP Bridge Dependencies

Required for Blueprint tools and editor integration (Node.js 18+ on the PATH;
`npm ci` installs the exact versions pinned by `package-lock.json`):
```bash
cd <PluginPath>/UnrealClaude/Resources/mcp-bridge
npm ci --ignore-scripts
```
On Windows, `Scripts\Install-IntoProject.ps1 -Project <.uproject> -Engine 5.7|5.8`
copies the built plugin, runs this step and writes the project's `.mcp.json`.

### Step 4: Launch

Launch the editor - the plugin will load automatically.


### Step 5: (Optional) Use with Claude Code CLI or Claude App

> **Claude Code does not read `mcpServers` from `~/.claude/settings.json`.**
> Register the bridge in one of these two ways (French step-by-step guide:
> [docs/BRANCHER_CLAUDE_CODE.md](docs/BRANCHER_CLAUDE_CODE.md)):
>
> - **Project file** — a `.mcp.json` next to your `.uproject` (template:
>   [Templates/mcp.json.example](Templates/mcp.json.example)), then run `claude`
>   from the project root and approve the `unreal` server once:
>   ```json
>   { "mcpServers": { "unreal": { "type": "stdio", "command": "node",
>       "args": ["Plugins/UnrealClaude/Resources/mcp-bridge/index.js"],
>       "env": { "UNREAL_MCP_URL": "http://localhost:3000" } } } }
>   ```
> - **CLI** — `claude mcp add unreal -e UNREAL_MCP_URL=http://localhost:3000 -- node "<Project>\Plugins\UnrealClaude\Resources\mcp-bridge\index.js"`
>   (add `--scope project` to write the project's `.mcp.json`; check with `claude mcp list`).
>
> `Scripts\Doctor.ps1 -Project <.uproject>` reports what is ready or missing.

The screenshots below show the original in-editor flow:

1. **Launch Claude Code or Claude CLI** and point it to your UnrealClaude install. 

<img width="1097" height="154" alt="image" src="https://github.com/user-attachments/assets/05a88a96-abce-4ebb-93ef-1ea405e5f28a" />


2. After the all clear, **restart just Claude Code / CLI for changes to save.** 

<p align="center">
  <img height="200" alt="Screenshot 1" src="https://github.com/user-attachments/assets/251f1580-aec2-415c-abab-6a2e50662a8e" />
  <img height="200" alt="Screenshot 2" src="https://github.com/user-attachments/assets/ffda3096-d808-41e7-85ba-176dfe6385d8" />
</p>



## macOS Quick Start (Apple Silicon)

For full details, see [INSTALL_MAC.md](INSTALL_MAC.md).

1. **Install Node.js and Claude Code CLI:**
   ```bash
   brew install node
   npm install -g @anthropic-ai/claude-code
   claude
   ```
2. **Install the plugin** into your project's `Plugins/` directory
3. **Install MCP bridge dependencies:**
   ```bash
   cd YourProject/Plugins/UnrealClaude/Resources/mcp-bridge
   npm install
   ```
4. **Launch** the editor and open **Tools > Claude Assistant**

## Linux Quick Start (Rocky/Fedora)

For full details, see [INSTALL_LINUX.md](INSTALL_LINUX.md).

1. **Install Libraries:**
   ```bash
   sudo dnf install -y nss nspr mesa-libgbm libXcomposite libXdamage libXrandr alsa-lib pciutils-libs libXcursor atk at-spi2-atk pango cairo gdk-pixbuf2 gtk3
   ```
2. **Install Clipboard Support:**
   ```bash
   sudo dnf install -y wl-clipboard   # Wayland
   sudo dnf install -y xclip          # X11 fallback
   ```
3. **Setup Wayland:**
   ```bash
   export SDL_VIDEODRIVER=wayland
   export UE_Linux_EnableWaylandNative=1
   ```
4. **Build and Launch:**
   ```bash
   ./UnrealEditor -vulkan
   ```

## Usage

### Opening the Claude Panel

 Menu → Tools → Claude Assistant

<img width="580" height="340" alt="{778C8E0B-C354-4AD1-BBFF-B514A4D5FC16}" src="https://github.com/user-attachments/assets/2087ef40-9791-4ad9-933b-2c64370344e8" />


### Example Prompts

```
How do I create a custom Actor Component in C++?

What's the best way to implement a health system using GAS?

Explain World Partition and how to set up streaming for an open world.

Write a BlueprintCallable function that spawns particles at a location.

How do I properly use TObjectPtr<> vs raw pointers in UE5.7?
```

### Input Shortcuts

| Shortcut | Action |
|----------|--------|
| `Enter` | Send message |
| `Shift+Enter` | New line in input |
| `Escape` | Cancel current request |

## Features

### Session Persistence

Conversations are automatically saved to your project's `Saved/UnrealClaude/` directory and restored when you reopen the editor. The plugin maintains conversation context across sessions.

### Project Context

UnrealClaude automatically gathers information about your project:
- Source modules and their dependencies
- Enabled plugins
- Project settings
- Recent assets
- Custom CLAUDE.md instructions

### Scripting

<img width="707" height="542" alt="{AB6AC101-4A4C-4607-BFB6-187D49F5E65B}" src="https://github.com/user-attachments/assets/e0c2e398-8fcd-4ac6-ade7-d50870215ec1" />

Claude can write, compile (C++ via Live Coding), and run Python / Console / Editor Utility scripts — each gated by a **permission dialog** (deny-by-default; see *Auto-approve script execution* under [Configuration](#configuration)).

> **Note — scripting & console tools are hidden by default.** The MCP bridge does **not** advertise `execute_script`, `run_console_command`, `cleanup_scripts`, or `get_script_history` to the model. They're a deliberate power-user fallback, kept off in releases so the model uses the structured editor tools (and to keep the tool list small). They remain *callable by exact name*, and every execution still passes through the C++ permission dialog. To surface them to the model, move the names out of `HIDDEN_TOOL_NAMES` in `Resources/mcp-bridge/tool-router.js`. **`run_console_command` can reach the Python interpreter (`py …`) — treat un-hiding it as enabling arbitrary code execution; keep it to trusted setups only.**

### MCP Server

The plugin includes a Model Context Protocol (MCP) server with 20+ tools that expose editor functionality to Claude and external tools. The MCP server runs on port 3000 by default and starts automatically when the editor loads.

**Tool Categories:**
- **Actor Tools** - Spawn, move, delete, inspect, and set properties on actors
- **Level Management** - Open levels, create new levels from templates, list available templates
- **Blueprint Tools** - Create and modify Blueprints (variables, functions, nodes, pins)
- **Animation Blueprint Tools** - Full state machine editing (states, transitions, conditions, batch operations)
- **Asset Tools** - Search assets, query dependencies and referencers with pagination
- **Character Tools** - Character configuration, movement settings, and data queries
- **Material Tools** - Material and material instance operations
- **Enhanced Input Tools** - Input action and mapping context management
- **Utility Tools** - Console commands, output log, viewport capture, script execution
- **Async Task Queue** - Background execution for long-running operations

For full MCP tool documentation with parameters, examples, and API details, see [UnrealClaude's MCP Bridge](https://github.com/Natfii/ue5-mcp-bridge) repository.

#### Dynamic UE 5.7 Context System

The MCP bridge includes a dynamic context loader that provides accurate UE 5.7 API documentation on demand. Use `unreal_get_ue_context` to query by category (animation, blueprint, slate, actor, assets, replication) or search by keywords. Context status is shown in `unreal_status` output.

## Configuration

### Project Settings

In **Project Settings → Plugins → Unreal Claude**:

- **Auto-approve script execution** (default: OFF) — when ON, every Python / C++ / Console / Editor Utility script triggered through the MCP bridge or the in-editor chat runs immediately without showing the permission dialog. Each auto-approved script writes a `LogUnrealClaude` Log entry with its type and description so the audit trail is preserved. Designed for trusted MCP-driven / agent-driven workflows where the per-script confirmation becomes dominant friction; **only enable on machines and projects where the connected client is trusted**.

The setting is persisted to `Config/DefaultEditor.ini` under `[/Script/UnrealClaude.UnrealClaudeSettings]`.

### Custom System Prompts

You can extend the built-in UE5.7 context by creating a `CLAUDE.md` file in your project root:

```markdown
# My Project Context

## Architecture
- This is a multiplayer survival game
- Using Dedicated Server model
- GAS for all abilities

## Coding Standards
- Always use UPROPERTY for Blueprint access
- Prefix interfaces with I (IInteractable)
- Use GameplayTags for ability identification
```

### Allowed Tools

By default, this fork permits `Read`, `Write`, `Edit`, `Grep`, `Glob` and the UnrealClaude MCP tools. The normal CLI mode explicitly denies `Bash`; scripts must use the existing editor approval flow. You can modify the file tools in `ClaudeSubsystem.cpp`:

```cpp
Config.AllowedTools = { TEXT("Read"), TEXT("Grep"), TEXT("Glob") }; // Read-only
```

## How It Works

1. User enters a prompt in the editor widget
2. Plugin builds context from UE5.7 knowledge + project information
3. Executes Claude print mode with `--permission-mode default --disallowedTools "Bash"`, the MCP configuration, and stream-json input/output.
4. Claude Code runs with your project as the working directory
5. Response is captured and displayed in the chat panel
6. Conversation is persisted for future sessions

### Command Line Equivalent

```bash
cd "C:\YourProject"
claude -p --permission-mode default --disallowedTools "Bash" \
  --allowedTools "Read,Write,Edit,Grep,Glob" \
  --append-system-prompt "You are an expert Unreal Engine 5.7 developer..." \
  "How do I create a custom GameMode?"
```

## Troubleshooting

### "Claude CLI not found"

1. Verify Claude is installed: `claude --version`
2. Check it's in your PATH: `where claude`
3. Restart Unreal Editor after installation

### "Authentication required"

Run `claude auth login` in a terminal to authenticate.

### Responses are slow

Claude Code executes in your project directory and may read files for context. Large projects may have slower initial responses.

You might also have too many global Claude Code plugins enabled (i.e. Superpowers, ralp-loop, context7). The context for those plugins 
getting injected can cause slowdowns up to 3+ minutes. 

### Plugin doesn't compile

Ensure you're on Unreal Engine 5.7. Supported platforms are Windows (Win64), Linux, and macOS.

### MCP Server not starting

Check if port 3000 is available. The MCP server logs to `LogUnrealClaude`.

### MCP tools not available / Blueprint tools not working

If Claude says the MCP tools are in its instructions but not in its function list:

1. **Install MCP bridge dependencies**: The most common cause is missing npm packages:
   ```bash
   cd YourProject/Plugins/UnrealClaude/Resources/mcp-bridge
   npm install
   ```

2. **Verify the HTTP server is running**: With the editor open, test:
   ```bash
   curl http://localhost:3000/mcp/status
   ```
   You should see a JSON response with project info.

3. **Check the Output Log**: Look for `LogUnrealClaude` messages:
   - `MCP Server started on http://localhost:3000` - Server is running
   - `Registered X MCP tools` - Tools are loaded

4. **Restart the editor**: After installing npm dependencies, restart Unreal Editor.

### Request Hangs 

New watchdog should warn about hung requests (60s). Make sure all files are on disk (DISABLE OneDrive, DropBox, etc.)

### Debugging the MCP Bridge

The MCP bridge is also available as a [standalone repository](https://github.com/Natfii/ue5-mcp-bridge) with its own Vitest test suite. If you're experiencing bridge-level issues (tool listing, parameter translation, context injection), you can run the bridge tests independently:

```bash
cd path/to/ue5-mcp-bridge
npm install
npm test
```

This tests the bridge without requiring a running Unreal Editor.


## Fork : lot 0 (cible Unreal Engine 5.7.4)

Le lot 0 ajoute des permissions prudentes par défaut, la prise en compte de
`timed_out` et l'absence de relance d'une modification après une soumission au
résultat inconnu. Les scripts gardent leur dialogue d'approbation dans l'éditeur.
Le réglage amont d'auto-approbation et le champ C++ d'opt-in explicite restent
compatibles; ce fork ne les active pas. Sans interface interactive, le dialogue
refuse la demande. Cette politique ne constitue pas une isolation du système
ni une validation de la configuration globale de Claude.

`unreal_get_cpp_diagnostics` extrait les positions et messages d'un texte de
journal fourni. `Scripts/Get-CppDiagnostics.ps1` fait de même hors de l'éditeur.
`Scripts/BuildPlugin.ps1` lance RunUAT et produit un journal et un rapport JSON
dans un dossier neuf. Il vérifie le code du processus et les fichiers produits.

- [Prérequis et vérification](docs/PREREQUIS_5.7.md)
- [Résultats réels et commandes du lot 0](docs/LOT0_RESULTATS.md)
- [Plan validé et ajustements](docs/PLAN_FORK.md)
- [Registre du futur portage 5.8.4](PORTAGE_5.8.md)

Les tests Node et PowerShell ont été exécutés; la compilation et les tests
Automation C++ attendent l'installation d'UE 5.7.4 et de Visual Studio.
`-GameTest` est le nom retenu pour l'objectif 8, encore à développer.
Le portage 5.8.4 est le dernier lot. Les mentions MIT de Natali Caggiano sont
conservées pour le plugin et le pont Node, qui restent deux dépôts distincts.

## Contributing

Feel free to fork for your own needs! Possible areas for improvement:

- [x] Linux support (thanks [@bearyjd](https://github.com/bearyjd))
- [x] Mac support (thanks [@lateralsummer](https://github.com/lateralsummer))
- [ ] Additional MCP tools (current tools need refractoring, no new ones for now)

## License

MIT License - See [LICENSE](UnrealClaude/LICENSE) file.

## Credits

- Built for Unreal Engine 5.7
- Integrates with [Claude Code](https://claude.ai/code) by Anthropic
