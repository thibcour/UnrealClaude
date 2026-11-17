# Portage Unreal Engine 5.8.4

## Résultat du portage (17 novembre 2026)

**Le fork compile et fonctionne sous UE 5.8.4 (CL 58902052) et reste fonctionnel
sous UE 5.7.4, avec une seule source.** Tout ce qui suit a été exécuté pour de vrai
sur Windows 11, RTX 4060, D3D12, MSVC 14.44. Le projet 5.7.4 de validation n'a pas
été converti : une copie séparée `C:\Users\thiba\Game\UCValidation\UE58-00046735`
sert à 5.8.4 (seul son descripteur de plugin source porte `EngineVersion 5.8.0`).

### Vérifications réelles, par version

| Contrôle | 5.8.4 | 5.7.4 après portage |
|---|---|---|
| BuildPlugin (erreurs / avertissements) | 0 / 0 | 0 / 0 |
| Projet de test (éditeur, plugin, compagnon, jeu) | compile | compile |
| Suite C++ complète avec rendu, 292 tests attendus explicitement | **292/292** | **292/292** |
| MCP Play / Blueprint / Capture / Benchmark / Asset / Refusal / Diagnostics | 13/8/5/7/10/4/6 : **toutes réussies** | 13/8/5/7/10/4/6 : **toutes réussies** |
| Jeu empaqueté (BuildCookRun Development) | réussi, 265 s | réussi (lots 7–8) |
| GameTest, 7 codes dans le paquet et dans l'éditeur -game | **7/7 et 7/7** (graine 7031 → 583945, comme en 5.7) | 7/7 et 7/7 (lot 8) |
| Imports réels GLB/FBX | **7/7** | **7/7** |
| Tests hors moteur (PS 5.1 et 7, Vitest, Python) | — | 72+72, 259 (+1 ignoré amont), 11 |

Captures 5.8.4 contrôlées à l'œil : même cadrage, même cube et même éclairage
qu'en 5.7.4 (pas d'égalité au pixel revendiquée).

### Fonctionne sans changement / adapté / différence restante

