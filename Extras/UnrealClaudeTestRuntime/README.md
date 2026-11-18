# Compagnon GameTest optionnel — vérifié sous UE 5.7.4

Ce plugin est séparé du plugin d'éditeur de Natali Caggiano, dont la licence MIT
reste applicable. Il ne lance aucun serveur MCP et n'exécute aucun script.
Copier ce dossier dans `MonJeu/Plugins/UnrealClaudeTestRuntime`, l'activer dans le
`.uproject`, puis ajouter `UnrealClaudeTestRuntime` aux dépendances du module de jeu.
Il reste inactif sans `-GameTest` et dans une configuration Shipping.

Le jeu enregistre ses scénarios C++ au démarrage de son module, avec
`FGameTestRegistry::Register("Sauvegarde", Factory)`. La factory renvoie un
`TUniquePtr<IGameTestScenario>`. Le scénario reçoit le monde, la graine, un
`FRandomStream` initialisé et `SimSpeed`. Il renvoie `Running`, `Passed` ou `Failed`
depuis `Tick`. Il retire ses factories lors de l'arrêt du module.

Le scénario doit adapter sa propre simulation à `SimSpeed` : le compagnon ne
prétend pas accélérer toute simulation par une dilatation du temps globale.
Une graine fixe ne rend pas à elle seule un jeu entier déterministe.

```powershell
.\Scripts\RunGameTest.ps1 -Executable 'D:\Paquet\Windows\MonJeu.exe' `
  -Map /Game/Maps/Reference -Scenario Sauvegarde -Seed 7031 -SimSpeed 8
```

Pour un éditeur en mode jeu, fournir `UnrealEditor-Cmd.exe` et `-ProjectPath`.
Le monde doit commencer à jouer; ouvrir simplement l'éditeur ne suffit pas.
Le rapport JSON et le code du processus doivent tous deux indiquer la réussite.
Une ligne `[test] Sauvegarde : true/false` est imprimée. Le délai utilise le temps
réel, inclut le démarrage du monde et provoque un échec si le scénario ne termine pas.
Le rapport ne remplace jamais un fichier existant. Codes : 0 réussite,
1 échec métier, 2 configuration/scénario absent, 124 délai. Le wrapper refuse aussi
un rapport absent ou incohérent (code 3).

Le délai du jeu (`-GameTimeoutSeconds` du runner, automatique par défaut) est plus
court que celui du runner, pour que le jeu signale lui-même 124. Un code non nul
termine le processus de force après l'écriture du rapport : sous Windows, Unreal
5.7.4 ignore le code d'une sortie normale.

Mesuré sous UE 5.7.4 (Development, sans rendu) : les 7 cas de la fixture donnent
les codes attendus dans le jeu empaqueté et dans l'éditeur `-game`. Détails et
preuves : `docs/LOT8_RESULTATS.md`. Test C++ : `UnrealClaude.Runtime.RegistryAndSeed`.

## Mesure de performance dans le jeu empaqueté (lot 15)

Avec `-GameBench=<secondes par passage>`, le compagnon mesure le jeu lui-même, sans
éditeur : il attend que la carte joue, préchauffe, mesure plusieurs passages, écrit un
rapport JSON (mêmes champs que l'outil MCP `benchmark_scene`) puis quitte.
Codes : 0 mesure faite, 1 mesure échouée, 2 arguments invalides, 124 délai.
Inactif en Shipping (les compteurs du moteur y sont absents).

```powershell
.\Scripts\RunGameBench.ps1 -Executable 'D:\Paquet\Windows\MonJeu.exe' -Map /Game/Maps/MaCarte `
  -Seconds 10 -Runs 3 -Width 1920 -Height 1080 -Quality haut
```

Options du jeu : `-GameBenchWarmup=`, `-GameBenchRuns=`, `-GameBenchReport=`,
`-GameBenchQuality=bas|moyen|haut|epique|cinematique` (relue après réglage, puis
rétablie avant de quitter), `-GameBenchPath=<fichier {"points":[{position,target},...]}>`
(caméra qui suit le trajet), `-GameBenchStatUnit`, `-GameBenchTimeout=`. Taille et
fenêtre : options du moteur `-ResX= -ResY= -windowed/-fullscreen`.
Le module partage `Private/UCPerfCore.h` avec le plugin d'éditeur (copie identique,
contrôlée par `Scripts/Tests/Check-PerfCoreSync.ps1`). Détails : `docs/LOT15_RESULTATS.md`.
