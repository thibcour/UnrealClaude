# Lot 23 : compilation regroupée et duplication d'acteur (résultats)

22 novembre 2026, à partir de 15920cf et du pont 68f09db. Ces deux défauts ont été trouvés
par la session qui construit U0.1 dans le projet Unreal de Hellas
(`C:\Users\thiba\Game\HellasUnreal\Hellas`, lu seulement). Preuves dans
`lot0-validation\lot23\`.

## 1. Le plugin ne compilait pas une fois regroupé (« unity »)

**Constat (projet Hellas).** Une fois ses fichiers regroupés, le plugin ne compilait plus.
Contournement posé par l'autre session, dans `HellasEditor.Target.cs` :
`DisableUnityBuildForModules = new string[] { "UnrealClaude" };`.

**Cause.** `Private/Widgets/SClaudeInputArea.h` déclarait `DECLARE_DELEGATE(FOnInputAction)`,
un nom qu'UMG déclare déjà (`UserWidget.h:272`, `DECLARE_DYNAMIC_DELEGATE(FOnInputAction)`).
L'erreur ne sort que si un fichier du plugin qui inclut UMG tombe dans le même lot que celui
du panneau. Le regroupement dépend du projet. Notre projet de vérification ne l'a jamais
rencontré : sa cible désactive seulement le unity adaptatif.

**Correction.** Le délégué privé du panneau Claude s'appelle maintenant
`FOnClaudeInputAction` (5 occurrences, dans ce seul en-tête). Ce n'est ni un outil ni un
paramètre MCP.

**Nouveau contrôle durable** : `Scripts\Tests\Test-UnityTogether.ps1 -EngineRoot -ProjectPath
-ReportRoot`. Il compile la cible éditeur avec **un seul fichier unity par module**
(`NumIncludedBytesPerUnityCPP = 1 << 30`, le regroupement le plus sévère). La cible n'est
modifiée que pendant la compilation : elle est copiée à côté, puis remise, même en cas
d'erreur. Codes de sortie : 0 compilé, 1 échec, 2 problème de préparation.

| Essai | Résultat | Preuve |
|---|---|---|
| Reproduction, 5.8.4, code d'avant | **échec**, C2371 « 'FOnInputAction' : redéfinition » | `build58-unity-avant.log` |
| Le script détecte le défaut (ancien en-tête remis) | code 1, la même erreur, cible remise | `unity58-ancien` |
| Script sur le code corrigé, avec recompilation forcée (`Module.UnrealClaude.cpp` recompilé, environ 75 s) | **5.8.4 et 5.7.4 réussis**, 0 erreur, 0 avertissement, cible remise | `unity58-corrige-2`, `unity57-corrige-2` |
| Même contrôle sur le code final du lot (avec le nouvel outil) | voir « Vérifié » | `unity58-final`, `unity57-final` |

Piège rencontré : une copie de fichier garde son ancienne date, et la compilation se croit
alors à jour. Pour une preuve, mettre la date du fichier copié à maintenant, puis vérifier
dans le journal la ligne `Compile [x64] Module.UnrealClaude.cpp`.

## 2. Aucun outil ne savait dupliquer un acteur

**Constat (U0.1).** Pour poser une version lointaine allégée des mêmes 2 000 points, il
fallait reposer tous les points. Les toolsets d'Epic (`EditorToolset/.../actor.py`,
`scene.py`, lus dans le moteur 5.8) savent ajouter, retirer, déplacer et fusionner des
acteurs, **pas les dupliquer**. Ce n'est donc pas un doublon d'Epic.

**Ajout** : `unreal_ue {domain:"actor", operation:"duplicate"}`, outil natif `actor_copy`
(annotations : modification). Paramètres :
- `actor_name` (étiquette ou nom) ;
- `name` (étiquette de la copie, qui doit être libre) ;
- `offset` `{x,y,z}` en cm ;
- `mesh` : un autre modèle pour tous les composants de maillage de la copie. Les instances
  sont gardées.

Le moteur fait la copie (`UEditorActorSubsystem::DuplicateActor`, identique en 5.7 et
5.8). Tout est vérifié **avant** la copie : acteur, nom libre, modèle chargé. La réponse
relit la copie : nombre et empreinte par composant, et **chaque instance comparée à la
source décalée de l'offset**, avec une tolérance (0,5 cm, 0,05°, 0,001 d'échelle). Si la
copie diffère, la réponse est une erreur.

**Écart trouvé en chemin, corrigé dans le même lot.** L'empreinte du lot 22 arrondit au
dixième de degré. Sur 20 000 orientations tirées au hasard, certaines tombent pile à la
limite d'un arrondi. Une infime variation de calcul (environ 1e-7 °) suffit alors à changer
l'empreinte, alors que la copie est juste : son étendue monde est exactement la source
décalée de 100 000 cm. Pour comparer une copie transformée, on utilise donc
`UnrealClaudeInstances::CountMismatches` (comparaison instance par instance avec tolérance),
avec un test C++ qui reproduit ce cas limite. L'empreinte reste valable pour ce qu'elle
prouvait au lot 22 : les mêmes données relues après réouverture (identiques au bit près).

| Essai réel, éditeur 5.8.4, carte `Lot22Cite` | Résultat |
|---|---|
| Version lointaine de `Lot22Maisons1` avec la sphère comme modèle | 1 000 instances, mêmes positions, modèle remplacé sur 1 composant |
| Copie de la forêt, décalée de 1 km | 20 000 instances, toutes identiques à la source décalée |
| Distances : maisons complètes jusqu'à 50 m, version lointaine au-delà (`set_property` `Instances.InstanceEndCullDistance` et `InstanceStartCullDistance` = 5000) | réglées sans erreur |
| `terrain.instances` | 9 groupes (7 du lot 22 + 2 copies) |
| Nom déjà pris, modèle absent, acteur absent | 3 refus, **aucune copie créée** (toujours 9 groupes) |
| Nettoyage | les 2 copies supprimées, carte non enregistrée |

Preuve : `dupliquer\session-20261122-220026` (session `Scripts\Tests\sessions\lot23-dupliquer.json`,
**12/12**). Les deux passages précédents du même essai (`…-215523`, `…-215742`) gardent
l'échec de la première comparaison.

## Vérifié

- Compilation éditeur normale 5.8.4 et 5.7.4 : réussie, sans avertissement.
- Contrôle « un seul fichier » sur le code final : **5.8.4 et 5.7.4 réussis**, 0 erreur,
  0 avertissement, `Module.UnrealClaude.cpp` vraiment recompilé, cible remise
  (`unity58-final`, `unity57-final`).
- Suite C++ 5.8.4 : **309/309**, aucun manquant (`automation58\automation-20261122T210405-ad758e38`).
- Pont : **332 réussis**, 1 ignoré (3 nouveaux : `tests/unit/lot23.test.js`). Le contrôle de
  correspondance couvre le domaine `actor`. Description du routeur : **3 112** caractères
  (limite 3 200). Liste d'outils éditeur ouvert : **15 695** (limite 18 000).
- Paquets `final58` et `final57` reconstruits : réussis, 0 avertissement, sans
  `node_modules` ; anciens gardés en `*-avant-lot23` (`build-final58`, `build-final57`).

## Ce qui n'est pas vérifié

- La compilation regroupée **dans le projet Hellas lui-même** : son contournement (une ligne
  de `HellasEditor.Target.cs`) pourra être retiré une fois son plugin mis à jour depuis le
  nouveau `final58`. Je n'ai rien modifié dans ce projet.
- La duplication d'acteurs Blueprint ou d'acteurs de carte World Partition n'a pas été
  essayée, seulement des acteurs à instances.
- Les distances de disparition ont été réglées, mais pas relues ni vues en image.
- La suite C++ n'a pas été rejouée en 5.7.4 : seule la compilation l'a été.
