# Lot 0 réalisé et validations restantes

**État courant au 17 novembre2026 : BuildPlugin de référence et du fork réussis
sous5.7.4; tests C++ et intégrations MCP exécutés.** Les prérequis sont installés,
le socle compte17 tests PowerShell réussis sous chaque version et le pont259
réussis/1ignoré. Voir [la passation complète](../PASSATION_CLAUDE.md) et PROGRESSION.

## Historique de la livraison initiale — résultats remplacés par le checkpoint

Les paragraphes et tableaux ci-dessous conservent l'état de la première livraison.
Leurs mentions d'attente de compilation et de SDK absent sont historiques.
Les lots suivants ont depuis été préparés sur autorisation explicite; voir PROGRESSION.md. Les ajustements `-GameTest` et le
dernier lot de portage 5.8.4 sont intégrés au plan, sans changer la cible 5.7.

**Mise à jour pendant la poursuite autonome autorisée :** UE 5.7.4 est maintenant
accessible et une vraie tentative de `RunUAT BuildPlugin` des sources amont a
échoué avec le code **6** : « Platform Win64 is not a valid platform to build ».
MSVC et le Windows SDK restent absents. L'installateur Microsoft s'est arrêté
sur la demande administrateur Windows (`0x80070642`). Le parseur a été étendu
pour remonter cette erreur sans inventer une ligne source; ses suites comptent
désormais **16 tests réussis sous PowerShell 5.1 et 16 sous PowerShell 7**.
Le lot 1 a été préparé pendant cette attente, avec 14 tests hors moteur du runner
dans chaque PowerShell. L'état à jour est dans [PROGRESSION.md](PROGRESSION.md);
les tableaux ci-dessous conservent la référence de la livraison initiale.

## Origine et périmètre

- Plugin : `Natfii/UnrealClaude`, commit
  `1f978379f0ff9d3af2b3e4032131cc003fa04dcb`.
- Sous-module Node : `Natfii/ue5-mcp-bridge`, commit
  `e7c96c617143f43070d47e41d3783a449d2519a4`.
- Travail dans une copie locale isolée. Aucun commit, push, dépôt GitHub publié
  ou modification du projet Hellas. Les deux licences MIT sont conservées.
- Les dépendances du pont ont été préparées avec son `package-lock.json`
  inchangé, `npm ci --ignore-scripts`, Node **24.22.1**, npm **11.6.2** utilisé
  temporairement pour cette préparation, Vitest **4.0.18**. Aucun paquet global
  ni logiciel système n'a été installé.

## Comportement obtenu dans le code

1. Les nouvelles requêtes du panneau n'activent plus le contournement global
   des permissions. Elles forcent le mode `default` du CLI et refusent `Bash`.
   Les scripts passent par le mécanisme MCP d'approbation déjà présent.
2. Le réglage `bAutoApproveScripts` reste désactivé par défaut. Le champ C++
   d'opt-in explicite `bSkipPermissions` est conservé pour compatibilité, ainsi
   que le réglage amont d'auto-approbation; aucun n'est activé par le panneau.
   Une demande de dialogue sans interface ou en mode unattended est refusée.
3. Le pont reconnaît `completed`, `failed`, `cancelled`, **`timed_out`**. Une
   réponse de soumission perdue, illisible ou incohérente ne déclenche plus une
   seconde modification. Le résultat précise que l'issue est inconnue.
4. Le repli synchrone reste possible après un refus explicite d'admission ou
   l'absence de l'ancien endpoint (HTTP 404/405). Une expiration côté client
   conserve le `task_id`; elle ne signifie pas que l'éditeur a arrêté le travail.
   Le délai reste actif pendant la lecture du JSON des requêtes asynchrones.
5. Le nouvel outil **`unreal_get_cpp_diagnostics`** analyse un texte de journal
   fourni, sans lancer de compilation ou lire de fichier arbitraire. Il renvoie
   fichier, ligne, colonne, gravité, code et message. Son exécution réelle dans
   Unreal reste à vérifier.
6. Le parseur PowerShell et `Get-CppDiagnostics.ps1` sont utilisables hors de
   l'éditeur. Les positions inconnues restent `null`; les messages répétés sont
   dédoublonnés. Un journal sans diagnostic n'est pas une preuve de succès.
7. `BuildPlugin.ps1` appelle RunUAT, conserve stdout/stderr et produit
   `build-result.json`. Il exige une sortie neuve, refuse une sortie dans les
   sources ou le moteur, vérifie les fichiers produits et garde les codes de
   sortie. Son délai maximal ne vise que le processus qu'il a lancé et ses
   descendants. Les essais de ce mécanisme ont utilisé un faux RunUAT contrôlé.

## Résultats réellement exécutés

