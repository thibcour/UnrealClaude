# Lot 20 : premier usage réel depuis l'application Claude (résultats)

21 novembre 2026, à partir de 3f5f463. Il s'agit de la première étape de la section 8 de la
passation : brancher le serveur « unreal » sur le projet de U0.1, puis faire l'essai réel
depuis l'application de bureau. Deux défauts ont été trouvés en chemin. Preuves dans
`lot0-validation\lot20\` (chemins ci-dessous relatifs à ce dossier).

## Défauts trouvés et corrigés

| Défaut | Correction | Vérifié | Preuve |
|---|---|---|---|
| `Install-IntoProject.ps1` copie `final58` / `final57`. Ces paquets dataient du lot 16 (19 novembre, 03:40) : ni les corrections C++ du lot 17 (`save_as`, `asset delete`), ni le pont des lots 18 et 19 (`gametest`, `tool-list-watch.js`). Un projet installé après le lot 19 recevait donc l'ancien plugin. | Paquets reconstruits par `Scripts\BuildPlugin.ps1` depuis 3f5f463. Les anciens sont renommés `final58-avant-lot20` et `final57-avant-lot20`, sans suppression. | **Oui** | `build-final58\…\build-result.json` : `passed`, code 0, 5.8.4, DLL et descripteur trouvés, 0 avertissement, 0 erreur. `build-final57\…` : idem en 5.7.4. Le nouveau `final58` contient `tool-list-watch.js` et `game-scenario-tool.js`. |
| Le modèle `Templates/ProjetJeu` annonce un `CLAUDE.md` (README, étape 4), mais la règle `CLAUDE.md` du `.gitignore`, héritée de l'amont, l'excluait. Il n'avait jamais été publié. | `Templates/ProjetJeu/CLAUDE.md` rédigé (projet, règles, outils, commandes). Une ligne ajoutée au `.gitignore` : `!Templates/ProjetJeu/CLAUDE.md`. Rien n'est retiré. | **Oui** | `git check-ignore -v` désigne maintenant la règle d'exception. Le fichier est suivi. |

Ce lot ne change ni le C++ ni le pont : les suites C++ (300/300) et du pont du lot 19
restent celles du code empaqueté. Elles n'ont pas été rejouées.

## Projet de U0.1

- Créé hors du dépôt Hellas, à l'emplacement choisi par l'utilisateur :
  `C:\Users\thiba\Game\HellasUnreal\U01-GrandeCite\U01GrandeCite.uproject`. C'est un
  projet 5.8 vierge, sans code C++. Le modèle (`CLAUDE.md` adapté, `docs`, `Scripts`) y
  est copié. Rien n'a été modifié dans Hellas.
- Installation : `Install-IntoProject.ps1 -Engine 5.8 -WithEpicMcp -BlockEpicPython`
  → statistiques d'Epic coupées, outil Python d'Epic masqué, `.mcp.json` avec `unreal`
  et `unreal-epic`. `npm ci` a récupéré 156 paquets en 9 s (`install-u01.txt`).
- Doctor :
  - éditeur fermé, un seul point « À FAIRE » : le port 8000 (`doctor-u01-editeur-ferme.txt`) ;
  - éditeur ouvert : **« Tout est prêt. »**, 50 outils sur le port 3000, serveur d'Epic
    sur le port 8000, aucun nom d'outil commun (`doctor-u01-editeur-ouvert.txt`).

## Essai réel depuis l'application (onglet Code)

La session de travail tournait dans un worktree, et l'application refuse de la déplacer
dans un autre dossier. L'essai a donc été fait par une **nouvelle session** ouverte dans le
dossier du projet, à la demande de l'utilisateur. Ses observations sont dans
`essai-application.md`.

| Point | Résultat | Vérifié |
|---|---|---|
| Outils, éditeur fermé | 3 outils : `unreal_status`, `unreal_compile_cpp`, `unreal_ue` (gametest, build, package) | **Oui** |
| `unreal_status`, éditeur fermé | `connected: false`, message clair | **Oui** |
| Scénario `poser-une-sphere.json` sur `jeu58` | **`VERDICT : RÉUSSI`, `exit_code 0`**, environ 51 s. Images identiques à la référence, performance stable (médiane 6,32 ms). L'appel n'est pas passé en tâche de fond. | **Oui** |
| Outils quand l'éditeur s'ouvre après l'application (`list_changed`) | Éditeur lancé (PID 33040), port 3000 en 19 s. **La liste est passée seule de 3 à 29 outils**, sans rien relancer, au premier regard (10 s au plus après l'ouverture du port). `unreal_status` : `connected: true`, projet U01GrandeCite, 5.8.4. | **Oui** |
| Progression pendant le scénario | Rien n'est visible côté modèle : seul le résultat final arrive. Ce que l'application affiche n'a pas été observé. | **Non** |
| Écran d'approbation des serveurs | La nouvelle session a démarré avec `unreal` et `unreal-epic` déjà en connexion, et il n'existe aucun `.claude\settings*.json` dans le projet. L'écran n'a pas été vu par Claude. | **Non**, à décrire par l'utilisateur |

### Limites observées (application, pas le fork)

- **Descriptions périmées** : après `list_changed`, l'application montrait encore les
  descriptions « éditeur fermé » de `unreal_status` et de `unreal_ue`, déjà chargées
  avant. Le pont, lui, renvoie les bonnes descriptions. Preuve : un vrai `tools/list`
  sur le pont du projet, éditeur ouvert (`liste-outils-pont-editeur-ouvert.json`) donne
  29 outils, `unreal_status` « Now: CONNECTED to U01GrandeCite », et `unreal_ue` avec
  tous ses domaines. Les appels passent quand même : le routeur suit l'état réel.
  `unreal_get_ue_context {tool:"ue"}` donne l'aide à jour.
- **`unreal-epic` ne se reconnecte pas seul** : ouvert après l'application, le serveur
  d'Epic (http) restait en échec (`ECONNREFUSED`). Il a fallu une nouvelle tentative de
  connexion côté application pour voir ses 3 outils. Le plus simple : ouvrir l'éditeur
  **avant** la session, ou relancer la connexion (`/mcp`).
- `unreal_compile_cpp` sort de la liste quand l'éditeur se connecte. C'est voulu depuis
  le lot 16 : la compilation passe alors par `unreal_ue {domain:"build"}`, et l'ancien
  nom reste accepté.

## Ce qui n'est pas vérifié

- L'écran d'approbation de l'application et l'affichage de la progression (voir le
  tableau).
- Les outils d'Epic n'ont pas été appelés.
- Les suites C++ et du pont n'ont pas été rejouées : aucun code n'a changé dans ce lot.
- `npm ci` a sans doute utilisé le cache npm : cela n'a pas été vérifié.
- L'éditeur du projet U0.1 (PID 33040) est laissé ouvert pour U0.1.
