# Lot 9 : import de modèles GLB/FBX

État au 17 novembre 2026 : **vrais imports GLB et FBX réussis sous UE 5.7.4,
7 contrôles sur 7**, et **refus réel par MCP en mode unattended, 4 sur 4**. Deux
défauts de la recette ont été trouvés par ces essais et corrigés.

## Ce que fait l'outil

`import_model` (MCP) transmet le script complet `Resources/Python/import_model.py`
et la recette (encodée comme données) à `execute_script`, donc au dialogue
d'autorisation existant. Rien n'est approuvé automatiquement. La recette accepte un
seul maillage statique GLB/FBX, un dossier `/Game`, des dimensions finales attendues
en cm (obligatoires), un multiplicateur d'échelle, des LOD, une collision simple, des
matériaux remplacés; `save` et `replace_existing` sont faux par défaut. Le résultat
est relu (dimensions, LOD, triangles, collisions, inventaire du dossier).

## Modèles de test réels

`Scripts/Tests/make_model_fixtures.py` écrit, sans exporteur tiers, la même boîte de
**100 × 200 × 50 cm** (trois tailles différentes pour voir une inversion d'axes),
chaque face découpée en grille 8 × 8 (768 triangles) :

- `box.glb` : glTF 2.0 binaire, en mètres, axe Y vers le haut (convention glTF);
- `box.fbx` : FBX 7.4 ASCII, en centimètres, axe Z vers le haut.

La taille attendue dans Unreal (100 × 200 × 50) a été fixée **avant** l'essai : les
deux fichiers ont donné exactement ces valeurs.

## Contrôles réels (éditeur complet hors écran)

Lanceur : `Scripts/Tests/Test-RealImport.ps1` (génère les modèles, lance l'éditeur,
exécute `Scripts/Tests/real_import_checks.py` avec la recette installée dans le plugin
du projet). Preuve finale :
`lot0-validation/real-import-57/real-import-20261117T212750-5f1ef5a9/import-checks.json`.

| # | Contrôle | Résultat observé |
|---|---|---|
| 1 | GLB : taille, 3 LOD, collision boîte, sauvegarde | 100 × 200 × 50 cm; 768 triangles source; 2 fichiers `.uasset` (maillage + matériau) |
| 2 | Réimport GLB avec `replace_existing` | même maillage, mêmes assets et fichiers : **aucun doublon** |
| 3 | Second import sans `replace_existing` | refusé avant import |
| 4 | FBX : taille, collision sphère, matériau de projet en slot 0 | 100 × 200 × 50 cm; `M_FixtureBase` conservé |
| 5 | FBX échelle ×2 | 200 × 400 × 100 cm |
| 6 | GLB échelle ×0,5, puis import normal | 50 × 100 × 25, puis de nouveau 100 × 200 × 50 (réglage restauré) |
| 7 | Taille attendue fausse | échec signalé avec la taille mesurée |

Ces essais sont une exécution de recette lancée explicitement pour le test : ils ne
valident pas le dialogue d'autorisation interactif.

## Défauts trouvés et corrigés

1. **La recette ne fonctionne pas dans le commandlet `pythonscript`** : les
   sous-systèmes d'éditeur y sont absents. Elle est faite pour l'éditeur complet
   (là où MCP l'exécute); les commentaires des deux points d'entrée le disent.
2. **Le multiplicateur d'échelle n'avait aucun effet.** `build_scale3d` réglé après un
   import Interchange est bien enregistré (relu à 2) mais ne change ni la géométrie ni
   les dimensions. Une deuxième tentative (modifier les sommets puis reconstruire)
   donnait la bonne taille mais des LOD vides, et l'éditeur a planté à la fermeture
   (0xC0000005) : abandonnée. Correction retenue : l'option prévue par le moteur,
   **Offset Uniform Scale** du pipeline d'assets Interchange, appliquée à l'import.
   La recette prend le pipeline par défaut du moteur pour ce format
   (`DefaultGLTFAssetsPipeline` pour GLB, `DefaultAssetsPipeline` pour FBX, d'après
   BaseEngine.ini 5.7), le modifie **en mémoire seulement** et le restaure aussitôt,
   avec vérification. Si un projet a personnalisé ses pipelines, la taille mesurée
   ne correspondra pas et la recette échouera au lieu d'annoncer un succès.

Avant correction, la recette n'annonçait pas de faux succès : elle mesurait déjà la
taille finale et échouait.

## Constat sur les triangles et Nanite

Unreal 5.7 active **Nanite** sur ces imports. Le nombre de triangles « rendu »
lu par `get_num_triangles` est alors celui du maillage de repli (254 à 256 au lieu
de 768), et les LOD réduits s'appliquent à ce repli. La recette rapporte donc aussi
`source_triangles` (768, lu dans la description source) et `nanite_enabled`.
Pour un maillage Nanite, les LOD classiques ont un intérêt limité.

## Refus réel par MCP (unattended)

Suite `TestMcpEditor.ps1 -Suite Refusal`, éditeur lancé avec `-unattended`.
Preuve : `lot0-validation/mcp-refusal-57/mcp-editor-1d7f5f0ff0724d27b34df6b594bed8e0/`.

| Contrôle | Résultat |
|---|---|
| `import_model` | tâche terminée « failed », « Script execution denied by user »; aucun dossier ni asset créé |
| `execute_script` Python | refusé; le fichier marqueur n'a pas été écrit |
| `run_console_command stat unit` | refusé |
| `run_console_command py …` | bloqué avant toute demande (« Command 'py' is blocked ») |

Ces outils sont asynchrones : l'appel renvoie un ticket, le refus apparaît à la fin
de la tâche. En unattended, le message dit « denied by user » alors qu'aucun
utilisateur n'a été sollicité; texte d'origine conservé (proximité avec l'amont).
Cette suite couvre aussi le point restant du lot 0 sur le refus réel console/script.

## Paquet BuildPlugin

BuildPlugin depuis les sources actuelles : code 0
(`C:\Users\thiba\Game\UnrealClaudeBuilds\plugin57-lot9`, rapport
`lot0-validation/build-plugin57-lot9/`). `Resources/Python/import_model.py` y est
présent et identique à la source corrigée; le pont `Resources/mcp-bridge` aussi.
**Défaut trouvé** : ce paquet contient aussi un `__pycache__` laissé dans les sources
par les tests Python hors moteur. Le cache a été supprimé; les deux scripts de test
n'écrivent plus de bytecode. Le BuildPlugin final devra être refait (lot 0 / livraison).

## Tests hors moteur

11 tests de recette Python toujours réussis (`import-recipe-tests-v2.log`).

## Reste à vérifier

- Dialogue d'autorisation interactif (accepter puis importer) : demande une personne.
- Modèles avec plusieurs maillages, squelette, textures embarquées; LOD sur maillage
  non-Nanite; projet avec pipelines Interchange personnalisés.
- Portage 5.8.4.
