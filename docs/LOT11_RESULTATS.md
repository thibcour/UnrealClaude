# Lot 11 : diagnostics Blueprint et plantages

État au 17 novembre 2026 : **6 vérifications MCP réelles réussies sous UE 5.7.4**,
sur un Blueprint de fixture réellement cassé et sur un **vrai** rapport de plantage.
Un défaut du lecteur de plantages, invisible avec les tests hors moteur, a été
trouvé et corrigé. L'extraction des erreurs C++ reste dans le lot 0.

## Outil

`verification_diagnostics` propose :

- `blueprint_compile` : compile un Blueprint et renvoie les messages structurés du
  compilateur (gravité, texte, **nœud**, **chemin d'objet du nœud**), sans sauvegarder;
- `last_crash` : lit le `CrashContext.runtime-xml` le plus récent du dossier
  `Saved/Crashes` du projet : message, pile (40 lignes au plus), pile portable,
  type de plantage. Il refuse DTD et entités XML et ne renvoie ni minidump, ni
  identifiants machine ou compte, ni ligne de commande, ni environnement.

## Fixture ajoutée

`Tests/VerificationGame/Source/UCVerificationGame/BrokenBlueprintFixture.cpp` :
test Automation `UCFixture.CreateBrokenBlueprint`, réservé à la fixture en mode
unattended, idempotent. Il crée `/Game/Fixture/BP_FixtureBroken` : BeginPlay relié à
un appel de fonction inexistante (`UnrealClaudeMissingFunction`), même méthode que la
régression du lot 3. Le Blueprint est sauvegardé **cassé**, exprès; aucun asset
utilisateur n'est touché. MCP ne peut pas le produire : la protection du lot 3
annule toute modification qui casse la compilation. Exécuté avec succès :
`lot0-validation/fixture-brokenbp-57/automation-20261117T213240-d38d8352/`.
Le module de jeu dépend maintenant aussi de `BlueprintGraph` et `Kismet` (éditeur seulement).

## Vrai plantage utilisé

Le projet de validation contient deux vrais rapports, produits pendant les essais du
lot 9 (reconstruction de maillage abandonnée). Ils n'ont pas été provoqués pour ce lot.
Le plus récent est un **Ensure** (assertion non fatale) :
`SerializedElementSize == ElementSize` dans `Containers/Array.h` ligne 1615, pile
de 25 modules, **sans symboles** (`UnknownFunction`) : aucune ligne source n'est
inventée. Les valeurs privées du fichier (identifiants machine/compte, ligne de
commande) ont été lues localement par le test uniquement pour prouver qu'elles
**n'apparaissent pas** dans la réponse de l'outil.

## Vérifications réelles (suite MCP « Diagnostics »)

Commande : `Scripts/TestMcpEditor.ps1 -Suite Diagnostics …` (module
`Scripts/Tests/McpDiagnosticsChecks.mjs`). Preuve :
`lot0-validation/mcp-diagnostics-57/mcp-editor-eb41b9bd983440d8bc1525808bc66667/`.

| # | Contrôle | Résultat |
|---|---|---|
| 1 | Blueprint cassé : erreur structurée | 1 erreur, gravité Error, message « Impossible de trouver une fonction nommée "UnrealClaudeMissingFunction" dans "KismetSystemLibrary" », nœud « Unreal Claude Missing Function », chemin `…:EventGraph.K2Node_CallFunction_0`; binaire inchangé |
| 2 | Blueprint sain créé par MCP | compile, état UpToDate |
| 3 | Blueprint absent, opération inconnue | erreurs explicites |
| 4 | Vrai rapport de plantage | rapport le plus récent, 25 frames, aucune donnée privée ni minidump dans la réponse |
| 5 | Rapport synthétique **balisé** « SYNTHETIC … not a real crash » | lu comme plus récent, 2 frames, identifiant machine factice absent |
| 6 | Rapport avec DTD/entité externe | refusé |

Les rapports synthétiques sont créés par le test puis supprimés; ils ne sont pas
comptés comme des plantages réels. Les messages du compilateur suivent la langue de
l'éditeur (français ici).

Le lecteur hors moteur `Scripts/Get-LastCrash.ps1 -CrashRoot …` donne le même
rapport et les mêmes 25 frames, sans champ privé (`lot0-validation/get-lastcrash-real.json`).

## Défauts trouvés et corrigés

1. **Pile fusionnée en une seule ligne.** Sur le vrai rapport, `FXmlNode::GetContent()`
   remplace les retours à la ligne par des espaces : 25 frames arrivaient en une seule.
   Le test C++ ne couvrait qu'une pile d'une ligne, d'où son succès. Correction
   (`CrashReportParser.cpp`) : lecture du texte brut de l'élément dans le XML déjà
   validé, décodage des cinq entités XML; ajout de `portable_frames` (module + base +
   décalage), `crash_type` et `is_ensure`. Le test C++
   `UnrealClaude.Diagnostics.CrashContext` couvre maintenant une pile de 3 lignes,
   la pile portable, les entités et l'indicateur Ensure : réussi avec `CppLog`
   (`lot0-validation/crash-parser-cpp-57/automation-20261117T213550-8b7ab630/`).
2. **Harness MCP** : quand un processus enfant de l'éditeur avait déjà disparu,
   `taskkill` produisait une erreur fatale sous PowerShell 5.1 dans le nettoyage, et
   `result.json` n'était pas écrit (aucun processus n'est resté actif). Correction
   (`TestMcpEditor.ps1`) : l'erreur est capturée et notée dans `cleanup_warning`.

## Limites

- Horodatage des fichiers à la seconde : deux rapports écrits dans la même seconde
  ne sont pas départagés de façon garantie.
- Sans fichiers de symboles, la pile ne donne que modules et décalages.
- Un plantage fatal provoqué volontairement n'a pas été fait : le rapport réel
  disponible est un Ensure.
- Rejouer lors du portage 5.8.4.
