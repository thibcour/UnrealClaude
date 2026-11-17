# Lot 3 — Édition Blueprint vérifiée

État du 17 novembre 2026 : corrections compilées et régressions réussies en
Unreal 5.7.4. La suite complète actuelle passe : **292 tests, 0 échec**.
Rapport : `lot0-validation/ue57-suite-after-blueprints/automation-20261117T195910-e8b77ba3/automation-result.json`.

| Défaut | Correction et preuve réelle |
|---|---|
| Une connexion contournait les conversions et remplacements du schéma | TryCreateConnection; test SchemaConnectionReplacement réussi. |
| Une valeur de chaîne vide était refusée | Présence/type séparés de la valeur; EmptyAndReadonlyDefaults réussi. |
| Une valeur invalide pouvait être annoncée acceptée | Validation K2 avant le setter void; lecture seule et broches orphelines refusées. |
| Un lot de nœuds mal formé commençait à modifier le graphe | Prévalidation des formes, valeurs, positions et indices; BatchPrevalidation réussi. |
| Une connexion ratée laissait des nœuds ajoutés | Transaction isolée, annulation du seul contexte possédé, comparaison de la source avant/après; FailedBatchRestoresSource réussi. |
| Une compilation ratée pouvait laisser le Blueprint cassé | Même protection, puis recompilation et contrôle de la restauration; FailedCompileRestoresSource réussi avec une fonction manquante reliée à BeginPlay. |
| Une annulation risquait de toucher l'action de l'utilisateur | Refus pendant une transaction déjà ouverte et vérification du contexte d'annulation; ForeignTransactionPreserved réussi. |
| Les erreurs perdaient leurs détails dans le pont | Préservation du JSON d'erreur, y compris rollback et partial_modification; sept vérifications Blueprint par MCP réussies, dont une connexion ratée avec texte sauvegardé inchangé. |

Preuve MCP : `lot0-validation/mcp-blueprint-rollback-57/mcp-editor-44a3a16c0ae64297a36a1b6de7efd5c8/mcp-tests.json`.
L'essai initial du test de compilation ratée a montré qu'Unreal élimine un appel
invalide non connecté; la fixture a été corrigée pour produire une vraie erreur.
L'ancien échec est conservé, sans être présenté comme un défaut du plugin.

## Retour arrière et limites

Les opérations sur un Blueprint existant restent compatibles en noms et
paramètres. L'ordre de validation des arguments est conservé. Les objets source
sont enregistrés dans une transaction; une erreur reste une erreur, même après
restauration. Le résultat expose rollback et partial_modification. Si la source
ne peut être restaurée et vérifiée, l'outil le dit; il ne promet pas une réussite.
Aucune sauvegarde binaire implicite et aucune annulation de transaction étrangère.

Cette protection vise les opérations de blueprint_modify. La création d'un
nouvel asset, les éditions d'Animation Blueprint par leurs outils spécialisés et
les effets externes d'un script ne sont pas un mécanisme universel de transaction.
Le tampon d'annulation conserve le coût mémoire normal des opérations réussies;
la limite du cliché contrôlé est de 16 MiB. Les autres types de graphes et les
Blueprints très complexes demandent leurs propres fixtures de régression.

## Fichiers et commandes

- Private/Verification/BlueprintEditGuard.*, BlueprintBatchValidation.h.
- Private/BlueprintGraphEditor.cpp, MCP/Tools/MCPTool_BlueprintModify.cpp,
  MCP/MCPBlueprintLoadContext.h et Tests/BlueprintEditingTests.cpp.
- Pont Node : conservation des erreurs structurées; harness Scripts/Tests/McpBlueprintChecks.mjs.

Les chemins Private sont sous UnrealClaude/Source/UnrealClaude.

```powershell
.\Scripts\BuildPlugin.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -PackagePath 'C:\UEBuilds\Plugin-neuf' -ReportRoot 'C:\UEBuilds\Rapports'
.\Scripts\RunAutomation.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -ProjectPath 'C:\Users\thiba\Game\UCValidation\UE57-00046735\UCVerificationGame.uproject' -TestPrefix 'UnrealClaude.Blueprint' -ReportRoot 'C:\UEBuilds\Tests'
```

Attendu : code 0, AUTOMATION_STATUS=passed, six régressions Blueprint présentes.
La compilation incrémentale du projet de validation a réussi. Le BuildPlugin
final sera refait après les autres lots depuis les sources finales.

## Texte court pour le README

Les modifications Blueprint utilisent le schéma Unreal et refusent les valeurs
invalides. Une opération ratée restaure et contrôle sa source dans une transaction
possédée par le plugin, sans annuler celle de l'utilisateur. Les erreurs gardent
leurs détails jusqu'au MCP. Six régressions dédiées et la suite complète de 292
tests passent sous UE 5.7.4; les graphes spécialisés restent à tester séparément.