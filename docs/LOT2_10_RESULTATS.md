# Lots 2 et 10 — Blueprints texte et Git

État du 17 novembre 2026 : **validés en 5.7.4 sur les cas ci-dessous**.
Les premières six vérifications MCP réelles passent : création avec export automatique, ajout
de variable sans sauvegarde binaire implicite, sauvegarde explicite et empreinte,
relecture MCP, exports identiques, inventaire neuf. Les exports avant/après sont
conservés avec le rapport dans :
`lot0-validation/mcp-blueprint-inventory-57/mcp-editor-7b37821513714b88a2754535d570b530/`.

La dernière suite compte désormais **8 réussites** avec deux cas supplémentaires :
relecture avant la première sauvegarde et conservation du texte après rollback.
Preuve : `lot0-validation/mcp-blueprint-unsaved-57/mcp-editor-d84a0bd3b801474ba39dbad13040ec36/mcp-tests.json`.
Après l'ajout ultérieur d'un PlayerStart à la carte de validation, son JSON doit
être régénéré; la preuve Git précédente est une copie figée distincte.

Les trois tests C++ de déterminisme, liaison au fichier et état non sauvegardé
avaient déjà réussi. Le contrôle Git/LFS compte désormais **19 tests réussis sous
PowerShell 5.1 et 19 sous PowerShell 7**, avec des marqueurs binaires clairement
identifiés comme tels. Une vérification supplémentaire emploie **deux vrais
Blueprints et une vraie carte Unreal**, tous préparés avec Git LFS et leurs JSON
dans un dépôt temporaire sans commit : contrôle réussi, aucune anomalie.
Preuve : `lot0-validation/real-git-pairs-2fd5697241ff4976939c88eabb6fab12/pair-result.json`.

## Comportement obtenu

`unreal_blueprint_text` propose export, read, manifest et export_all.
Le texte est enregistré à côté du Blueprint : `BP.uasset.json`. Il contient les
graphes, nœuds, broches, liens, variables, composants et propriétés réfléchies.
Les clés et ensembles sont triés; les tableaux qui ont un ordre le conservent.
Les limites de profondeur/taille sont signalées. Les notifications Unreal et
la fin des outils MCP déclenchent l'export des modifications.

Le JSON porte un état unsaved, dirty ou saved. Le contrôle Git refuse un état
non sauvegardé ou une empreinte binaire différente. Le plugin ne sauvegarde pas
le Blueprint binaire sans demande explicite. Git restaure le binaire et le texte
ensemble : le JSON d'inspection ne permet pas une reconstruction universelle.

Le manifeste version 2 inventorie les ressources enregistrées dans les montages
situés physiquement dans le projet, y compris ses plugins. Les cartes ont un
fichier `.umap.json`, contenant aussi leurs scripts de niveau chargés. Le contrôle
refuse les fichiers binaires nouveaux absents de cet inventaire. Avec CheckGitIndex,
il détecte également les binaires préparés dans un nouveau plugin non inventorié,
et vérifie les pointeurs LFS et le JSON effectivement préparé. Le manifeste version
1 reste compatible, avec sa couverture plus étroite explicitement indiquée.

## Commandes et résultat attendu

Appeler blueprint_text avec `{"operation":"export_all"}` après avoir sauvegardé
les ressources, puis préparer leurs binaires et leurs JSON ensemble dans Git.

```powershell
.\Scripts\CheckAssetText.ps1 -ProjectRoot 'D:\MonJeu' -CheckGitIndex
```

Attendu : code 0, passed true, issues vide. Une empreinte périmée, un texte absent,
une carte sans export ou un nouveau binaire inconnu fait échouer le contrôle.
Le modèle Git est dans `.gitattributes` et `Extras/Git/.gitignore`; les extensions
Unreal et textures sont en LFS, les JSON restent du texte. Aucun hook ni migration
de l'historique n'est imposé.

Compilation : utiliser `Scripts/BuildPlugin.ps1` avec le moteur 5.7.4 et un nouveau
dossier PackagePath hors des sources. Le BuildPlugin du fork a déjà réussi;
les ajouts d'inventaire ont ensuite compilé dans le projet de validation, code 0
(`lot0-validation/blueprint-inventory-build-57.json`). BuildPlugin final à rejouer
après les autres lots.

## Limites

Les données natives non réfléchies, pixels, géométrie brute, bytecode généré et
cellules World Partition non chargées ne sont pas recréés à partir du texte.
Les paquets externes inconnus sont refusés plutôt qu'ignorés; leur couverture doit
être étendue si un projet les utilise. Des scripts ne suivant pas les notifications
Unreal nécessitent un export explicite. L'export d'un plugin de projet est prévu
par la résolution des montages et la limite au dossier du projet; cette variante
n'a pas encore de fixture Unreal dédiée. Aucun contenu moteur n'est écrit.

## Texte court pour le README

Chaque Blueprint modifié reçoit un export JSON lisible à côté de son binaire.
Un contrôle Git/LFS vérifie la paire sauvegardée et détecte les nouveaux binaires
absents de l'inventaire. Le cycle réel création/modification/sauvegarde/relecture
et la paire Git de deux Blueprints et d'une carte sont vérifiés sous UE 5.7.4.
Le texte sert à relire les différences; Git conserve les binaires nécessaires.
