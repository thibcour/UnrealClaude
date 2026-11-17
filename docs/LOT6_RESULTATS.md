# Lot 6 : assets, niveaux et propriétés en texte

État au 17 novembre 2026 : **10 vérifications MCP réelles réussies sous UE 5.7.4**
(éditeur hors écran, vrai pont stdio, fixture UCVerificationGame). Le lot n'est pas
déclaré terminé pour toutes les situations : voir « Reste à vérifier ».

## Ce que fait l'outil

`asset_text` expose deux opérations :

- `export` écrit à côté du binaire un fichier JSON lisible : `<asset>.uasset.asset.json`
  pour un asset, `<carte>.umap.json` pour un niveau (acteurs chargés, composants,
  propriétés, script de niveau s'il existe). Le JSON porte l'empreinte SHA1 du binaire
  et un état `saved`, `dirty` ou `unsaved`. Aucun binaire n'est sauvegardé.
- `properties` lit les propriétés d'un objet **déjà chargé** (acteur, composant,
  asset), sans chargement implicite.

## Changement de périmètre (harmonisation)

Avant : `export` refusait tout ce qui n'était pas sous `/Game`, alors que le service
commun et l'inventaire acceptent tout contenu **physiquement dans le projet**
(dont les plugins du projet). Maintenant :

- le contrôle « le fichier est dans le projet » est fait **avant** le chargement :
  un asset du moteur ou d'un plugin installé hors projet est refusé sans être chargé
  et sans écrire de fichier (`Package is outside the project`);
- seul l'asset principal d'un paquet est exportable. Un acteur ou un sous-objet
  (chemin avec `:`) est refusé et renvoyé vers `properties`. Sans ce refus, exporter
  le cube aurait créé un second fichier `Reference.umap.asset.json` concurrent du
  vrai export de la carte.

Fichier : `UnrealClaude/Source/UnrealClaude/Private/MCP/Tools/MCPTool_AssetText.h`.
Le nom de l'outil et ses paramètres sont inchangés.

## Vérifications réelles (suite MCP « Asset »)

Commande : `Scripts/TestMcpEditor.ps1 -Suite Asset …` (module
`Scripts/Tests/McpAssetChecks.mjs`). Preuve :
`lot0-validation/mcp-asset-57/mcp-editor-063c393946d44c98b536e847e4e8a4a0/`
(`mcp-tests.json`, exports copiés, manifeste, journaux).

| # | Contrôle | Résultat |
|---|---|---|
| 1 | Opération inconnue refusée | réussi |
| 2 | Export de la carte Reference lié au binaire (SHA1 identique, binaire non modifié) | réussi |
| 3 | Le texte contient le cube exact (mesh `/Engine/BasicShapes/Cube`, échelle 2×2×1), son composant et le PlayerStart | réussi |
| 4 | `properties` sur le composant chargé = valeurs de l'export | réussi |
| 5 | Deuxième export de la carte identique octet par octet | réussi |
| 6 | Matériau de projet : ses expressions de paramètres (Tint, Roughness 0,35) sont listées | réussi |
| 7 | Instance de matériau créée par MCP : parent, paramètres modifiés (Roughness 0,6, Tint) et empreinte du binaire | réussi |
| 8 | Deuxième export de l'instance identique octet par octet | réussi |
| 9 | Refus sans écriture : asset absent, asset moteur, sous-objet, chemin relatif, objet non chargé, paramètre manquant | réussi |
| 10 | `export_all` régénère le manifeste et la paire carte/JSON | réussi |

Un premier essai (`mcp-editor-0a6dca83…`) s'est arrêté au contrôle 6 : l'outil
matériau existant refuse volontairement un parent sous `/Engine`. Ce garde-fou a
été conservé; la fixture a reçu son propre matériau (ci-dessous). L'essai en échec
est conservé dans les preuves et n'est pas compté comme résultat.

## Fixture ajoutée

`Tests/VerificationGame/Source/UCVerificationGame/ProjectMaterialFixture.cpp` :
test Automation `UCFixture.CreateProjectMaterial`, réservé à la fixture en mode
unattended, idempotent (ne remplace pas un matériau existant). Il crée
`/Game/Fixture/M_FixtureBase` avec deux paramètres reliés à la couleur et à la
rugosité. Exécuté une fois avec succès :
`lot0-validation/fixture-material-57/automation-20261117T205300-160ce9a7/`.
Le module du jeu dépend maintenant aussi de `MaterialEditor` et `AssetRegistry`
(éditeur seulement). Compilations : `fixture-material-build-57.log`,
`asset-text-scope-build-57.log` (code 0).

## Paire carte / texte

Le JSON de `Reference.umap` est de nouveau lié au binaire actuel
(SHA1 `2d19db80b07a49e256b5a310545728647bec872b`, état `saved`), PlayerStart inclus.
L'ancien JSON (SHA1 `7e078b2f…`) datait d'avant l'ajout du PlayerStart.

## Limites (inchangées, désormais observées)

- Lecture et comparaison, **pas une conversion réversible**. Le binaire reste nécessaire.
- Non reconstruits : données natives non réfléchies, géométrie, pixels de texture,
  shaders compilés, ressources externes, cellules World Partition non chargées.
- Les nombres réfléchis sont écrits sous forme de texte Unreal (ex. `"2.000000"`),
  pas en nombres JSON : stable et exact pour la comparaison, à savoir pour un lecteur.
- Le script de niveau n'apparaît que s'il existe déjà : il n'est jamais créé par l'export.

## Reste à vérifier

- Contenu d'un **plugin du projet** (le périmètre est accepté par le code, aucune
  fixture de plugin à contenu n'existe encore).
- Asset avec ensemble/dictionnaire (`TSet`/`TMap`), niveau **World Partition**,
  script de niveau non vide, erreur d'écriture dans un dossier protégé.
- La suite C++ complète n'a pas été rejouée après ce changement (aucun test C++ ne
  couvre l'outil lui-même; le service n'a pas changé).
- Rejouer la suite lors du portage 5.8.4.
