# Installation et vérification avant les compilations

Référence au 17 novembre 2026. Ces prérequis ont été communiqués avant le code
du lot 0. Le projet continue à cibler **5.7.4**; le portage **5.8.4** viendra
après les autres lots. Installer les deux moteurs côte à côte convient.

**État actuel : prérequis de compilation 5.7.4 installés et utilisés avec succès.**
MSVC annonce 19.44.35230.0, même si son dossier est 14.44.35207; ne pas réinstaller
à cause de ce seul nom de dossier. Visual Studio 17.14.45, SDK Windows22621 et
NetFxSDK4.8 sont en place. GitLFS3.7.1 a passé les tests réels. Node24.22.1 embarqué
est utilisé; l'installation Node système est distincte et n'est pas faite.
La table ci-dessous contient aussi les versions envisagées initialement :
elle ne signifie pas que ces variantes ont été installées. Lire le checkpoint
[PASSATION_CLAUDE.md](../PASSATION_CLAUDE.md) pour l'état courant.

## Versions retenues

| Logiciel | Référence | Vérification attendue |
|---|---|---|
| Unreal Engine Win64 complet | **5.7.4** | Launcher Epic → Unreal Engine → Bibliothèque; version du moteur et `Build.version` ci-dessous. |
| Visual Studio Community 2022 | **17.14.45** au 17 novembre 2026 | Aide → À propos : `17.14.45`. Les mises à jour de maintenance ultérieures de la branche 17.14 sont admises et seront consignées. |
| MSVC v143 x64/x86 | Famille **14.44**, version au moins **14.44.35214** | Le dossier d'outils commence par `14.44`; le compilateur annonce `19.44`. Le numéro complet effectivement utilisé sera conservé. |
| SDK .NET Framework | **4.8**, avec targeting pack | Composants `Microsoft.Net.Component.4.8.SDK` et `Microsoft.Net.Component.4.8.TargetingPack`; requis par SwarmInterface lors du vrai BuildPlugin. |
| Windows 11 SDK | **10.0.22621.0** | Composant individuel dans Visual Studio Installer et présence du dossier Include. |
| Git pour Windows | **2.55.0.windows.5** déjà présent | `git --version`. Une version Git récente convient; le plugin n'exige pas ce correctif particulier. |
| Git LFS | **3.8.1** retenu | `git lfs version`. La machine annonce actuellement 3.7.1. LFS préparera la gestion des assets; les sources C++ du lot 0 n'en dépendent pas. |
| Node.js x64 et npm | **24.22.3 LTS**, npm fourni avec cet installateur | `node --version` puis `npm --version`. L'installation utilisateur reste à faire; les tests de Codex ont utilisé son Node 24.22.1 embarqué. |
| PowerShell | Windows PowerShell **5.1** suffit; PowerShell **7** également testé | `$PSVersionTable.PSVersion`. Aucun changement de politique global n'est nécessaire. |