| Contrôle | Résultat | Limite de la preuve |
|---|---|---|
| Pont original, sans modification | **243 réussis, 1 ignoré**, 10 fichiers, code 0 | Tests Node avec doubles de serveur; aucun éditeur lancé. |
| Première série de régressions sur le code original | **7 échecs, 3 réussites** sur 10 cas | Prouve la reproduction des défauts ciblés avant correction. Un onzième cas sur la lecture du corps JSON a été ajouté ensuite. |
| Pont final | **254 réussis, 1 ignoré**, 11 fichiers, code 0 | Tous les anciens tests restent verts; le test qui attendait une relance réseau a été adapté à l'absence de relance volontaire. |
| Couverture du pont final | **97,17 % des lignes**, **88,64 % des branches**; seuils globaux respectés | Périmètre de couverture amont; ne mesure ni C++ ni UE. |
| Tests PowerShell 5.1 | **15 réussis, 0 échec**, code 0, version **5.1.26100.9818** | Tests de parseur et de processus RunUAT simulé, pas une compilation C++. |
| Tests PowerShell 7 | **15 réussis, 0 échec**, code 0, version **7.6.9** | Même périmètre hors moteur, exécution distincte. |
| Précontrôle de compilation amont | **`prerequisite_missing`, code 2**, aucun processus UAT lancé | `RunUAT.bat` et `Build.version` 5.7.4 absents lors de la tentative. |
| Précontrôle de compilation modifiée | **`prerequisite_missing`, code 2**, aucun processus UAT lancé | Même prérequis manquant. Une compilation réussie n'est pas revendiquée. |
| Tests C++ Automation existants et deux nouveaux tests | **Non exécutés** | Moteur et compilateur requis. |
| Essai du CLI Claude, dialogue interactif et outil MCP C++ | **Non exécutés** | Nécessitent l'éditeur compilé et, pour le panneau, Claude installé et authentifié. |

Le test Node ignoré est le marqueur informatif amont « router <-> C++ op parity
(skipped - standalone bridge clone) is informational only when running outside
the parent repo ». Ce n'est pas un test UE déclaré réussi.

Les 15 cas PowerShell couvrent la syntaxe, MSVC, UHT, Clang, le linker, les
positions absentes, Unicode, un préfixe de build, les séquences de couleur,
le dédoublonnage, un journal propre, le JSON, un fichier absent, le moteur
absent, les sorties neuves, l'échec du processus, le faux succès, les fichiers
manquants, la conservation d'une sortie existante et l'arrêt au délai maximal.
Certaines lignes regroupent plusieurs assertions dans un même cas de test.

La vérification finale a corrigé un point du protocole d'essai : le terminal
avait d'abord utilisé PowerShell 7 pour les deux séries. La série 5.1 retenue
ci-dessus a été relancée par le chemin explicite de Windows PowerShell. Le test
négatif du fichier absent tient compte de sa gestion particulière de stderr.

## Commandes pour reproduire

Dans les exemples suivants, extraire ou copier les sources dans un chemin court
comme **`C:\Dev\UnrealClaude`**, et ouvrir PowerShell dans ce dossier. Le code
complet de tous les fichiers modifiés se trouve dans la livraison. Les sorties
de compilation vont dans un autre dossier; elles doivent être neuves.

Tests hors moteur :

```powershell
Set-Location 'C:\Dev\UnrealClaude\UnrealClaude\Resources\mcp-bridge'
npm ci --ignore-scripts
npm test
npm run test:coverage
Set-Location 'C:\Dev\UnrealClaude'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File '.\Scripts\Tests\Test-Lot0.ps1'
```

Attendu : **254 passed, 1 skipped**, seuils de couverture respectés, puis
**`PASSED=15; FAILED=0`**. Les traces d'erreur prévues par les tests de réseau
et de journal manquant ne sont pas des échecs de la suite si son code final vaut 0.

Compilation du plugin après installation des prérequis :

```powershell
$UE = 'C:\Program Files\Epic Games\UE_5.7'
$Plugin = 'C:\Dev\UnrealClaude\UnrealClaude\UnrealClaude.uplugin'
$Package = 'C:\UEBuilds\UnrealClaude-lot0-essai1'
& "$UE\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$Plugin" "-Package=$Package" -TargetPlatforms=Win64
```

