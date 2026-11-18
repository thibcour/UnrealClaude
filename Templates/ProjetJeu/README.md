# Modèle de projet de jeu Unreal + Claude Code

Ce dossier contient ce qu'il faut ajouter à un projet Unreal pour que Claude Code
travaille proprement dessus, session après session.

| Fichier | Rôle |
|---|---|
| `CLAUDE.md` | Consignes lues par Claude Code à chaque session : français, sécurité, vérifier avant d'annoncer, outils Unreal, commandes. |
| `docs/relais.md` | Carnet de relais : chaque session ajoute une entrée datée **en haut**. |
| `docs/plan.md` | Squelette du plan du jeu (objectifs et preuve attendue pour chacun). |
| `Scripts/tests.ps1` | Vérifie dans l'ordre compilation C++, tests Automation, scénarios GameTest ; verdict unique **RÉUSSI** ou **ÉCHEC**. |

## Démarrer un nouveau projet

1. **Créer le projet** dans Unreal (Epic Games Launcher → Unreal Engine 5.7 ou 5.8 →
   Jeux → modèle de votre choix). Pour avoir des tests C++ et des scénarios GameTest,
   choisir un projet **C++** ; un projet Blueprint fonctionne aussi (la compilation est
   alors « sautée »). Fermer l'éditeur.
2. **Installer Node.js LTS** si ce n'est pas fait : https://nodejs.org.
3. **Installer le plugin** depuis le dépôt UnrealClaude (PowerShell) :
   ```powershell
   .\Scripts\Install-IntoProject.ps1 -Project 'D:\Jeux\MonJeu\MonJeu.uproject' -Engine 5.7
   ```
4. **Copier ce modèle** dans le projet : `CLAUDE.md`, le dossier `docs` et le dossier
   `Scripts` vont à la racine du projet (à côté de `MonJeu.uproject`).
5. **Vérifier** :
   ```powershell
   .\Scripts\Doctor.ps1 -Project 'D:\Jeux\MonJeu\MonJeu.uproject'
   ```
   Tout doit être « OK » (le message final est « Tout est prêt. »).
6. **Travailler** : ouvrir le projet dans Unreal, puis dans un terminal à la racine du
   projet lancer `claude`. Approuver une fois le serveur « unreal » proposé.
7. **Tester** à tout moment, depuis la racine du projet :
   ```powershell
   .\Scripts\tests.ps1 -TestPrefix MonJeu. -Map /Game/Maps/Niveau1 -Scenarios Partie.Simple
   ```

## Scénarios GameTest (facultatif)

Pour jouer des scénarios automatiques dans le jeu, copier aussi le compagnon
`Extras/UnrealClaudeTestRuntime` du dépôt dans `MonJeu/Plugins/`, l'ajouter aux
dépendances du module de jeu et enregistrer vos scénarios (voir le README du compagnon).
Il ne fait rien sans l'option `-GameTest` et il est désactivé en Shipping.

## Bon à savoir

- `tests.ps1` ne déclare jamais « RÉUSSI » si aucun test n'a été trouvé.
- Il n'arrête que les processus qu'il a lancés, et range ses rapports dans
  `Saved/Tests/<date>/`.
- Adapter les sections « Projet » et « Commandes » de `CLAUDE.md` à votre jeu.