La révision exacte Visual Studio **17.14.45** a été confirmée dans
[l'historique Microsoft](https://learn.microsoft.com/en-us/visualstudio/releases/2022/release-history)
après la première liste qui indiquait seulement la branche 17.14.
UE 5.7.4 est confirmé dans [l'annonce Epic](https://forums.unrealengine.com/t/5-7-4-hotfix-released/2705041).

## Étapes simples dans les installateurs

1. Dans le Launcher Epic, installer **Unreal Engine 5.7.4**, plateforme Windows.
   Relever le dossier d'installation. Si la branche 5.7 n'est pas proposée,
   la validation 5.7 reste en attente; on conservera sa cible.
2. Installer **Visual Studio Community 2022**, branche 17.14. Dans Visual Studio
   Installer → Modifier, cocher **Développement Desktop en C++** et
   **Développement de jeux en C++**.
3. Dans les composants individuels, vérifier **MSVC v143 x64/x86 14.44** et
   **Windows 11 SDK 10.0.22621.0**. Ajouter les outils de profilage C++ et
   AddressSanitizer. Ajouter aussi **SDK .NET Framework 4.8 et targeting pack 4.8** : le vrai BuildPlugin a révélé cette dépendance de SwarmInterface. Les outils Visual Studio pour Unreal, le débogueur
   Blueprint et Unreal Engine Test Adapter sont utiles dans l'IDE; la
   compilation en ligne de commande ne dépend pas de cet adaptateur de tests.
4. Installer Node.js x64 LTS avec npm et actualiser Git LFS. Ouvrir un nouveau
   terminal après installation pour actualiser les chemins des programmes.

Voir les consignes [Epic pour UE 5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine?application_version=5.7),
[Microsoft pour les outils Unreal](https://learn.microsoft.com/en-us/visualstudio/gamedev/unreal/get-started/vs-tools-unreal-install),
[Node.js](https://nodejs.org/en/download/) et [Git LFS](https://git-lfs.com/).
Le moteur installé fournit l'environnement .NET de ses outils de construction;
aucun SDK .NET système n'a été détecté lors du contrôle initial.

## Commandes de contrôle

Dans PowerShell, adapter seulement le chemin du moteur s'il diffère :

```powershell
$UE = 'C:\Program Files\Epic Games\UE_5.7'
Get-Content -LiteralPath "$UE\Engine\Build\Build.version"
Test-Path -LiteralPath "$UE\Engine\Build\BatchFiles\RunUAT.bat"
Test-Path -LiteralPath "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
```

Attendu : `MajorVersion: 5`, `MinorVersion: 7`, `PatchVersion: 4`, puis deux
`True`. Ce contrôle lit les fichiers; il ne lance pas le moteur.

```powershell
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
& $vswhere -latest -products '*' -version '[17.14,17.15)' -property installationVersion
$VS = & $vswhere -latest -products '*' -version '[17.14,17.15)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
Get-ChildItem -LiteralPath "$VS\VC\Tools\MSVC" -Directory
Test-Path -LiteralPath 'C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0'
```

Attendu : une version de construction Visual Studio `17.14...`, un dossier
MSVC `14.44...`, puis `True`. L'absence de résultat de vswhere impose de
vérifier les composants dans l'installateur. Dans **Developer PowerShell for
VS 2022**, `cl /Bv` affiche le détail du compilateur; son absence de fichier
source peut provoquer un code de sortie non nul même si la version s'affiche.

```powershell
git --version
git lfs version
node --version
npm --version
$PSVersionTable.PSVersion
```

Attendu : Git présent, LFS 3.8.1, Node v24.22.3, un numéro de npm et PowerShell
5.1 ou 7. Les numéros réellement installés priment dans les rapports futurs.

Claude Code est nécessaire pour essayer le panneau de conversation, pas pour
compiler le plugin ni tester le pont avec ses doublures. Vérifier
`claude --version`; l'authentification sera faite par l'utilisateur sans
lecture ni copie de ses identifiants. Ce lot n'installe ni n'authentifie Claude.

## Contrôle initial de cette machine

- Launcher Epic présent; son manifeste ne déclarait aucune installation Unreal.
- Visual Studio et `vswhere.exe` absents à leur emplacement habituel.
- L'utilisateur a confirmé que le moteur et Visual Studio n'étaient pas encore installés.
- Git 2.55.0.windows.5 et LFS 3.7.1 présents.
- Node 24.22.1 disponible dans l'environnement Codex; npm absent du PATH.
- Aucun logiciel système installé ou actualisé par le lot 0. Les dépendances
  verrouillées du pont ont été préparées localement, sans scripts d'installation.

Les installations seront contrôlées à nouveau avant chaque validation de moteur;
l'annonce de leur installation ne sera pas assimilée à une compilation réussie.

## Installation effective pendant cette reprise

Visual Studio Community **17.14.45**, MSVC dans le dossier **14.44.35207** avec
`cl.exe` **19.44.35230.0**, SDK Windows **10.0.22621.0** : contrôlés présents.
Le dossier de famille MSVC et la révision du compilateur ne portent pas forcément
le même numéro. Le SDK .NET Framework **4.8** et son targeting pack ont été ajoutés
après un échec réel UBT code 8 signalant NetFxSDK absent. Le SDK 4.8 est désormais
présent; la compilation de référence est relancée. Aucun redémarrage n'est demandé.

Le fichier `UnrealClaude.vsconfig` du dépôt contient la sélection complète actualisée.
La procédure et les identifiants de composants sont documentés par
[Microsoft](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022).
Les preuves d'installation sont dans prerequis-installation/installed-components.json
du dossier d'artefacts de la session. Les remarques « aucun logiciel installé »
plus haut décrivent uniquement le contrôle et la livraison initiaux.
