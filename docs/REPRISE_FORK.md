# Reprise du fork UnrealClaude

**Point de reprise complet : [PASSATION_CLAUDE.md](../PASSATION_CLAUDE.md).**
Ce document à la racine reprend les autorisations, chemins exacts, outils,
implémentations, résultats, preuves, limites et commandes pour poursuivre avec Claude.
Il remplace les anciens checkpoints chronologiques de ce fichier.

Au 17 novembre 2026 :

- BuildPlugin amont et fork réussis sous5.7.4; prérequis installés.
- Dernière suite Unreal complète :292 réussis, aucun échec. La relecture unsaved
  et l'adaptateur RHI ont ensuite compilé et passé leurs suites MCP ciblées;
  la suite complète n'a pas encore été rejouée après ces deux ajouts.
- Dernières suites MCP : PIE13, Blueprint8, captures5, benchmark7, toutes réussies.
- Node259 réussis/1ignoré; PowerShell72 sous5.1 et72 sous7; Python11 hors moteur.
- 184 fichiers Source du plugin identiques à la copie compilée de validation,
  comparaison SHA256 dans lot0-validation/checkpoint-sources-20261117.json.
- Aucun éditeur de test ni serveurMCP port3000 actif lors du contrôle de passation.
- Aucun build/test5.8 exécuté; aucun vrai paquet ou importGLB/FBX encore validé.

**Suite : lot6, exports génériques d'assets/niveaux parMCP**, puis construction,
scénarios du jeu, imports, diagnostics et compléments de mesure. Le registre
PORTAGE_5.8.md suit les API; le portage5.8.4 reste le dernier lot.

Attention au fichier texte de Reference.umap : son empreinte est périmée après
l'ajout du PlayerStart de référence. Régénérer export_all et le manifeste avant
un nouveau contrôleGit. La preuve LFS antérieure est une copie figée distincte.

Les sources sont non commitées et beaucoup de nouveaux fichiers sont non suivis;
le pont est lui-même un sous-module modifié. Sauvegarder le dossier complet
utile, pas seulement git diff. L'ancien ZIP du lot0 est périmé.