Cette commande directe n'a pas pu être exécutée sur le moteur 5.7.4 absent.
Pour les essais reproductibles et le rapport structuré, employer le wrapper :

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File '.\Scripts\BuildPlugin.ps1' -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -PackagePath 'C:\UEBuilds\UnrealClaude-lot0-essai2' -ReportRoot 'C:\UEBuilds\Rapports'
```

Attendu après une vraie réussite : `BUILD_STATUS=passed`, un `BUILD_REPORT=...`,
code 0 et les DLL de l'éditeur dans le paquet. Un moteur absent donne
`BUILD_STATUS=prerequisite_missing` et code 2. Le script ne supprime jamais une
ancienne sortie pour la réutiliser. Le contrôle final des DLL ne remplace pas
un essai de chargement du plugin dans l'éditeur.

Pour la référence, utiliser exactement le même moteur et les mêmes outils sur
les sources amont épinglées, avec un paquet et un rapport distincts. Une copie
amont a été conservée dans les artefacts de validation de cette session.

## Vérification dans Unreal après compilation

1. Copier le paquet du plugin dans
   `Tests\Lot0Validation\Plugins\UnrealClaude` du projet de validation fourni.
   Garder le dossier `Plugins` de ce projet neuf et y préparer les dépendances
   du pont (`npm ci --ignore-scripts`) si elles n'ont pas été emballées.
2. Ouvrir `Tests\Lot0Validation\Lot0Validation.uproject` avec **5.7.4**. Vérifier
   que le module se charge et que « Auto-approve script execution » est désactivé.
3. Dans Session Frontend → Automation, lancer `UnrealClaude`. Les nouveaux tests
   sont **`UnrealClaude.Security.PermissionDefaults`** et
   **`UnrealClaude.Diagnostics.CppLog`**. Les résultats réels seront ajoutés ici.
4. Pour le test de refus sans interface, utiliser la commande ci-dessous. Pour
   le dialogue interactif, appeler `execute_script` avec un script simple qui
   afficherait un marqueur, puis cliquer **Deny** : aucun marqueur ne doit être
   exécuté. Une fenêtre et un comportement réellement observés restent requis.

```powershell
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" 'C:\Dev\UnrealClaude\Tests\Lot0Validation\Lot0Validation.uproject' '-ExecCmds=Automation RunTests UnrealClaude' '-TestExit=Automation Test Queue Empty' '-ReportExportPath=C:\UEBuilds\Automation-lot0-essai1' -nullrhi -unattended -nop4 -nosplash -log
```

Commande proposée, **non exécutée**. Vérifier que les tests attendus ont été
découverts et terminés dans le rapport; un code 0 seul ne suffira pas.
Le runner Automation avec contrat de sortie fiable est l'objectif 1.
Les options sont documentées par [Epic pour UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine?application_version=5.7).

Exemple d'extraction hors éditeur :

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File '.\Scripts\Get-CppDiagnostics.ps1' -LogPath 'C:\UEBuilds\Rapports\mon-build\build.log' -OutputPath 'C:\UEBuilds\diagnostics.json'
```

Dans MCP, fournir par exemple à `unreal_get_cpp_diagnostics` :

```json
{"log_text":"C:\\Game\\Actor.cpp(42,7): error C2065: undeclared identifier","max_diagnostics":100}
```

Le parseur PowerShell a été testé. Le même exemple dans l'outil C++ attend
encore la compilation et le chargement du plugin.

## Fichiers complets livrés

Les chemins ci-dessous sont relatifs à la racine du dépôt; `P/` désigne
`UnrealClaude/Source/UnrealClaude/Private/`.

| Groupe | Fichiers |
|---|---|
| Valeurs de permission | `UnrealClaude/Source/UnrealClaude/Public/IClaudeRunner.h`, `P/ClaudeSubsystem.cpp`, `P/ClaudeCodeRunner.cpp`, `P/ClaudePermissionPolicy.h`, `P/ScriptPermissionDialog.cpp` |
| Diagnostic C++ MCP | `P/Verification/CppDiagnosticParser.h`, `.cpp`, `P/MCP/Tools/MCPTool_GetCppDiagnostics.h`, `P/MCP/MCPToolRegistry.cpp` |
| Tests C++ | `P/Tests/ClaudePermissionPolicyTests.cpp`, `P/Tests/CppDiagnosticTests.cpp` |
| Outils de compilation | `Scripts/BuildPlugin.ps1`, `Scripts/CompilerDiagnostics.psm1`, `Scripts/Get-CppDiagnostics.ps1`, `Scripts/Tests/Test-Lot0.ps1` |
| Pont Node, dépôt distinct | `UnrealClaude/Resources/mcp-bridge/lib.js`, `tests/unit/async-execution.test.js`, `tests/unit/async-safety.test.js` et son README |
| Projet de vérification | `Tests/Lot0Validation/Lot0Validation.uproject` |
| Documentation | README racine, `docs/PREREQUIS_5.7.md`, `docs/PLAN_FORK.md`, ce rapport et `PORTAGE_5.8.md`. Le plan complet est désormais suivi en Markdown, à la demande de l'utilisateur. |

