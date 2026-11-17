# Plan du fork UnrealClaude

Développement et vérification de jeux sous Unreal Engine

17 novembre 2026  |  Version cible UE 5.7  |  Windows 11

Ce fichier Markdown est désormais la **référence complète du plan**. Il reprend le document Word et ses ajustements validés; les prochaines mises à jour seront faites ici.

L’extraction des erreurs C++ est avancée au **lot 0**. Le jeu enregistrera ses scénarios sous **`-GameTest`**. Le dernier lot est **Portage 5.8.4**, après tous les autres, avec le registre des API à tenir à jour et la reprise de tous les tests.

[Prérequis et contrôles](PREREQUIS_5.7.md) · [Résultats réels du lot 0](LOT0_RESULTATS.md) · [Registre du portage 5.8](../PORTAGE_5.8.md)

Je propose de construire le fork autour d’une boucle de travail vérifiable : modifier, compiler, sauvegarder, tester, puis vérifier le résultat. L’IA doit pouvoir constater qu’une action a réussi, identifier précisément un échec et conserver les preuves utiles.

**Autorisation actuelle : poursuivre tous les lots**, puis le portage 5.8.4.
Les compilations BuildPlugin de référence et du fork ont désormais réussi sous
5.7.4. Dix vérifications réelles PIE/Automation/journal passent par MCP. Les
autres lots restent à valider individuellement, avec leur état exact dans
[PROGRESSION.md](PROGRESSION.md). Les constats initiaux ci-dessous décrivent
l'amont avant nos changements et ne valent pas résultats de validation du fork.

## Périmètre et principes

- Conserver les outils existants, leurs noms et leurs paramètres. Ajouter des champs aux résultats sans retirer les anciens.
- Garder une confirmation avant les scripts et laisser l’exécution automatique désactivée par défaut. Aucune clé ni aucun mot de passe dans le code.
- Avancer par petits changements séparés pour faciliter la récupération des mises à jour du dépôt d’origine.
- Prévoir un fonctionnement sans outil NVIDIA propriétaire sur une carte Intel intégrée compatible avec UE 5.7. Signaler les capacités indisponibles.
- Conserver les mentions MIT et le nom de l’autrice d’origine, Natali Caggiano, dans les deux dépôts concernés.

## Architecture proposée

Le plugin Editor reçoit les services de vérification et les nouveaux outils MCP. Le pont Node.js reçoit de petites extensions de routage et de résultats. Un compagnon facultatif distinct fournit les scénarios du jeu empaqueté, sans serveur MCP ni exécution de scripts dans le jeu livré.

MCP est l’interface par laquelle l’IA appelle des outils structurés. PIE signifie Play In Editor, une partie lancée à l’intérieur de l’éditeur. Un asset est une ressource Unreal, par exemple un Blueprint, un matériau ou un modèle.

## Lecture du dépôt et constats initiaux

Base examinée : commit 1f978379f0ff9d3af2b3e4032131cc003fa04dcb du plugin. Le pont Node.js est un sous-module d’un second dépôt, fixé au commit e7c96c617143f43070d47e41d3783a449d2519a4. Le fork devra donc suivre les deux dépôts. Le module actuel est de type Editor : les fonctions nécessaires au jeu empaqueté devront être séparées. [S1 à S3]

- Sécurité : bAutoApproveScripts est désactivé par défaut, mais le lancement de Claude Code active le contournement des permissions et autorise Bash. Le dialogue MCP ne couvre donc pas tous les chemins d’exécution. [S4]
- Tâches longues : le pont ne traite pas timed_out comme état terminal et peut relancer en mode synchrone après une erreur de soumission au résultat incertain. Une modification pourrait être exécutée deux fois. [S5]
- Blueprints : les erreurs de connexion d’un lot sont ignorées. Une connexion est créée directement après validation, sans appliquer toute la logique du schéma Unreal. Ces cas sont identifiés par lecture et restent à reproduire. [S6 et S7]
- Images : la capture actuelle produit un JPEG de 1024 × 576, qualité 70. Elle sera conservée ; un outil distinct produira les images de référence. [S8]

