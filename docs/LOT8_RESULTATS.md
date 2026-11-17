# Lot 8 : GameTest

État au 17 novembre 2026 : **codes de sortie réels mesurés sous UE 5.7.4, 7 cas sur 7
conformes dans le jeu empaqueté et 7 sur 7 dans l'éditeur en mode `-game`**, après
correction de deux défauts révélés par ces mesures.

## Principe

Le compagnon optionnel `Extras/UnrealClaudeTestRuntime` est séparé du plugin
d'éditeur et ne contient pas de serveur MCP. Il est inactif sans `-GameTest` et en
Shipping. Le jeu enregistre ses propres scénarios; le compagnon les exécute, écrit un
rapport JSON neuf, affiche `[test] nom : true/false` et termine le processus avec un
code : 0 réussite, 1 échec du scénario, 2 configuration ou scénario inconnu,
124 délai dépassé. `Scripts/RunGameTest.ps1` lance le jeu (ou `UnrealEditor-Cmd`
avec `-ProjectPath` en mode `-game`) et n'accepte un succès que si le code du
processus **et** le rapport du jeu (scénario, graine, résultat) concordent.

## Défauts trouvés par les essais réels, puis corrigés

Premier passage dans le paquet (`lot0-validation/lot8-package57/summary-20261117T210350.json`) :

1. **Fail et scénario inconnu sortaient avec le code 0** alors que le rapport du jeu
   indiquait 1 et 2. Cause, lue dans les sources du moteur 5.7.4
   (`WindowsPlatformMisc.cpp`) : sous Windows, `RequestExitWithStatus(false, code)`
   ignore le code; seule la sortie forcée le transmet, comme le fait le mode Quit
   d'Automation du moteur. Correction (`GameTestSubsystem.cpp`) : une réussite garde
   l'arrêt normal; un code non nul force la sortie **après** l'écriture du rapport
   (le journal est vidé par le moteur avant la sortie). Le runner n'avait accordé
   aucun faux succès : il lisait déjà le rapport.
2. **Le délai interne du jeu ne se déclenchait jamais** : le runner donnait au jeu
   son propre délai moins 1 s, mais le délai du jeu ne démarre qu'après le lancement
   du moteur. Le runner tuait donc le jeu le premier. Correction (`RunGameTest.ps1`) :
   nouveau paramètre optionnel `-GameTimeoutSeconds`; par défaut, une marge d'un quart
   du délai total (entre 1 et 30 s). Pour 60 s, le jeu reçoit 45 s.

Les 9 tests hors moteur du runner passent toujours sous PowerShell 5.1 et 7
(`gametest-v2-ps51.log`, `gametest-v2-ps7.log`).

## Mesures réelles après correction

Paquet Development reconstruit (`C:\Users\thiba\Game\UnrealClaudeBuilds\jeu57-v2`,
`game57/game-build-20261117T210632-842ba932`, code 0). Carte `/Game/Maps/Reference`,
graine 7031, délai runner 60 s, sans rendu. Pilote : `lot0-validation/Run-Lot8-matrix.ps1`.

| Scénario | Attendu | Paquet | Éditeur -game | Détail du jeu |
|---|---|---|---|---|
| Fixture.Pass | 0 | 0 | 0 | réussite attendue |
| Fixture.Fail | 1 | 1 | 1 | échec attendu |
| Fixture.Seed | 0 | 0 | 0 | seed=7031 value=583945 (identique dans les deux) |
| Fixture.Speed (SimSpeed 4) | 0 | 0 | 0 | progression 16 atteinte |
| Fixture.SaveRoundtrip | 0 | 0 | 0 | sérialisation en mémoire, aucun fichier joueur |
| Fixture.Unknown | 2 | 2 | 2 | scénario non enregistré par le jeu |
| Fixture.Timeout | 124 | 124 (47,5 s) | 124 (51 s) | délai déclaré par le jeu, pas par le runner |

Dans chaque cas, le code du processus, le code du rapport du jeu et le code du runner
sont identiques; aucun processus n'a dû être tué. Durées : environ 3 à 4 s par cas
dans le paquet, 6 à 7 s dans l'éditeur.

Preuves : `lot0-validation/lot8-package57-v2/summary-20261117T210905.json` et
`lot0-validation/lot8-editor57-v2/summary-20261117T211045.json` (chaque ligne pointe
vers son `result.json`, `runtime.json` et `game.log`).

## Limites

- La reproductibilité de la fixture ne prouve pas le déterminisme d'un autre jeu.
- `SimSpeed` est consommé par le scénario du jeu; aucune accélération globale.
- Sur un code d'échec, l'arrêt est forcé : les destructeurs globaux et la sauvegarde
  de configuration de fin ne s'exécutent pas. Le rapport et le journal sont écrits avant.
- Mesuré sans rendu (`-nullrhi`), en Development; le lancement avec rendu D3D12
  n'a été fait que pour Fixture.Pass (lot 7). Test/Shipping et Intel non testés
  (Shipping désactive volontairement le compagnon).
- Le test C++ `UnrealClaude.Runtime.RegistryAndSeed` reste celui de la dernière suite.
- À rejouer lors du portage 5.8.4.
