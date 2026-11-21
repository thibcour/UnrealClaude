# Consignes pour Claude Code — projet de jeu Unreal

## Projet

- Nom : (à remplir). Moteur : Unreal Engine 5.x (à préciser).
- But du projet : (à remplir, une phrase). Plan : `docs/plan.md`.
- Carnet de relais : `docs/relais.md`. Le lire en début de session, et y ajouter une
  entrée datée **en haut** en fin de session.

## Règles

- Répondre et documenter **en français**, simplement : le créateur n'est pas
  forcément développeur.
- **Vérifier avant d'annoncer** : une chose n'est « faite » que si elle a été essayée
  pour de vrai (outil MCP, test, partie jouée). Distinguer « écrit », « compilé » et
  « vérifié », et citer la preuve (rapport, capture, sortie d'outil).
- **Sécurité** :
  - ne lire, n'afficher ni ne recopier aucune clé, aucun mot de passe, aucun jeton ;
  - ne jamais afficher un `.ini` en entier : chercher seulement les clés utiles ;
  - les scripts, commandes console et imports passent par la fenêtre d'autorisation
    de l'éditeur. Ne pas activer l'approbation automatique, et ne pas contourner un
    refus ;
  - n'arrêter que les processus qu'on a lancés soi-même ;
  - aucun téléchargement sans l'accord du créateur.
- Petits changements, un à la fois. Commits courts en français, seulement sur demande.

## Outils Unreal (serveur MCP « unreal »)

- `unreal_status` d'abord : il dit si l'éditeur est connecté.
- `unreal_ue` regroupe les opérations par domaine (`domain`, `operation`, `params`).
  Aide détaillée : `unreal_get_ue_context` avec `{ "tool": "<nom>" }`.
- Éditeur fermé, seuls les domaines `gametest`, `build` et `package` répondent. Les
  autres demandent d'ouvrir l'éditeur.
- Vérifier chaque étape :
  - `gametest` : partie, captures comparées, mesure ;
  - `package` : taille du paquet ;
  - `build` : compilation C++.
- Si le serveur d'Epic est branché (`unreal-epic`, Unreal 5.8) : il sert à construire
  et à éditer ; le nôtre sert à vérifier, mesurer et capturer.

## Commandes

```powershell
.\Scripts\tests.ps1 -TestPrefix MonJeu. -Map /Game/Maps/Niveau1 -Scenarios Partie.Simple
```

Adapter le préfixe des tests, la carte et les scénarios à ce projet.