## Ordre de réalisation

| Lot | Objectifs | Résultat attendu |
| --- | --- | --- |
| 0 | Socle, sécurité et erreurs C++ | Compilation de référence, permissions et diagnostics C++ |
| 1 | Lancement et tests | PIE et Automation avec résultat final fiable |
| 2 | Texte et Git  ·  objectifs 2 et 10 | Blueprints lisibles et paire binaire texte vérifiée |
| 3 | Édition Blueprint | Corrections accompagnées de tests de régression |
| 4 | Captures | Images de référence et planches avant après |
| 5 | Performance | Échantillons bruts et statistiques CPU GPU |
| 6 | Assets et niveaux | Exports lisibles avec couverture explicitée |
| 7 | Construction du jeu | Compilation cuisson et empaquetage en ligne de commande |
| 8 | Scénarios empaquetés | Options de test et codes de sortie du jeu |
| 9 | Import | Recettes GLB et FBX contrôlées après import |
| 11 | Diagnostics complémentaires | Erreurs Blueprint et dernier rapport de plantage |
| Final | Portage 5.8.4 | Compilation 5.8.4, corrections et reprise de tous les tests |

Dans la suite, P/ désigne UnrealClaude/Source/UnrealClaude/Private/ et B/ désigne UnrealClaude/Resources/mcp-bridge/. Les fichiers annoncés nouveaux sont des propositions de création.

## Lot initial pour établir une base sûre

**But.** Disposer d’une base qui compile et dont les protections sont vérifiées avant d’ajouter les nouveaux outils.

**Fichiers concernés** — Existants : P/ClaudeSubsystem.cpp ; P/ClaudeCodeRunner.cpp ; Public/UnrealClaudeSettings.h ; tests de permission ; B/lib.js ; tests asynchrones ; .gitmodules ; README et licences.

- Conserver la confirmation pour les scripts Python, C++, console et utilitaires d’éditeur.
- Désactiver le contournement global des permissions et l’autorisation automatique de Bash par défaut. Vérifier comment le CLI réagit à une demande non approuvée.
- Reconnaître toutes les fins de tâche et empêcher une relance automatique après une réponse de soumission perdue.
- Compiler le plugin inchangé et relever les résultats des tests existants.

**Tests automatiques.** Refus d’un script, absence d’auto-approbation par défaut, délai dépassé et réponse de soumission perdue sans double exécution.

**Ajout validé au lot 0.** Extraire les erreurs C++ avec fichier, ligne, colonne et message dès la première compilation. Ajouter un outil MCP de lecture du journal, un parseur PowerShell et un rapport JSON de BuildPlugin. Les diagnostics Blueprint et les plantages restent à l’objectif 11.

**Risque moyen.** Le fonctionnement des permissions du CLI doit rester utilisable dans le panneau intégré.

## Objectif 1 pour lancer et tester le jeu

L’IA pourra démarrer une partie, attendre des secondes réelles, du temps simulé ou des images de simulation, puis arrêter. L’éditeur restera réactif pendant les attentes : aucun sommeil bloquant sur son thread principal.

**Fichiers concernés** — Nouveaux : P/Verification/PlaySessionService.{h,cpp} ; AutomationRunService.{h,cpp} ; P/MCP/Tools/MCPTool_PlaySession.{h,cpp} ; MCPTool_AutomationRun.{h,cpp} ; Scripts/RunAutomation.ps1 ; tests dans P/Tests/.

**Fichiers concernés** — Adaptations : MCPToolRegistry.cpp ; gestion des tâches ; B/tool-router.js ; MCPTool_GetOutputLog.* ; UnrealClaude.Build.cs.

La lecture du journal deviendra incrémentale avec un curseur. Une demande acceptée renverra un identifiant ; le résultat final indiquera les tests trouvés, exécutés, réussis, échoués, ignorés et interrompus. L’acceptation de la demande ne signifiera pas que le test a réussi.