| Sujet | Statut | Détail |
|---|---|---|
| Clés JSON (`FJsonObject::Values`) | **Adapté** | 5.8 stocke les clés en `UE::FSharedString` (FString en 5.7). 10 sites amont (`AnimationBlueprintUtils`, `MCPToolBase.h`, `MCPTool_AnimBlueprintModify`, `MCPTool_BlueprintModify`, `MCPTool_Material`, `MCPTool_SetProperty`) passent `FString(*Pair.Key)`; `TextExportCommon` copie clé + valeur avant le tri (ordre canonique inchangé). Le contournement `UE_JSONOBJECT_LEGACY_STRING_KEYS`, déjà obsolète en 5.8, n'est pas utilisé. |
| `OnBackBufferReadyToPresent` | **Adapté** | 2ᵉ paramètre : `const FTextureRHIRef&` en 5.7, `ISlateViewportProvider&` en 5.8. Paramètre générique `const auto&` (inutilisé). Sémantique de `GRenderThreadTime` relue dans le source 5.8 : identique. |
| `GetObjectsWithOuter(…, bool)` | **Adapté** | Obsolète en 5.8 (`EGetObjectsFlags`, absent en 5.7). Seule condition de version du fork : `Private/Verification/EngineCompat.h`. |
| Compteurs RHI | **Adapté, différence restante** | 5.7 : `STAT_RHITriangles`, `STAT_RHIDrawPrimitiveCalls`. 5.8 : `STAT_RHIDraws`, `STAT_RHIPrimitives` (tous types confondus, la macro ignore le type). Le benchmark lit les noms des deux moteurs; en 5.8 `triangles` est **indisponible avec la raison**, `primitives` est fourni. Les deux valeurs ne sont pas comparables. |
| Pipelines Interchange (échelle d'import) | **Adapté** | En 5.8 les FBX passent par `DefaultFBXOBJAssetsPipeline` (5.7 : `DefaultAssetsPipeline`). La recette règle temporairement tous les pipelines d'assets par défaut existants puis les restaure; la taille mesurée décide. Premier essai 5.8 : FBX ×2 non appliqué, détecté (pas de faux succès). |
| Réglages de cible du projet de test | **Adapté** | `BuildSettingsVersion.Latest` / `EngineIncludeOrderVersion.Latest` = V6/5_7 en 5.7 (inchangé), V7/5_8 en 5.8 (exigé par l'éditeur installé). |
| Descripteur du plugin | **Différence de distribution** | Le dépôt garde `EngineVersion 5.7.0` comme l'amont. BuildPlugin écrit la bonne valeur dans chaque paquet (5.7.0 / 5.8.0). Un plugin source copié dans un projet 5.8 doit porter 5.8.0, sinon l'éditeur sans surveillance l'ignore. Ne pas réutiliser les DLL d'une version dans l'autre. |
| Scripts | **Adapté** | `BuildPlugin`, `RunAutomation`, `BuildGame`, `TestMcpEditor` : `-ExpectedEngineVersion 5.7.4|5.8.4` (5.7.4 par défaut, contrôle conservé). `RunAutomation -ExpectedTestsFile Tests\ExpectedAutomationTests.txt`. |
| Tout le reste (PIE, Automation, journal, Blueprint texte/édition/rollback, captures, GameTest, diagnostics, refus, imports GLB) | **Sans changement** | Mêmes sources, mêmes résultats. |

### Défaut d'outillage révélé par le portage

Le premier passage C++ 5.8 a annoncé « passed » avec **un seul test** : le plugin
était ignoré (descripteur 5.7.0) et seul le test du compagnon a tourné. Le runner
n'avait pas de liste attendue. Désormais la liste des 292 tests est versionnée
(`Tests/ExpectedAutomationTests.txt`) et passée explicitement : un plugin absent
fait échouer la suite.

### Preuves (dossier `lot0-validation`)

`build-plugin58/build-20261117T215414-853e88d8` (premier BuildPlugin 5.8 propre),
essais en échec conservés (`…214635…`, `…` try2); `automation-58/automation-20261117T222201-e68dbc76`;
`automation-57-portage/automation-20261117T222239-e2e6f98e`; `mcp58-*` et
`mcp-benchmark-names-58`/`-57`; `mcp57-portage-*`; `game58/game-build-20261117T221352-63f0be36`;
`lot8-package58`, `lot8-editor58`; `real-import-58/real-import-20261117T222814-bb0355e4`,
`real-import-57/real-import-20261117T222840-9a90e21f`; `portage-validation-summary.json`;
`final-*.log` (tests hors moteur). BuildPlugin finaux : `build-final58`, `build-final57`.

### Limites

Matériel Intel non testé; configurations Test/Shipping non construites en 5.8;
le vrai rapport de plantage lu en 5.8 provient d'un plantage survenu sous 5.7
(seul son XML a été copié). Les registres ci-dessous restent la trace des API
contrôlées; ils ne constituent pas un audit exhaustif du code amont.

---

## Registre d'origine (préparation, conservé)

Mise à jour initiale : 17 novembre 2026, avant le portage effectif.

## Registre tenu pendant le développement

Chaque nouvelle API dont l'équivalence 5.8 n'est pas certaine doit être ajoutée
ici avec ses sites d'appel. Une ligne ne sera close qu'avec sa preuve : en-tête
5.8.4, compilation et test pertinent. Les API signalées obsolètes dans la
documentation ou par le compilateur 5.7 sont évitées lorsqu'une alternative
compatible existe. Ne pas masquer les avertissements de dépréciation.

| API / comportement | Fichier où elle est utilisée | État et contrôle à effectuer en 5.8.4 |
|---|---|---|
| `FRegexPattern(const FString&)`, `FRegexMatcher(const FRegexPattern&, const FString&)`, `FindNext()`, `GetCaptureGroup(int32)` | `UnrealClaude/Source/UnrealClaude/Private/Verification/CppDiagnosticParser.cpp` | Constructeurs et `FindNext` déjà employés en amont ciblant 5.7. Documentation 5.8 consultée pour le matcher. Vérifier les signatures dans `Internationalization/Regex.h`, la syntaxe ICU `(?i)`, les groupes facultatifs et les résultats des tests du parseur. Pas de compilation locale. |
| `FApp::IsUnattended()` | `UnrealClaude/Source/UnrealClaude/Private/ScriptPermissionDialog.cpp`, `Private/Tests/ClaudePermissionPolicyTests.cpp` | Vérifier `Misc/App.h` et le refus effectif d'une demande sans interface dans `UnrealEditor-Cmd -unattended`. La présence historique ne constitue pas une preuve d'exécution 5.8.4. |
| `FSlateApplication::IsInitialized()` | `UnrealClaude/Source/UnrealClaude/Private/ScriptPermissionDialog.cpp` | Même signature documentée en 5.7 et 5.8. Vérifier le comportement au démarrage et à l'arrêt de l'éditeur et avec `-nullrhi`; pas d'incertitude de nom actuellement, comportement encore non testé. |
| `FJsonObject::SetField`, `SetArrayField`, `SetNumberField`, `SetStringField`, `SetBoolField`, `FJsonValueNull`, `FJsonValueObject` | `Private/Verification/CppDiagnosticParser.cpp` | Vérifier dans le SDK 5.8.4 les conversions des pointeurs partagés et le JSON des positions absentes (`null`). Les appels de base sont déjà utilisés dans le dépôt; le nouvel ensemble n'est pas compilé ici. |
| Macros `IMPLEMENT_SIMPLE_AUTOMATION_TEST`, drapeaux `EditorContext` / `ProductFilter`, `FAutomationTestBase::TestTrue`, `TestFalse`, `TestEqual` | `Private/Tests/ClaudePermissionPolicyTests.cpp`, `Private/Tests/CppDiagnosticTests.cpp` | Même mécanisme que les tests d'origine. Vérifier la compilation des tests de développement, leur découverte et leur exécution dans le moteur 5.8.4. |
| `FString::ParseIntoArrayLines`, `TrimStartAndEnd`, `ToLower`, `Contains`; `FMath::Clamp`, `FCString::Atoi`, `MakeShared`, `TSet::Add/Contains`, `TArray::Add/Num`, `GetDefault<T>` | Parseur, outil MCP et tests du lot 0 | Pas d'incompatibilité connue; vérifier les surcharges et conversions du nouvel ensemble lors de la compilation 5.8.4, et les résultats dans les tests. |

Les chemins `Private/...` abrégés ci-dessus sont relatifs à
`UnrealClaude/Source/UnrealClaude/`.

## Points de construction hors API C++

### Appels ajoutés pendant la préparation du lot 1

| Fonction | Site d'appel | Vérification effectuée et restant à faire |
|---|---|---|
| `ULevelEditorSubsystem::EditorRequestBeginPlay`, `EditorRequestEndPlay` | `Private/Verification/PlaySessionService.cpp` | Déclarations `void()` lues dans le SDK 5.8.4 installé. Présence Python 5.7 documentée; signature C++ et exécution 5.7.4 à contrôler après installation. |
| `GEditor->GetEditorSubsystem<ULevelEditorSubsystem>`, `GEditor->PlayWorld` | Même service | Forme attendue dans le SDK; vérifier le type de `PlayWorld`, les requêtes différées et la destruction des mondes dans chaque moteur. Le service conserve seulement des références faibles aux mondes. |
| `FWorldDelegates::OnWorldPostActorTick`, `AddRaw`, `Remove` | Même service | Signature à trois paramètres lue dans `Engine/World.h` 5.8.4. Vérifier les ticks PIE, la pause et le démontage en 5.7.4, puis en 5.8.4. |
| `FTSTicker::GetCoreTicker`, `AddTicker`, `RemoveTicker`, `FTickerDelegate::CreateRaw` | Même service | Mécanisme déjà employé dans le dépôt pour les tâches. Vérifier la durée de vie et le retrait des rappels lors du déchargement. |
| `UWorld::GetTimeSeconds`, `FPlatformTime::Seconds` | Même service | Vérifier les attentes en temps simulé et réel, notamment pause, changement de monde et réinitialisation du temps. Les « frames » exposées sont des ticks de simulation, pas une preuve de présentation GPU. |

La lecture des en-têtes 5.8.4 ne marque pas le lot de portage final comme réalisé.

### Vérifications supplémentaires après disponibilité du SDK 5.7.4

Les déclarations `FRegexPattern(const FString&, ERegexPatternFlags)`,
`FRegexMatcher::GetCaptureGroup(int32)`, `FApp::IsUnattended` et
`FApp::GetSessionId` ont maintenant été lues dans le SDK **5.7.4**. Les
signatures utilisées existent; leur compilation dans le fork reste en attente
de MSVC et du SDK Windows. L'ancienne incertitude de présence dans le tableau
initial est donc levée pour ces noms.

| Appels du lot 1 | Fichiers | Vérification 5.7 / contrôle 5.8 restant |
|---|---|---|
| `IAutomationControllerModule::GetAutomationController`, chargement via `FModuleManager::LoadModuleChecked` | `Private/Verification/AutomationRunService.cpp` | En-têtes 5.7.4 et 5.8.4 lus. Vérifier l'initialisation effective et le déchargement. |
| `RequestAvailableWorkers`, `RequestTests`, `IsReadyForTests`, `GetNumDeviceClusters`, `GetFilteredTestNames`, `GetEnabledReports` | Même service | Déclarations présentes dans les deux SDK. Vérifier la découverte locale, les filtres actifs et les événements différés. |
| `GetEnabledTestNames`, `SetEnabledTests`, `GetNumPasses`, `SetNumPasses`, `GetTestState`, `RunTests`, `StopTests`, `OnTestsRefreshed`, `OnTestsComplete` | Même service | Déclarations présentes dans les deux SDK. Vérifier la restauration de la sélection, les annulations et les changements manuels concurrents du contrôleur global. |
| `IAutomationReport::GetEnabledTestReports`, `GetFullTestPath`, `IsSupported`, `GetNumResults`, `GetResults`; `FAutomationTestResults::GetEntries/GetErrorTotal`, `AutomationStateToString` | Même service | Les getters sont utilisés seulement pour un cluster supporté. Vérifier les résultats par cluster, les tests ignorés et les erreurs sans résultat. |
| `FOutputDevice::Serialize`, `CanBeUsedOnAnyThread`, `CanBeUsedOnMultipleThreads`; `GLog->AddOutputDevice/RemoveOutputDevice` | `Private/Verification/LogBufferService.cpp` | Signatures lues dans les deux SDK. Le service évite `SerializeBacklog`, signalé obsolète dès 5.7 : le backlog est traité par `AddOutputDevice`. Vérifier la concurrence et le retrait du device. |
| `FScopeLock`, `FDateTime::UtcNow/ToIso8601`, `FString::LeftInline` et JSON | Même service | Vérifier les surcharges et la borne mémoire, ainsi que les curseurs après rotation. Les deux nouveaux tests C++ restent non exécutés. |

Le service Automation utilise `GetFilteredReports`/`GetEnabledReports` et les
API actuelles; il n'appelle pas l'ancien getter de rapports signalé obsolète
dans le SDK 5.7. Les signatures ont été lues, pas encore compilées dans le fork.

- `Scripts/BuildPlugin.ps1` exige délibérément **5.7.4** pour les références
  actuelles. Le dernier lot devra rendre ce contrôle explicite pour 5.8.4,
  conserver les rapports 5.7 et utiliser une sortie neuve distincte.
- `UnrealClaude.uplugin` reste à `EngineVersion: 5.7.0`, comme le dépôt d'origine.
  Vérifier la politique de distribution et produire des binaires séparés par
  version de moteur; ne pas réutiliser les DLL 5.7 dans la 5.8.4.
- Vérifier alors MSVC, le Windows SDK et .NET avec les exigences **5.8.4**.
  Les prérequis 5.7 ne sont pas déclarés suffisants pour ce dernier lot.
- Rechercher les avertissements de dépréciation dans tout le plugin, y compris
  le code amont non modifié. Ce registre n'est pas encore un audit exhaustif
  des centaines d'appels du dépôt d'origine.

## Dernier lot : Portage 5.8.4

1. Archiver les preuves 5.7, puis lancer `RunUAT BuildPlugin` avec le moteur
   **5.8.4**, dans un dossier de sortie neuf. Garder le journal intégral et le
   rapport des erreurs, y compris celles sans fichier ou ligne.
2. Corriger chaque incompatibilité avec ce registre, les en-têtes et la
   documentation 5.8. Conserver des modifications séparées et des conditions
   de version seulement lorsqu'elles sont nécessaires et testées.
3. Recompiler et relancer tous les tests des lots précédents : C++ Automation,
   pont Node, scripts PowerShell, scénarios du jeu empaqueté, imports, captures
   et benchmarks. Donner les résultats réels; signaler explicitement tout
   test non exécuté ou ignoré.
4. Livrer un tableau « fonctionne sans changement / adapté / différence
   restante », les commandes et versions réellement utilisées, ainsi que les
   limites liées aux cartes Intel et NVIDIA. Ne pas déduire l'équivalence
   visuelle ou des performances d'une simple compilation réussie.

## Références consultées

- [FRegexMatcher, documentation Epic 5.8](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Core/FRegexMatcher?lang=en-US).
- [FSlateApplication, documentation Epic 5.7](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Slate/FSlateApplication?application_version=5.7).
- [FSlateApplication, documentation Epic 5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Slate/FSlateApplication).
- [FApp, documentation Epic actuelle 5.8](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Core/FApp?lang=en-US).

Certaines pages API demandées avec `application_version=5.7` n'ont pas pu être
consultées. Elles ne sont pas présentées comme des signatures 5.7 vérifiées.

## API ajoutées pendant les lots 2, 3, 6 et 10 — à revalider en 5.8.4

Toutes les API suivantes ont été lues dans les en-têtes **5.7.4** locaux.
Cela confirme leur présence en 5.7.4, pas une compilation de ces usages.
L'équivalence en 5.8.4 reste à contrôler lors du dernier lot.

| Fonctions/types | Fichiers du fork | Vérification nécessaire |
|---|---|---|
| `FProperty::ExportTextItem_Direct`, `ContainerPtrToValuePtr`, `ArrayDim`, `TFieldIterator`, `FScriptArrayHelper`, `FScriptMapHelper`, `FScriptSetHelper` | `Private/Verification/TextExportCommon.cpp` | Signatures const, conteneurs, propriétés statiques, structures natives; éviter `ElementSize`, obsolète depuis 5.5. |
| `FJsonValue`, `TJsonWriterFactory`, `WriteIdentifierPrefix`, `WriteNull` | Même fichier | Surcharges et sérialisation canonique, dont les dictionnaires et ensembles. |
| `FSHA1::Update/Final/GetHash`, `FPackageName::DoesPackageExist` sans GUID, `IFileManager::CreateFileReader/Move`, `FFileHelper::SaveStringToFile` | Même fichier | Fichiers UTF-8 et remplacement des sidecars, chemins et empreintes. Le faux raccourci SHA256 générique avec assertion n'est pas utilisé. |
| `UBlueprint::GetAllGraphs`, `NewVariables`, `GeneratedClass`, `USimpleConstructionScript::GetAllNodes`, `USCS_Node::GetVariableName`, `FEdGraphPinType::StaticStruct`, `UScriptStruct::ExportText`, `FTextStringHelper::WriteToBuffer` | `Private/Verification/BlueprintTextService.cpp` | Identités de graphe/broche, valeurs par défaut, propriétés CDO et SCS. |
| `FCoreUObjectDelegates::OnObjectModified`, `UPackage::PackageSavedWithContextEvent`, `FObjectPostSaveContext::SaveSucceeded/IsLastConcurrentSave/IsCooking/IsProceduralSave/IsFromAutoSave` | Même fichier | Cycle save/autosave/cook, événements sur le thread principal, démontage du plugin et modifications de scripts. L'ancien `PackageSavedEvent` obsolète n'est pas utilisé. |
| `IAssetRegistry::ScanPathsSynchronous/GetAssetsByClass`, `FAssetData::GetAsset`, `UClass::GetClassPathName` | Même fichier | Inventaire complet des sous-classes Blueprint; nouvelles ressources et grands projets. |
| `UEdGraphSchema::TryCreateConnection/IsPinDefaultValid`, `UEdGraphSchema_K2::GetPinDefaultValuesFromString`, `TrySetDefaultValue` | `Private/BlueprintGraphEditor.cpp` | Conversions, remplacements, pins reconstruits, validation des valeurs texte/objet/structure. |
| `UWorld::GetLevels/IsPartitionedWorld`, `ULevel::GetLevelScriptBlueprint(true)`, `AActor::GetComponents/GetActorLabel/GetActorTransform`, `GetObjectsWithOuter` | `Private/Verification/AssetTextService.cpp` | Scripts de niveau, acteurs externes, sous-objets, absence d'effets de chargement; les cellules non chargées restent exclues. |
| `FKismetEditorUtilities::CreateBlueprint`, `FBlueprintEditorUtils::CreateNewGraph`, `UK2Node_CallFunction::SetFromFunction/AllocateDefaultPins` | `Private/Tests/BlueprintEditingTests.cpp` | Création des fixtures en mémoire, compilation et erreurs de régression. |

Aucune des fonctions nouvelles n'a été choisie malgré un marquage obsolète connu
sur sa déclaration 5.7.4. Ce contrôle ne couvre pas tous les appels amont.

## API des lots 4, 5, 7, 8, 9 et 11 — validation encore nécessaire

| API et présence 5.7 | Fichier | À contrôler en 5.8.4 |
|---|---|---|
| `USceneCaptureComponent2D::CaptureScene`, `TextureTarget`, `CaptureSource`, `FOVAngle`; `USceneCaptureComponent::bAlwaysPersistRenderingState/bUseRayTracingIfEnabled`, `RegisterComponentWithWorld/DestroyComponent`, `SetWorldLocationAndRotation` : déclarations 5.7.4 lues | `Private/Verification/CaptureBoardService.cpp` | Déclarations et comportement de rendu, retrait du composant après erreur/annulation et perte de monde. Les options n'imposent pas une qualité cinéma. |
| `UTextureRenderTarget2D::InitCustomFormat/UpdateResourceImmediate`, `GameThread_GetRenderTargetResource`, `FRenderTarget::ReadPixels` : déclarations 5.7.4 lues | Même fichier | Format BGRA, gamma, lecture GPU, dimensions, restitution du tampon et cibles sur Intel. |
| `IImageWrapperModule::CreateImageWrapper`, `IImageWrapper::SetRaw/GetCompressed`, `FFileHelper::SaveArrayToFile(TArray64)` : déclarations 5.7.4 lues et mécanisme employé par l'amont | Même fichier | Signature et couleurs du PNG, alpha opaque, fichiers et erreurs d'encodage. |
| `TStrongObjectPtr::Reset/Get/operator bool`, `TWeakObjectPtr::Get/IsValid`, `GDynamicRHI`, `GUsingNullRHI` : déclarations 5.7.4 lues | Services de capture/benchmark | Retenues GC et démontage du module; refus explicite du RHI nul. |
| `FCoreDelegates::OnEndFrame`, `ENQUEUE_RENDER_COMMAND`, `GGameThreadTime`, `GRenderThreadTime`, `RHIGetGPUFrameCycles`, `FPlatformTime::ToMilliseconds` : déclarations 5.7.4 lues; conversions GPU confirmées dans UnrealClient.cpp | `Private/Verification/BenchmarkService.cpp` | Compteurs, threads et latence, présence réelle des timestamps GPU, influence de l'éditeur. Le service évite `FRHICommandList::GetGPUFrameCycles` et `GGPUFrameTime`, obsolètes en 5.7. |
| `UWorld::RemovePIEPrefix`, `ULevelEditorSubsystem::EditorRequestBeginPlay/EndPlay` : déclarations 5.7.4 lues | Même fichier | Démarrage/arrêt de la session possédée, timeout et interventions manuelles. La mesure de triangles/appels n'est pas implémentée. |
| `UGameInstanceSubsystem::Initialize/Deinitialize`, `USubsystem::ShouldCreateSubsystem`, `UWorld::HasBegunPlay/IsGameWorld`, `FTickerDelegate::CreateUObject` : présents dans le SDK 5.7.4 consulté | `Extras/UnrealClaudeTestRuntime/.../GameTestSubsystem.cpp` | Initialisation du monde, mode éditeur -game, PIE, cartes et destruction du sous-système. |
| `FParse::Value`, `FCommandLine::Get`, `FDefaultValueHelper::ParseInt/ParseDouble`, `FRandomStream::Initialize/RandRange` : déclarations 5.7.4 lues | Même compagnon et ses tests | Options invalides, négatives, noms, reproductibilité de la fixture et intégration propre au jeu. ParseDouble est aussi déclaré en 5.8.4, comportement à tester. |
| `FPlatformMisc::RequestExitWithStatus(bool,uint8,const TCHAR*)` : signature Windows et générique 5.7.4 lue, ainsi que générique 5.8.4 | Même compagnon | Code Windows réel avec fermeture normale; ne pas supposer qu'une demande de sortie garantit à elle seule le bon code. |
| `FXmlFile`, `EConstructMethod::ConstructFromBuffer`, `FXmlNode::FindChildNode/GetTag/GetContent`, `IFileManager::FindFiles/GetTimeStamp` : déclarations 5.7.4 lues | `Private/Verification/CrashReportParser.cpp` | XML invalide, absence de symboles, pile portable et sélection du dernier rapport; aucun chargement de DTD/entités. |
| `FBlueprintLoader::CompileBlueprintWithResult` : fonction du plugin amont | `Private/MCP/Tools/MCPTool_Diagnostics.h`, `MCPBlueprintLoadContext.h` | Messages/nœuds et compilation réelle; la modification en erreur conserve ses détails structurés. |
| `IPluginManager::FindPlugin/GetBaseDir`, `FBase64::Encode`, `FTCHARToUTF8` : mécanismes existants dans le SDK/amont | `Private/MCP/Tools/MCPTool_ImportModel.h` | Ressource Python présente dans BuildPlugin, encodage Unicode, tâche asynchrone et confirmation du script complet. |
| Python `get_editor_subsystem`, `EditorAssetSubsystem.list_assets/load_asset/save_loaded_asset`, `AssetToolsHelpers.get_asset_tools/import_asset_tasks`, `AssetImportTask` et `get_objects` : documentation Epic 5.7 et en-têtes consultés | `Resources/Python/import_model.py` | Noms exposés à Python, comportement Interchange GLB/FBX, options ignorées et synchronisation. Le champ `result` obsolète n'est pas utilisé. |
| Python `StaticMeshEditorSubsystem.set_lods/get_lod_count/get_lod_build_settings/set_lod_build_settings/get_number_materials/remove_collisions/add_simple_collisions/get_simple_collision_count`; structures `StaticMeshReductionOptions/Settings`, enum `ScriptCollisionShapeType` : documentation/en-têtes 5.7 consultés | Même script | Réduction et reconstruction, scale, export des propriétés Python, collision et disponibilité des modules d'import. L'ancien EditorStaticMeshLibrary obsolète n'est pas utilisé. |
| Python `StaticMesh.get_bounds/get_num_triangles/get_material/set_material`, `MaterialInterface`, `Vector` : UFUNCTION/types 5.7.4 consultés | Même script | Dimensions post-reconstruction, compteurs de LOD, affectations de matériaux et erreurs réelles. |
| Tests `IAutomationLatentCommand`, `ADD_LATENT_AUTOMATION_COMMAND`, `NonNullRHI` : mécanismes du SDK 5.7.4 | `Private/Tests/RenderVerificationTests.cpp` | Découverte et exécution avec rendu; ne pas compter ce smoke test comme exécuté sous -nullrhi. |

Les fonctions de base Core, JSON, fichiers et conteneurs partagées entre ces
fichiers suivent aussi les lignes précédentes du registre. Les surcharges, types
et chemins C++ de ces fichiers ont désormais compilé en 5.7.4. Leur exécution
reste partielle, notamment les imports Python et scénarios empaquetés. Cette
compilation ne valide aucune compatibilité 5.8.4.
Une recherche d'un nom dans un SDK n'est pas présentée comme une garantie d'API.

## Vérifications réelles acquises en 5.7.4

BuildPlugin amont et fork réussis. Les services hors protection transactionnelle
ont compilé; les 16 nouveaux tests de la première suite réussissent. Le lot 1
compte 13 vérifications réussies par le vrai MCP, dont échec, délai et annulation.
Cela remplace les mentions historiques « non compilé » pour ces services, sans
valider les autres usages ni la version 5.8.4.

| API/dépendance | Fichier | Vérification à refaire en 5.8.4 |
|---|---|---|
| `IAutomationControllerManager::SetFilter(MakeShared<AutomationFilterCollection>())`, `Misc/FilterCollection.h` | `Private/Verification/AutomationRunService.cpp` | Nécessaire à la découverte du catalogue dans un contrôleur neuf, comme dans AutomationCommandline 5.7.4. Il n'existe pas de getter public utilisé ici pour restaurer le filtre UI; la réinitialisation est signalée dans le résultat. |
| Module `AutomationTest`, `AutomationStateToString`; `EAutomationTestFlags_ApplicationContextMask` global | `UnrealClaude.Build.cs`, compagnon et fixture de tests | Liaison des états et nom exact du masque; compilés et testés en 5.7.4. |
| `FAutomationTestBase::AddCommand(IAutomationLatentCommand*)` prend possession via `MakeShareable` | `Tests/VerificationGame/.../AutomationNegativeTests.cpp` | Signature et annulation des commandes latentes; tests réels de délai/annulation réussis en 5.7.4. |
| `FPackageName::QueryRootContentPaths`, `IsValidLongPackageName`, `TryConvertLongPackageNameToFilename`; `IAssetRegistry::GetAssetsByPath` | `Private/Verification/BlueprintTextService.cpp`, `TextExportCommon.cpp` | Inventaire des montages physiques du projet et de ses plugins; déclarations 5.7.4 lues, compilation et inventaire Blueprint/carte testés. Refaire en 5.8, notamment contenu externe et paquets World Partition. |
| `UEditorEngine::BeginTransaction/EndTransaction/UndoTransaction/IsTransactionActive/CanTransact`, `UTransactor::GetUndoContext`, `FTransactionContext::Context` | `Private/Verification/BlueprintEditGuard.cpp` | Compilé et testé sous5.7.4 : six régressions Blueprint, dont rollback après vraie erreur de compilation et transaction étrangère préservée, puis MCP. Refaire en5.8.4. |
| `FLatestGameThreadStatsData::Get().Latest`, `FGameThreadStatsData::GroupNames/ActiveStatGroups`, `FActiveStatGroupInfo::CountersAggregate`, `FComplexStatMessage::GetShortName/GetValue_int64/GetValue_double(EComplexStatField::IncAve)` | `Private/Verification/RHICounterSampler.cpp` | Déclarations et source de publication HUD lues en 5.7.4. Lire uniquement sur le thread jeu; GetStatData ne couvre pas CountersAggregate. Vérifier de nouveau les champs, noms RHI, agrégations et disponibilité des compteurs en 5.8.4. |
| `UE::Stats::DirectStatsCommand`, `FStatGroupGameThreadNotifier::StatGroupNames`, `FCoreDelegates::StatCheckEnabled/StatEnabled/StatDisabled`, `GStatProcessingViewportClient` exporté | Même fichier | Compilé et mesures réelles réussies en5.7.4, consommateur virtuel et commandes fixes. Refaire STATS, retrait des délégués et publication en5.8.4; coexistence HUD utilisateur reste à tester. Stats2.h et l'ancien alias DirectStatsCommand sont évités. |
| `IConsoleManager::FindConsoleVariable`, `IConsoleVariable::GetFloat`, `FViewport::GetSizeXY`, `GRHIAdapterName`, `FDynamicRHI::GetName` | `Private/Verification/BenchmarkService.cpp` | Compilé et testé en5.7.4 surRTX4060/D3D12, réglages et taille1014×550 présents dans le rapport. Refaire en5.8.4. |
| `UEditorEngine::CancelRequestPlaySession`, `IsPlaySessionRequestQueued` | `Private/Verification/BenchmarkService.cpp` | Déclarations SDK5.7.4 lues puis compilation et annulation immédiate réellement testées. Refaire en5.8.4, sans annuler une demande appartenant à un autre usage. |
Les fonctions du plugin et les fonctions Python locales ne sont pas des API Unreal.

Références Python : [AssetImportTask 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/AssetImportTask?application_version=5.7),
[StaticMeshEditorSubsystem 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/StaticMeshEditorSubsystem?application_version=5.7),
[EditorAssetSubsystem 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/EditorAssetSubsystem?application_version=5.7).
