# Lot 7 : construction du jeu

État au 17 novembre 2026 : **première vraie construction réussie sous UE 5.7.4**
(compilation, cuisson, paquet Windows) et **lancement réel du paquet réussi**, avec et
sans rendu GPU, sur la fixture UCVerificationGame.

## Ce que fait le script

`Scripts/BuildGame.ps1` appelle RunUAT BuildCookRun pour Windows : compilation,
cuisson des cartes explicitement fournies, staging, pak/IoStore et archivage.
Il exige un dossier de sortie neuf hors sources/moteur, capture le journal et les
diagnostics C++, borne le temps et ne termine que son propre arbre de processus.
Un code zéro ne suffit pas : un lanceur non vide, des `.utoc` et `.ucas` non vides
sont exigés. Aucun ancien paquet n'est supprimé. Le script n'a pas été modifié :
il a fonctionné tel quel au premier essai réel.

## Construction réelle

Commande (depuis le fork) :

```powershell
.\Scripts\BuildGame.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' `
 -ProjectPath 'C:\Users\thiba\Game\UCValidation\UE57-00046735\UCVerificationGame.uproject' `
 -Maps '/Game/Maps/Reference' -ArchivePath 'C:\Users\thiba\Game\UnrealClaudeBuilds\jeu57-neuf' `
 -Configuration Development -ReportRoot "<PREUVES>\game57"
```

Résultat : `status passed`, code 0, **106 secondes**. Cuisson : « Success - 0 error(s),
3 warning(s) », puis `BUILD SUCCESSFUL`. Aucune erreur de compilateur relevée.
Les 4 avertissements remontés par le parseur sont des messages d'information de
l'éditeur pendant la cuisson (bannière de build UnrealClaude, CLI Claude absent),
pas des défauts du paquet.

Preuve : `lot0-validation/game57/game-build-20261117T205804-967cf383/`
(`build-result.json`, `build.log`).

Fichiers produits et contrôlés (dossier `jeu57-neuf\Windows`) :

| Fichier | Taille |
|---|---|
| `UCVerificationGame.exe` (lanceur) | 164 864 o |
| `UCVerificationGame\Binaries\Win64\UCVerificationGame.exe` (jeu) | 291 Mo |
| `Content\Paks\UCVerificationGame-Windows.pak` / `.utoc` / `.ucas` | 10,2 Mo / 113 Ko / 124 Mo |
| `Content\Paks\global.utoc` / `global.ucas` | 686 o / 2,6 Mo |

Le jeu est une cible `Game` (pas l'éditeur). Le compagnon `UnrealClaudeTestRuntime`
est inclus. Du plugin éditeur UnrealClaude, seul le descripteur `.uplugin` est copié :
son module est de type Editor et n'est pas compilé dans le jeu (pas de serveur MCP
dans le paquet). Le `.pdb` de débogage est présent car la configuration est
Development.

## Lancement réel du paquet

Avec `Scripts/RunGameTest.ps1`, exécutable du jeu dans `Binaries\Win64`, carte
`/Game/Maps/Reference`, scénario `Fixture.Pass`, graine 7031 :

| Essai | Résultat | Preuve (`lot0-validation/scenarios-package57/`) |
|---|---|---|
| Sans rendu (`-nullrhi`) | code 0, carte cuite chargée, rapport du jeu « passed », ~4,9 s | `game-test-3a02ac0649244935be1c74d1b3492a1d` |
| Rendu réel D3D12 (RTX 4060) | code 0, rapport « passed » | `game-test-c2326c7eebcd4f219b47da8c55b6b4e1` |

Le runner exige un rapport du jeu frais, avec le bon scénario et la bonne graine :
un simple code de sortie 0 ne suffit pas.

Note : le lot 8 a ensuite corrigé le compagnon GameTest et produit un nouveau paquet,
`jeu57-v2` (même commande, code 0, `game57/game-build-20261117T210632-842ba932`).
`jeu57-neuf` est conservé comme preuve de la première construction.

## Reste à vérifier

- Configurations `Test` et `Shipping` (seule `Development` a été construite).
- Lancement via le petit lanceur à la racine (seul l'exécutable du jeu a été lancé).
- Matériel Intel intégré, et machine sans les outils de développement.
- Les autres codes de scénario dans le paquet (Fail, Seed, Speed, Timeout,
  SaveRoundtrip, inconnu) relèvent du lot 8.
- Reprendre la construction lors du portage 5.8.4.