Le script PowerShell lancera UnrealEditor-Cmd, attendra la fin des tests et contrôlera le code du processus, un rapport JSON propre à cette exécution, la présence des tests attendus, leurs résultats individuels et un délai maximal. Aucun test trouvé, rapport absent ou rapport ancien devra faire échouer le script. Epic documente -ExecCmds et -ReportExportPath en UE 5.7. [S9]

**Tests automatiques.** Démarrage et arrêt PIE, comptage d’images, test réussi, échec volontaire, filtre inexistant et expiration.

**Risque élevé.** Le cycle de vie des mondes et l’annulation des tâches demandent une attention particulière. Les tests graphiques seront séparés des tests compatibles avec -nullrhi, qui désactive le rendu.

## Objectifs 2 et 10 pour lire les Blueprints et suivre les changements

**Fichiers concernés** — Nouveaux : P/TextExport/BlueprintTextExporter.{h,cpp} ; P/MCP/Tools/MCPTool_BlueprintText.{h,cpp} ; Scripts/CheckAssetText.ps1 ; .gitattributes ; compléments au .gitignore.

**Fichiers concernés** — Adaptations : MCPBlueprintLoadContext.h ; outils de modification des Blueprints ordinaires et d’animation ; point de sauvegarde des assets.

Chaque Blueprint modifié aura un fichier adjacent, par exemple Content/Gameplay/BP_Player.uasset.json. Il contiendra les graphes, nœuds, identifiants, broches, liens, variables, valeurs par défaut et composants pris en charge. Un classement stable rendra les différences Git utiles.

L’export distinguera l’état en mémoire de l’état enregistré. Un contrôle Git détectera une paire binaire et texte manquante ou périmée. Les .uasset et .umap restent la source de vérité : le texte sert à lire et comparer. Un retour arrière restaurera le binaire avec Git LFS et son export associé. La reconstruction fidèle d’un Blueprint quelconque depuis ce JSON n’est pas garantie.

Git LFS sera prévu pour les assets, niveaux et textures. Les exports JSON resteront de simples fichiers texte suivis par Git.

**Tests automatiques.** Deux exports identiques sans changement, modification d’une variable visible dans le diff, paire périmée rejetée et règles LFS vérifiées.

**Risque moyen à élevé.** Certains graphes sont reconstruits à la compilation et certains types de nœuds demandent un traitement spécialisé.

## Objectif 3 pour fiabiliser les modifications Blueprint

**Fichiers concernés** — Existants : P/BlueprintGraphEditor.* ; BlueprintEditor.* ; BlueprintLoader.* ; P/MCP/Tools/MCPTool_BlueprintModify.* ; outils d’animation selon les reproductions. Nouveaux tests Blueprint et tests de parité du pont.

Les premiers cas à reproduire sont les suivants :

- Une connexion exige une conversion ou le remplacement d’un lien existant.
- Une connexion invalide est présente dans un lot.
- Un nœud invalide arrive après plusieurs créations valides.
- Une valeur de chaîne vide est bloquée par l’extraction d’un paramètre obligatoire non vide.
- Un nœud est supprimé puis réutilisé.
- Une compilation échoue et doit identifier le nœud responsable.

Chaque correction aura un test qui échoue avant elle. Les lots devront annoncer leur résultat partiel ou restaurer leur état initial. Une transaction Undo ne sera pas considérée comme une preuve de restauration automatique.

La compilation possède déjà une structure de diagnostics ; elle sera étendue plutôt que doublée par un système concurrent. [S10]

**Test automatique par correction. Risque élevé.** Les graphes d’animation auront leurs propres cas de régression.

## Objectif 4 pour produire des images de référence

**Fichiers concernés** — Nouveaux : P/Verification/CaptureService.* ; outil MCP de capture ; tests.

L’outil recevra une liste de caméras avec position, cible, champ de vision, résolution et destination. Il produira des PNG et un manifeste décrivant les réglages utilisés. Il attendra la disponibilité du rendu, conservera une phase de stabilisation et restaurera la caméra après l’opération.

