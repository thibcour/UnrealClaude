# Lot 1 préparation et résultats observés

État du 17 novembre 2026 : **compilation 5.7.4 réussie et dix vérifications
d'intégration réelles réussies, puis treize avec les cas négatifs, par le pont MCP**. Les preuves finales sont dans
`lot0-validation/mcp-editor-real-57/mcp-editor-4e097a990fc6465bb1faf93eff20de3f/`
du dossier d'artefacts de la session (`mcp-tests.json`, `result.json`, journaux).
L'échec volontaire, le délai et l'annulation ont aussi été réellement vérifiés.

## Nouveaux outils MCP

- `unreal_play_session` : opérations `start`, `stop`, `wait`, `status`. Une
  opération retourne immédiatement un `request_id`; interroger son statut
  jusqu'à `completed=true`. `passed` reste `null` pendant l'attente. Les secondes
  peuvent être réelles ou simulées. Les frames sont des ticks de simulation
  à delta positif, pas des images présentées par le GPU. La fin ou le changement
  du monde fait échouer une attente. Historique borné à 32 demandes.
- `unreal_automation_run` : `start`, `status`, `cancel`. Découverte des tests,
  sélection par préfixe littéral, tests attendus explicites, délai réel, détail
  par test et cluster. Aucun test, un résultat incomplet, ignoré ou échoué ne
  passe silencieusement. La sélection et le nombre de passes sont restaurés;
  les demandes Automation et les transitions PIE sont coordonnées. Le contrôleur
  Automation est global à l'éditeur; son usage manuel concurrent doit encore
  être vérifié. Historique mémoire borné à 8 exécutions, rapports dans Saved.
- `unreal_read_log` : entrées structurées avec `session_id` et `next_cursor`.
  Buffer borné à 4096 entrées, messages de 8192 caractères maximum, perte et
  troncature explicites. Un curseur d'une autre session est refusé. L'ancien
  `get_output_log` reste disponible et inchangé.

Ces noms sont découverts et appelés par le vrai pont Node/MCP dans le projet
jetable UCVerificationGame. La découverte a révélé un routage manquant, corrigé
sans changer les noms existants. Les résultats asynchrones natifs sont maintenant
déballés et leurs erreurs structurées conservées, y compris sous HTTP 400.
Un filtre Automation vide doit être installé pour découvrir le catalogue : le
filtre de la fenêtre Automation est réinitialisé pour cette exécution. La
sélection et le nombre de passes sont restaurés lorsque le service en est
toujours propriétaire; la restauration du filtre de la fenêtre n'est pas revendiquée.

## Runner en ligne de commande

`Scripts/RunAutomation.ps1` appelle `UnrealEditor-Cmd` avec `Automation RunTests`,
`TestExit`, un dossier de rapport neuf et, par défaut, `-nullrhi`. Le paramètre
`-WithRendering` permet les tests qui ont besoin du rendu. Le script vérifie :

- le moteur 5.7.4, le projet et un préfixe sans injection de commande console;
- le code réel du processus et son délai; seul son arbre de processus est arrêté;
- la présence et la fraîcheur de `index.json`;
- les résultats individuels, les erreurs contradictoires, les doublons, les
  états inconnus et les tests attendus manquants.

Une demande acceptée ne vaut pas un test réussi. Codes : 0 réussite, 1 tests
échoués/incomplets, 2 prérequis ou arguments, 3 rapport invalide, 124 délai;
un code de processus non nul est conservé.

Exemple à exécuter après compilation du plugin et installation dans le projet
de validation :

```powershell
& '.\Scripts\RunAutomation.ps1' -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -ProjectPath 'C:\Dev\UnrealClaude\Tests\Lot0Validation\Lot0Validation.uproject' -TestPrefix 'UnrealClaude' -ExpectedTests @('UnrealClaude.Security.PermissionDefaults','UnrealClaude.Diagnostics.CppLog') -ReportRoot 'C:\UEBuilds\Automation'
```

Attendu : `AUTOMATION_STATUS=passed`, chemin du rapport JSON et code 0. Cette
commande est un exemple à adapter. Le runner a réellement exécuté les deux
tests de diagnostics, puis une suite de 288 tests avec rendu hors écran (287
réussis et un défaut amont reproduit, corrigé depuis; revalidation complète prévue).

## Tests exécutés et limites

Le script `Scripts/Tests/Test-AutomationRunner.ps1` compile un **éditeur C# simulé**
dans un répertoire temporaire et teste l'intégralité du lancement du processus,
ses arguments, ses sorties, son délai et son rapport. Ce n'est pas un moteur UE.

| Suite | Résultat réel |
|---|---|
| Runner, Windows PowerShell 5.1.26100.9818 | **14 réussis, 0 échec**, code 0 |
| Runner, PowerShell 7.6.9 | **14 réussis, 0 échec**, code 0 |
| Test C++ `UnrealClaude.Verification.PlayWaitContract` | Réussi sous Unreal 5.7.4 |
| Tests C++ `LogCursorContract` et `LogConcurrency` | Réussis sous Unreal 5.7.4 |
| Cycle réel démarrer/attendre/arrêter PIE | Réussi via MCP; ticks de simulation et temps réel contrôlés |
| Découverte et résultats Automation via le MCP réel | Deux diagnostics réussis, résultat détaillé; préfixe inexistant refusé |
| Lecture incrémentale du journal de l'éditeur | Session et curseur contrôlés sans répétition |
| Harness `TestMcpEditor.ps1` / `Test-McpEditor.mjs` | **13 réussis, 0 échec**, vrai éditeur et vrai MCP, dont échec volontaire, délai et annulation |
| Pont Node après corrections d'intégration | **259 réussis, 1 ignoré**; rapport `bridge-http400-native.json` |

Les 14 cas hors moteur couvrent réussite, rendu optionnel, test échoué, zéro
test, test attendu absent, état inconnu, erreur malgré l'état Success, doublon,
rapport absent sans réutilisation d'un ancien rapport, rapport ancien, JSON
incorrect, sortie du processus en erreur, injection console et délai maximal.

## Fichiers

- `Scripts/UnrealProcess.psm1`, `AutomationReport.psm1`, `RunAutomation.ps1`,
  `Scripts/Tests/Test-AutomationRunner.ps1`.
- `Private/Verification/PlaySessionService.*`, `AutomationRunService.*`,
  `LogBufferService.*`, `VerificationActivity.h`.
- `Private/MCP/Tools/MCPTool_PlaySession.h`, `MCPTool_AutomationRun.h`,
  `MCPTool_ReadLog.h`; registre et dépendances de modules actualisés.
- `Private/Tests/PlaySessionTests.cpp`, `LogBufferTests.cpp`.

Les chemins Private sont relatifs à `UnrealClaude/Source/UnrealClaude/`.
Les API et vérifications de version sont suivies dans `PORTAGE_5.8.md`.
