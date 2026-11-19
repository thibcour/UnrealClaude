# Serveur MCP d’Epic (Unreal 5.8) et notre fork : essais réels

État au 19 novembre 2026. Essais faits sur une **copie** du projet de test 5.8.4
(`UE58-epic-00046735`), avec l’éditeur hors écran et l’interface en français. Les
deux serveurs tournaient **dans le même éditeur**, en même temps : celui d’Epic sur
le port 8000, le nôtre sur le port 3000.

Preuves : `lot0-validation/lot16/epic/` (appels JSON horodatés avec durée et
taille, journaux de l’éditeur, captures).

## Ce qu’est le serveur d’Epic

- Plugins expérimentaux **`ModelContextProtocol`** (le serveur) et
  **`AllToolsets`** (les outils), livrés avec Unreal **5.8**. Ils sont **absents
  de la 5.7**.
- `AllToolsets` n’inclut pas `LiveCodingToolset` : je l’ai activé en plus pour
  évaluer Q3.
- Démarrage :
  - commande console `ModelContextProtocol.StartServer` (le réglage
    `bAutoStartServer` est désactivé par défaut) ;
  - le serveur est prêt en 13 à 39 s après le lancement de l’éditeur ;
  - adresse `http://127.0.0.1:8000/mcp`.
- **3 méta-outils** seulement : `list_toolsets`, `describe_toolset`, `call_tool`.
  - La liste ne fait que **1 289 caractères**.
  - Le reste se découvre à la demande : **59 toolsets**.
  - Les réponses peuvent être grosses : `list_toolsets` fait 15 171 caractères,
    `describe_toolset` sur UMG en fait 70 002.
- `ModelContextProtocol.GenerateClientConfig ClaudeCode` écrit `.mcp.json` dans le
  dossier du projet. Il **fusionne** avec le fichier existant : notre entrée
  « unreal » est conservée et l’entrée « unreal-mcp » est ajoutée. Preuve :
  `mcp-json-apres-GenerateClientConfig.json`.

## Tableau besoin par besoin

| Besoin | Epic | Notre fork | Décision |
|---|---|---|---|
| **Q1** Entrées pendant une partie | **Partiel** : touche Delete reçue en jeu ; bouton d’interface **cliqué en jeu** (le jeu pose la sphère et écrit « bouton BoutonPoser cliqué ») ; clic seulement **au centre d’un widget** (aucune position d’écran ni point du monde au choix) ; ni molette ni action Enhanced Input ; rien dans le jeu empaqueté | Vérifié (lot 16) : touches, clic à un pixel ou sur un point du monde, molette, souris, Enhanced Input, jeu empaqueté | **Garder le nôtre** |
| **Q2** Interface UMG | **Réussi** : Widget Blueprint créé, texte et bouton ajoutés, texte modifié et relu, compilé (7 à 74 ms par appel) ; arbre **affiché en jeu** lu par SlateInspector (texte, bouton, champ avec positions), clic en jeu réussi | Vérifié (lot 16), et seul disponible en 5.7 | **Ne plus développer** ; en 5.8, utiliser `UMGToolSet` + `SlateInspectorToolset` ; garder le nôtre pour 5.7 |
| **Q3** Compilation C++ | **Mauvais** : refuse si Live Coding n’est pas déjà activé (et ne l’active pas) ; erreur volontaire → « CompileNotStarted, Live coding failed » **sans fichier ni ligne** ; tous les échecs sont renvoyés **comme des succès** (`isError` faux) ; en revanche la sortie Live Coding est jointe | Vérifié : fichier, ligne 93, colonne 25, code C2059 ; UBT éditeur fermé ; **code rechargé exécuté en jeu** ; erreurs d’édition de liens de Live Coding captées | Gardé |
| **Q4** Scène en texte | Absent (outils acteur par acteur) | Vérifié (lot 16) | **Garder** |
| **Q5** Terrain et végétation | **Landscape absent** (aucun outil carte de hauteurs ni couches). **PCG réussi avec effort** : graphe créé, nœuds ajoutés et reliés, volume généré, 100 cônes répandus (capture `q5-pcg-dessus.png`), mais une quinzaine d’appels, des noms de nœuds traduits dans la langue de l’éditeur (« Générateur de maillage statique »), et des paramètres annoncés « facultatifs » obligatoires | Vérifié (domaine `terrain`) : Landscape 2 km, couches relues, 10 000 arbres, 4,59 ms par image dans le jeu empaqueté | Gardé : Landscape et dispersion simple ; règles avancées par `PCGToolset` |
| **Q6** Planche de modèles | Absent (`CaptureAssetImage` : une image par asset, pas de planche) | Vérifié (domaine `board`) | Gardé |
| **Q7** Import en série avec manifeste | Absent (`AssetTools` importe, sans manifeste ni rapport « inchangé ») | Vérifié (domaine `import`) | Gardé |
| **Q8** Matériaux et shaders | **Partiel** : `MaterialTools.recompile` rend l’erreur HLSL d’un matériau (« expected expression ») en 1,2 s ; **rien pour attendre la fin de la compilation** des shaders | Vérifié (domaine `shaders`) : attente de la compilation, nombre restant, erreurs d’un matériau, aussi en 5.7 | Gardé en version réduite (attente) ; en 5.8, `MaterialTools` pour éditer |
| **Q9** DataTables | **Partiel** : créer, ajouter, écrire, lire et importer un CSV fonctionnent ; ligne inconnue refusée clairement ; mais **valeur invalide acceptée sans erreur** (« beaucoup » pour un nombre : la valeur passe de 150 à 100), « abc » dans le CSV devient 0 sans avertissement, **pas d’export** CSV ni JSON | Vérifié (domaine `datatable`) : export, import vérifié cellule par cellule | Gardé en version réduite |
| **Q10** Taille du paquet | Absent | Vérifié (domaine `package`) | Gardé |
| **Q11** Captures dans le jeu empaqueté | Absent (outils de l’éditeur seulement) | Vérifié (scénario `UC.Capture`) | Gardé |