Le mode courant fonctionnera sans dépendance au ray tracing. Un rendu cinématique supplémentaire pourra être ajouté ensuite. L’API de capture haute résolution est documentée en 5.7. [S11]

**Tests automatiques.** Une scène connue produit une image aux dimensions attendues ; plusieurs vues sont rendues ; la caméra initiale est restaurée.

**Limite.** La comparaison utilisera une tolérance. Des pixels strictement identiques entre NVIDIA et Intel ne sont pas garantis.

## Objectif 5 pour mesurer les performances

**Fichiers concernés** — Nouveaux : P/Verification/PerformanceCaptureService.* ; outil MCP de benchmark ; tests statistiques.

Le benchmark fixera la carte, la caméra, la résolution, la qualité, la durée et la phase d’échauffement. Il conservera les échantillons bruts et renverra la médiane, les 95e et 99e centiles et le maximum. Le 95e centile est la durée sous laquelle se situent 95 % des images mesurées.

Les temps du thread de jeu, du thread de rendu et du GPU seront distingués. Les triangles et appels de rendu porteront une définition précise, notamment avec Nanite. Une mesure indisponible sera annoncée comme telle, jamais remplacée par zéro. -nullrhi ne servira pas à mesurer le GPU et aucun outil NVIDIA propriétaire ne sera obligatoire.

**Tests automatiques.** Calcul des centiles sur une série connue, rejet d’une capture vide et résultat explicite quand le GPU n’est pas mesurable.

**Risque élevé.** La récupération et l’alignement des compteurs dépendent du moteur graphique et du pilote.

## Objectif 6 pour rendre les assets et niveaux lisibles

**Fichiers concernés** — Nouveaux : P/TextExport/ObjectPropertyExporter.* ; LevelTextExporter.* ; exporteur de matériaux ; outils MCP d’export et de lecture des propriétés.

Le socle générique lira les propriétés réfléchies par Unreal, c’est-à-dire les propriétés que le moteur expose à son système d’inspection. Des exporteurs spécialisés compléteront les acteurs, composants, matériaux et niveaux.

Un export générique ne peut pas rendre lisibles toutes les données binaires privées de tous les types d’assets. Chaque résultat indiquera sa couverture et ses omissions. Les mondes World Partition demanderont un traitement des acteurs externes et des éléments non chargés. Les réglages du projet resteront dans leurs fichiers .ini.

**Tests automatiques.** Acteur avec composants et références, matériau simple et niveau dont un élément non chargé est correctement signalé.

**Risque élevé.** La couverture doit être explicitée par type d’asset et par niveau de chargement.

## Objectif 7 pour compiler et empaqueter le jeu

**Fichiers concernés** — Nouveaux : Scripts/BuildGame.ps1 ; tests du script.

Le script appellera RunUAT BuildCookRun, conservera le journal complet, produira un résumé des erreurs et vérifiera les fichiers attendus dans une sortie propre. Il distinguera compilation, cuisson et empaquetage, les étapes décrites par Epic. La cuisson prépare les ressources pour la plateforme cible. [S12]

**Tests automatiques.** Compilation réussie, erreur C++ volontaire et sortie incomplète rejetée.

Le résultat ne reposera pas seulement sur une recherche du mot « erreur » dans le journal : le code du processus et les fichiers réellement produits seront vérifiés.

## Objectif 8 pour lancer des scénarios dans le jeu empaqueté

**Fichiers concernés** — Nouveau compagnon : Extras/UnrealClaudeTestRuntime/ avec son descripteur, son module et ses tests.

Le compagnon interprétera -GameTest, -Seed et -SimSpeed. Il choisira un scénario enregistré, écrira son résultat structuré, pourra imprimer les lignes [test] nom : true/false et demandera une sortie avec statut.

Le jeu devra fournir ses scénarios métier : le plugin ne peut pas deviner comment tester sa sauvegarde. L’accélération de la simulation demande aussi un point d’intégration dans le jeu ; une simple dilatation du temps ne garantit pas le même résultat.