## API Unreal employées et niveau de certitude

Aucun en-tête du SDK **5.7.4** n'a été contrôlé localement et aucune compilation
C++ n'a été obtenue. « Présent en amont » signifie lu dans un dépôt ciblant 5.7,
pas une preuve de compilation. Les appels qui restent incertains sont signalés.

| Fonctions utilisées | Certitude de présence en 5.7 / preuve | Contrôle restant |
|---|---|---|
| `FSlateApplication::IsInitialized()` | **Oui, signature documentée 5.7** : `static bool IsInitialized()` | Exécution dans l'éditeur et le mode unattended. |
| `FSlateApplication::Get()`, `AddModalWindow()`, `IsInGameThread()` | **Déjà appelées en amont ciblant 5.7**, flux du dialogue conservé | Compilation et test réel du dialogue. |
| `FApp::IsUnattended()` | **Très probable, non confirmé ici dans le SDK/document 5.7**; documenté historiquement et en 5.8 | Vérifier `Misc/App.h` 5.7.4 et le test de refus. |
| `FRegexPattern(const FString&)`, `FRegexMatcher(const FRegexPattern&, const FString&)`, `FindNext()` | **Déjà utilisés en amont ciblant 5.7** dans `AnimationBlueprintUtils.cpp` | Compiler le nouveau parseur et tester les motifs. |
| `FRegexMatcher::GetCaptureGroup(int32)` | **Très probable, signature 5.7 non confirmée ici**; documentée en 5.8 | Vérifier l'en-tête 5.7.4 et les groupes facultatifs. |
| `FString::ParseIntoArrayLines()`, `TrimStartAndEnd()`, `ToLower()`, `Contains()`; `FMath::Clamp()`, `FCString::Atoi()` | Fonctions Core anciennes, **confiance élevée**, pas de validation locale 5.7.4 | Vérifier les surcharges pendant compilation, puis les résultats. |
| `FJsonObject::SetField()`, `SetArrayField()`, `SetNumberField()`, `SetStringField()`, `SetBoolField()`, `TryGetStringField()`, getters et `RemoveField()` | JSON déjà utilisé dans le plugin; **confiance élevée**, nouvel ensemble non compilé | Compiler et vérifier le schéma JSON des tests. |
| `FJsonValueNull`, `FJsonValueObject`, `MakeShared`, `TArray::Add/Num`, `TSet::Add/Contains`, `GetDefault<T>()` | Types et utilitaires stables attendus; **pas de preuve SDK locale pour les nouveaux appels** | Types, conversions et positions `null`. |
| `IMPLEMENT_SIMPLE_AUTOMATION_TEST`, drapeaux `EditorContext/ProductFilter`, `TestTrue/False/Equal` | **Même mécanisme que les tests amont ciblant 5.7** | Découverte et exécution réelle des deux nouveaux tests. |

Les fonctions internes `FMCPToolResult::Success/Error`, `FMCPToolParameter` et
`ExtractOptionalNumber` proviennent du plugin; elles ne sont pas des API du
moteur. Leurs signatures ont été lues avant utilisation.

Voir [Slate 5.7](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Slate/FSlateApplication?application_version=5.7)
et le [registre de portage](../PORTAGE_5.8.md). Aucune nouvelle API identifiée
comme obsolète n'a été choisie dans les sources consultables. Le compilateur
devra encore relever les avertissements réels de dépréciation.

## Non vérifié et prochaine reprise

- Compilation de référence et compilation finale **5.7.4**, compatibilité des
  signatures C++, chargement du module et tous les tests Automation : prérequis
  encore absents au dernier contrôle.
- CLI et conversation réels, fenêtre d'approbation et nouvel outil MCP C++ :
  pas d'éditeur chargé ni d'authentification utilisateur disponible pour l'essai.
- Carte Intel et RTX : aucun essai de rendu ou de performance à ce lot.
- Portage 5.8.4 : uniquement le plan et le registre; aucune compilation 5.8.
  Des fichiers `Build.version`, RunUAT et UnrealEditor-Cmd 5.8.4 sont maintenant
  présents sur le PC, mais cela ne prouve pas une installation SDK complète.
- Le journal de construction reste la preuve complète : les parseurs couvrent
  des formats connus et ne prétendent pas comprendre tous les messages d'UAT.

La reprise commence par vérifier automatiquement la présence effective du
moteur **5.7.4**, de ses en-têtes et de MSVC, puis compiler les sources amont et
modifiées avec les mêmes outils et des sorties distinctes. Conserver les
rapports, corriger toute erreur et exécuter les tests C++ avant de déclarer le
lot 0 terminé ou de commencer le lot 1. La permission d'utiliser le PC pour
ces contrôles et validations a été donnée par l'utilisateur.