## Mesures

| Mesure | Epic | Notre fork |
|---|---|---|
| Liste d’outils envoyée au modèle | 1 289 caractères (3 méta-outils) | 15 106 caractères (25 outils + routeur) |
| Lister les acteurs (5 essais) | 5 à 39 ms, chemins seulement (1 130 caractères) | 43 à 79 ms à travers le pont, avec nom, classe et position (1 034 caractères) |
| Créer un Widget Blueprint | 74 ms (création seule ; compilation à part : 37 ms) | 153 à 202 ms (création, compilation et enregistrement en un appel) |
| Compilation Live Coding | 52 à 56 s | 56 à 70 s |

## Sécurité et confidentialité

- **Pas d’indications de sécurité** (readOnly, destructive, openWorld) sur les trois
  méta-outils. Autoriser `call_tool` une fois dans Claude Code autorise **tous** les
  outils d’Epic, y compris ceux qui suppriment ou modifient.
- **Outil Python** `execute_tool_script` (toolset `ProgrammaticToolset`) :
  - bac à sable : seuls `re`, `math`, `json`, `copy`, `datetime` et `time` peuvent
    être importés ; `import os` est refusé ;
  - un script qui **modifie la scène** (étiquette ajoutée sur un acteur, par un
    outil appelé depuis le script) s’est exécuté **sans aucune confirmation**, en
    118 ms ;
  - `open()` permet de **lire des fichiers** sur le disque (le `.uproject` de la
    copie a été lu ; je n’ai pas essayé ailleurs, volontairement) ; l’écriture est
    refusée (« Mode 'w' is not permitted »).

  Chez nous, les scripts gardent une confirmation dans l’éditeur.
- **Statistiques d’utilisation** : le serveur d’Epic enregistre des événements
  (`ModelContextProtocol.ToolCall`, `SessionStart`, `SessionEnd`, avec un hachage
  du nom de l’outil) via le système d’analytique du moteur. La variable
  `ModelContextProtocol.EnableAnalytics` vaut **vrai par défaut**.

## Découverte utile pour notre Q3

La sortie Live Coding jointe par Epic montre, sur notre projet de test, des
erreurs d’édition de liens : `LNK2011 objet précompilé absent` et
`LNK1120 externes non résolus`, sur le module du jeu et sur le nôtre. Live Coding
annonce pourtant « Success ».

C’est très probablement pourquoi, en Q3, la partie exécutait encore l’ancien code
après un « succès ». Notre outil ne lisait que le journal d’UBT et ne pouvait pas
le voir. À corriger chez nous :
- lire aussi la sortie Live Coding ;
- mettre `reloaded:false` dès qu’une erreur d’édition de liens apparaît.

**Corrigé le même jour.** Notre outil capte maintenant la sortie Live Coding et
donne les modules rechargés et ceux en échec. Dans le projet de vérification, les
PCH partagés sont désactivés : avec eux, le correctif ne pouvait pas se lier. Le
code rechargé s’exécute maintenant en jeu, prouvé en 5.7.4 et en 5.8.4 (voir
LOT16_RESULTATS, Q3).

## Incident pendant les essais (corrigé)

La première copie du projet avait été faite sans le dossier `Intermediate`. Les
fichiers de cible copiés désignaient encore le projet original, et Live Coding a
écrit ses fichiers de correctif (`*.patch_0.*`) dans les `Binaries` du **projet
original**.

- Ces fichiers (de cette nuit seulement) ont été **déplacés**, pas supprimés, vers
  `epic/patchs-deplaces-du-projet-original/`.
- La copie a été recompilée avec UBT pour être indépendante, puis l’essai Q3 a été
  refait.
- Pour une copie de projet, recompiler la copie avant de l’ouvrir.