Le compagnon sera réservé aux builds de test prévus et ne fournira aucun serveur MCP.

**Tests automatiques.** Scénario réussi, scénario échoué, scénario inconnu et reproductibilité d’une graine sur une fixture contrôlée.

## Objectif 9 pour importer des modèles GLB et FBX

**Fichiers concernés** — Nouveaux : P/Verification/ModelImportService.* ; outil MCP ; Scripts/Python/import_model.py ; recettes d’import textuelles.

Le même descriptif alimentera l’outil et le script : source, destination, unités, matériaux, niveaux de détail et collision. L’approbation du script restera obligatoire.

Les dimensions, matériaux, LOD et collisions seront vérifiés après l’import. Les réglages seront adaptés au chemin d’import utilisé : la documentation indique notamment que certains paramètres d’AssetImportTask sont ignorés avec Interchange. [S13]

**Tests automatiques.** GLB et FBX de dimensions connues, réimport sans doublon, source absente et recette incompatible.

**Risque élevé.** Les importeurs et les catégories de maillages n’acceptent pas tous les mêmes options.

## Objectif 11 pour localiser les erreurs et lire les plantages

**Fichiers concernés** — Nouveaux : P/Verification/DiagnosticService.* ; outils MCP de diagnostics et de plantage ; tests de parseurs.

- Compilation C++ : extraction avancée au lot 0 afin de servir dès les premières compilations.
- Compilation Blueprint : asset, graphe, identifiant du nœud et broche quand disponibles.
- Plantage : dernier dossier correspondant au projet, contexte et pile disponibles.

Une pile complète dépend des symboles de débogage et du contenu du rapport. Un fichier .dmp ne donnera pas toujours des noms de fonctions exploitables.

**Tests automatiques.** Journaux de référence, erreur liée à un nœud, rapport absent, rapport tronqué et plantage sans symboles.

## Vérification des API Unreal Engine

Chaque livraison distinguera existence documentée, signature C++ vérifiée et compilation réussie. Aucune compilation locale UE 5.7 n’a été effectuée pendant la lecture initiale. Les signatures restant à vérifier seront contrôlées dans le SDK avant leur utilisation.

| API envisagée | Niveau de vérification |
| --- | --- |
| LevelEditorSubsystem<br>editor_request_begin_play()<br>editor_request_end_play()<br>is_in_play_in_editor() | Existence confirmée dans la documentation Python 5.7. Liaison C++ à vérifier dans les en-têtes avant compilation. [S14] |
| FKismetEditorUtilities<br>CompileBlueprint() | Appel présent dans le plugin ciblant 5.7. Compilation locale non effectuée. |
| UEdGraphSchema<br>TryCreateConnection()<br>FCompilerResultsLog | Candidats pour la correction. Signatures exactes 5.7 à vérifier avant utilisation. |
| AutomationLibrary<br>take_high_res_screenshot() | Confirmée dans la documentation 5.7. Comportement et achèvement à tester. [S11] |
| AssetTools.import_asset_tasks()<br>AssetImportTask.get_objects()<br>is_async_import_complete() | Confirmées en 5.7. Recettes et importeurs à vérifier sur les fichiers de test. [S13 et S15] |
| StaticMeshEditorSubsystem<br>set_lods()<br>add_simple_collisions() | Documentées en 5.7. Recettes concrètes à valider sur les imports. [S16] |
| Réflexion C++ et sauvegarde<br>Compteurs RHI et CSV<br>FParse::Value()<br>RequestExitWithStatus() | Choix et signatures à vérifier dans le SDK 5.7 pendant les lots concernés. Aucune implémentation supposée validée ici. |

## Livraison et vérification de chaque objectif

Le plan étant validé, chaque objectif sera livré séparément avec les éléments suivants :

- Les fichiers modifiés complets et la liste des nouveaux fichiers.
- Les tests automatiques, les commandes exécutées et leurs résultats réels.
- La commande de compilation adaptée aux chemins du poste.
- Les manipulations simples à effectuer et les résultats attendus à l’écran.
- Un court ajout au README et les limites restantes.

La compilation du plugin utilisera cette forme de commande PowerShell :

```powershell
& "$UE\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin `
  "-Plugin=$Plugin" "-Package=$Sortie" -TargetPlatforms=Win64
```

$UE, $Plugin et $Sortie seront remplacés par des chemins vérifiés. Cette commande n’a pas été exécutée. BuildPlugin compile et prépare le plugin ; BuildCookRun prépare le jeu et ses ressources.

**Ordre validé.** Réaliser et valider le lot 0 sous UE 5.7.4, puis aborder les objectifs un à un avec leurs preuves de fonctionnement. Le jeu enregistrera ses propres scénarios sous le nom neutre -GameTest.

## Dernier lot pour porter le plugin vers Unreal Engine 5.8.4

Après tous les autres lots, compiler le plugin avec RunUAT BuildPlugin sous Unreal Engine 5.8.4 et conserver toutes les erreurs. Corriger chaque incompatibilité avec PORTAGE_5.8.md et la documentation 5.8, puis relancer tous les tests automatiques des lots précédents dans la 5.8.4. Livrer les résultats réels et un bilan des fonctions inchangées, adaptées et des différences restantes.

Pendant le développement 5.7, tenir PORTAGE_5.8.md à jour pour chaque API dont l’équivalence en 5.8 est incertaine : nom, fichier d’utilisation et vérification nécessaire. Éviter les API déclarées obsolètes quand une alternative compatible existe. La présence de 5.8.4 sur le PC ne change pas la cible de développement 5.7.4.

## Références du plan

S1  [Dépôt et README UnrealClaude](https://github.com/Natfii/UnrealClaude/tree/1f978379f0ff9d3af2b3e4032131cc003fa04dcb)

S2  [Sous-module MCP et descripteur Editor](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/.gitmodules)

S3  [Licence MIT et attribution d’origine](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/UnrealClaude/LICENSE)

S4  [Lancement du CLI et permissions](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/UnrealClaude/Source/UnrealClaude/Private/ClaudeSubsystem.cpp#L95)

S5  [Pont Node et gestion des tâches](https://github.com/Natfii/ue5-mcp-bridge/blob/e7c96c617143f43070d47e41d3783a449d2519a4/lib.js#L177)

S6  [Connexions de nœuds Blueprint](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/UnrealClaude/Source/UnrealClaude/Private/BlueprintGraphEditor.cpp#L233)

S7  [Création et connexions par lots](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/UnrealClaude/Source/UnrealClaude/Private/MCP/Tools/MCPTool_BlueprintModify.cpp#L422)

S8  [Capture de vue actuelle](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/UnrealClaude/Source/UnrealClaude/Private/MCP/Tools/MCPTool_CaptureViewport.cpp#L14)

S9  [Exécution Automation en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine?application_version=5.7)

S10  [Résultats de compilation Blueprint existants](https://github.com/Natfii/UnrealClaude/blob/1f978379f0ff9d3af2b3e4032131cc003fa04dcb/UnrealClaude/Source/UnrealClaude/Private/MCP/MCPBlueprintLoadContext.h#L117)

S11  [AutomationLibrary en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/AutomationLibrary?application_version=5.7)

S12  [BuildCookRun en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine?application_version=5.7)

S13  [AssetImportTask en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/AssetImportTask?application_version=5.7)

S14  [LevelEditorSubsystem en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/LevelEditorSubsystem?application_version=5.7)

S15  [AssetTools en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/AssetTools?application_version=5.7)

S16  [StaticMeshEditorSubsystem en UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/StaticMeshEditorSubsystem?application_version=5.7)

Le descripteur du module est également accessible dans UnrealClaude/UnrealClaude.uplugin au commit du plugin indiqué plus haut. Les constats de code sont issus de la lecture ; les corrections et tests décrits sont à réaliser.
