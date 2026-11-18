# Progression du fork UnrealClaude

Mise à jour : 17 novembre 2026. Cible **5.7.4**; tous les lots autorisés, puis
portage **5.8.4 en dernier**. Ce tableau remplace les anciens bilans de blocage.
Les journaux des tentatives antérieures sont conservés dans lot0-validation.

| Lot | Résultat réellement vérifié | Reste à faire |
|---|---|---|
| 0 — socle et erreurs C++ | Visual Studio 17.14.45, MSVC 19.44.35230, SDK Windows 22621 et NetFxSDK 4.8 installés. **BuildPlugin amont et fork réussis, code 0**. Deux diagnostics C++/crash réussis dans UE. Sécurité par défaut testée dans UE. Pont : **259 tests réussis, 1 ignoré**; socle PS17 réussis dans chaque version, NetFxSDK inclus. | Refus réel console/script/import par MCP **vérifié** (suite Refusal 4/4, lot 9). BuildPlugin depuis les sources du lot 9 réussi; le refaire depuis les sources finales (sans `__pycache__`). Panneau Claude interactif non validé. |
| 1 — PIE et Automation | **13 contrôles réels MCP réussis** : découverte, état initial, démarrage, ticks simulés, secondes réelles, arrêt, refus hors partie, journal incrémental, 2 résultats Automation, préfixe inexistant, échec volontaire, délai et annulation. Tests C++ de contrat/concurrence réussis. Runner : 14 cas hors moteur dans chacun des deux PowerShell. | Lot validé en 5.7.4; reprise prévue lors du portage 5.8.4. |
| 2 et 10 — Blueprints texte et Git | **8 vérifications MCP réelles réussies**, y compris relecture avant sauvegarde et rollback; trois tests C++ réussis. **19 cas Git hors moteur réussis dans chaque PowerShell**. Deux vrais Blueprints et une vraie carte contrôlés dans un dépôt LFS temporaire, sans commit. Inventaire v2 détectant les nouveaux binaires et cartes sans texte. | Variante contenu de plugin et paquets World Partition à étendre/vérifier si utilisés. Le JSON de la carte de validation a été régénéré par la suite Asset (lot 6) et correspond au binaire actuel; la preuve LFS précédente reste une copie figée valide. |
| 3 — édition Blueprint | Six régressions C++ réussies, dont vrai échec de compilation restauré et transaction utilisateur préservée. Suite MCP Blueprint désormais **8 réussites**, détails de rollback conservés. **Dernière suite globale : 292 réussis, aucun échec**. | Lot validé sur ces cas en 5.7.4; graphes spécialisés hors de la protection générale, limites documentées. |
| 4 — captures | **5 vérifications MCP réussies**, deux vues Full HD et comparaison avant/après contrôlées visuellement; annulation/verrouillage validés. Deux tests C++ réussis, dont nettoyage. | Lot validé sur la scène connue en 5.7.4; matériel Intel et erreurs GPU/disque forcées non vérifiés. |
| 5 — performance | **7 vérifications MCP réussies sur RTX 4060 / D3D12**. CPU/GPU, triangles et appels RHI, données brutes et recalcul des centiles; arrêts/annulations et partie préexistante contrôlés. **Complément fait** : compteur rendu expliqué (sources 5.7.4 + mesure : 3 présentations de fenêtre par image, `stat unit` ne voit que la dernière tranche, 0,0003 ms); nouvelle série `cpu_render_busy_sum_ms` (2,34 ms) et `presents_per_frame`; HUD utilisateur concurrent vérifié (7/7, détecté, non modifié, effet mesuré). | Matériel Intel; trace Insights (workers, thread RHI); comparaison au paquet; reprise 5.8.4. |
| 6 — assets et niveaux texte | **10 vérifications MCP réelles réussies** : carte Reference (cube exact, composant, PlayerStart), propriétés d'un composant chargé, matériau de projet avec expressions, instance de matériau avec paramètres, exports identiques octet par octet, 6 refus sans écriture (dont asset moteur et sous-objet), manifeste et paire carte/JSON régénérés. Périmètre de `export` aligné sur le service commun (contenu physiquement dans le projet). Test C++ des propriétés réussi. | Contenu d'un plugin du projet, `TSet`/`TMap`, World Partition, script de niveau non vide, dossier protégé; rejouer en 5.8.4. Voir LOT6_RESULTATS. |
| 7 — construction du jeu | **Vrai BuildCookRun Development réussi** (code 0, 106 s, cuisson 0 erreur) : exécutable et pak/IoStore contrôlés, plugin éditeur absent du jeu. **Paquet lancé pour de vrai**, sans rendu et en D3D12 : scénario Fixture.Pass, code 0 et rapport du jeu concordants. Runner : 8 cas hors moteur sous chaque PowerShell. | Configurations Test/Shipping, lanceur racine, Intel; reprise en 5.8.4. Voir LOT7_RESULTATS. |
| 8 — GameTest | Compagnon runtime et jeu compilés; test C++ registre/graine réussi. 9 cas hors moteur sous chaque PowerShell. Scénarios du jeu écrits. | **Codes réels mesurés : 7/7 conformes dans le paquet et 7/7 dans l'éditeur -game** (0, 1, 0, 0, 0, 2, 124), après correction de deux défauts révélés par ces essais (code ignoré par une sortie normale sous Windows; délai du jeu jamais atteint). | Rendu D3D12 pour tous les cas, Test, Intel; reprise en 5.8.4. Voir LOT8_RESULTATS. |
| 9 — import | **7 imports réels réussis** (GLB et FBX 100 × 200 × 50 cm exacts, réimport sans doublon, refus sans `replace_existing`, matériau de projet, collisions, échelles ×2 et ×0,5, taille fausse détectée). **Refus MCP unattended 4/4** (import_model, execute_script, console, `py`). Deux défauts corrigés (commandlet inutilisable; échelle sans effet → pipeline Interchange). `Resources/Python` présent dans un BuildPlugin neuf. 11 tests Python hors moteur réussis. | Dialogue interactif accepté par une personne; modèles multi-maillages/squelette/textures; LOD non-Nanite; 5.8.4. Voir LOT9_RESULTATS. |
| 11 — diagnostics complémentaires | **6 vérifications MCP réelles réussies** : Blueprint de fixture réellement cassé (erreur, nœud et chemin exacts, binaire inchangé), Blueprint sain, erreurs explicites, **vrai rapport de plantage** (Ensure, 25 frames, aucune donnée privée), rapport synthétique balisé, XML hostile refusé. Lecteur de pile corrigé (lignes fusionnées par FXmlNode); test C++ étendu réussi; Get-LastCrash.ps1 concordant. | Plantage fatal réel, symboles; reprise 5.8.4. Voir LOT11_RESULTATS. |
| Final — portage 5.8.4 | **Fait, une seule source pour 5.7.4 et 5.8.4.** 5.8.4 : BuildPlugin 0 erreur/0 avertissement, C++ 292/292, 7 suites MCP toutes réussies, jeu empaqueté, GameTest 7/7 paquet et éditeur, imports 7/7. 5.7.4 revérifié après portage : mêmes résultats. 6 adaptations réelles (clés JSON, délégué de présentation, GetObjectsWithOuter, noms des compteurs RHI, pipelines Interchange, réglages de cible). | Triangles RHI indisponibles en 5.8 (primitives tous types à la place). Intel et Shipping vérifiés au lot 12; Test impossible avec le moteur du Launcher. Voir PORTAGE_5.8.md. |
| 12 — usage réel avec Claude Code | Remotes `origin`=thibcour / `upstream`=Natfii; doc `.mcp.json` / `claude mcp add`; `Install-IntoProject.ps1`, `Doctor.ps1`, Node par le PATH; modèle `Templates/ProjetJeu` (tests.ps1 RÉUSSI/ÉCHEC vérifié). **Bout en bout réussi en 5.8.4 et 5.7.4** (projet vierge → installation → Doctor OK → éditeur → pont 26 outils). Plantage fatal réel lu avec symboles (script et MCP); Shipping 5.8.4 lancé; Intel UHD 770 : jeu et benchmark MCP 7/7. Paquets final57/58 reconstruits. Restes du contre-essai corrigés (add_node règle les broches, notes entières, projets de test réinstallés, texte supprimé avec l'asset). | Claude Code lui-même absent du PC (`claude mcp add`, `/mcp` non essayés); configuration Test impossible avec le moteur du Launcher. Voir LOT12_RESULTATS. |
| 13 — sécurité des dépendances du pont | `npm audit fix` **sans `--force`** ; tests du pont et bout en bout 5.8.4 rejoués ; paquets reconstruits. | Une faille restante (ReDoS `picomatch`, outils de test seulement) : pas de `--force` (décision de l'utilisateur) ; override impossible tant qu'aucune version corrigée de picomatch n'est publiée (4.0.7, la dernière, est touchée). Voir LOT12_RESULTATS, section sécurité. |
| 14 — défauts vus par Claude, usage IA simplifié | 7 défauts corrigés et prouvés par sessions MCP mesurées (éditeur en français) : maillage **visible** (preuve pixels + contrôle négatif), 2 024 → 32 ms par action en moyenne, contexte projet juste, journal actif, `node_id` des évènements (BeginPlay → « Bonjour » lu dans le journal), `asset_path` partout, libellé = nom. Ajouts : `wait:true`, `detail` court/complet (Blueprint vide 16 520 → 568 car. ; 23 856 dans l'essai de Claude), liste d'outils 31 678 → 14 856 car., erreurs actionnables, `spawn_actor` mesh/material, `unreal_batch` (annulation vérifiée), cadrage d'objet et `same_as`, `unreal_save_level`, carte de référence éclairée. Pont 269 tests + 1 ignoré. Vérifié en 5.8.4 et 5.7.4 : C++ 294/294, 7 suites MCP, sessions 63/63, 32/32 et 18/18. Paquets final57/58 reconstruits. Restes du contre-essai corrigés (add_node règle les broches, notes entières, projets de test réinstallés, texte supprimé avec l'asset). | Accents (A5) : venaient de la console Windows de Claude, pas du pont (confirmé par son contre-essai) ; contrôle automatique conservé. Voir LOT14_RESULTATS. |

## Preuves principales

Les chemins suivants sont relatifs au dossier d'artefacts de la session :

**Suite C++ complète rejouée le 17 novembre 2026 sur les sources des lots 5 à 11**
(184 fichiers du plugin du projet identiques au worktree, rendu réel) :
**292 réussis, 0 échec, 0 manquant**, mêmes 292 tests que le passage précédent, mêmes
26 tests avec avertissements. Preuve :
`lot0-validation/automation-final57/automation-20261117T214352-849bf334/automation-result.json`.
Elle inclut la relecture unsaved, l'adaptateur RHI et le test de plantage étendu.
À rejouer de nouveau après toute modification du portage 5.8.4.
Passation complète : [PASSATION_CLAUDE.md](../PASSATION_CLAUDE.md).

- Amont : `lot0-validation/reference-build-ready/build-20261117T183122-84a31f0e/build-result.json`.
- Fork : `lot0-validation/fork-build-linked/build-20261117T183746-1add8bbe/build-result.json`.
- Suite globale actuelle avec rendu : `lot0-validation/ue57-suite-after-blueprints/automation-20261117T195910-e8b77ba3/automation-result.json`, **292 tests réussis, aucun échec**. Elle valide aussi la correction du message du matériau.
- Intégration MCP : `lot0-validation/mcp-editor-real-57/mcp-editor-c918d74e9a45464892d5061c081ec6d8/mcp-tests.json`, **10 réussis, 0 échec**.
- Pont : `lot0-validation/bridge-http400-native.json`, **259 réussis, 1 ignoré**.
- Lot 11 diagnostics : `lot0-validation/mcp-diagnostics-57/mcp-editor-eb41b9bd983440d8bc1525808bc66667/mcp-tests.json` (6/6).
- Lot 9 import : `lot0-validation/real-import-57/real-import-20261117T212750-5f1ef5a9/import-checks.json` (7/7) et `lot0-validation/mcp-refusal-57/mcp-editor-1d7f5f0ff0724d27b34df6b594bed8e0/mcp-tests.json` (4/4).
- Lot 8 GameTest : `lot0-validation/lot8-package57-v2/summary-20261117T210905.json` et `lot0-validation/lot8-editor57-v2/summary-20261117T211045.json`, 7/7 chacun.
- Lot 7 paquet : `lot0-validation/game57/game-build-20261117T205804-967cf383/build-result.json` (passed) et lancements `lot0-validation/scenarios-package57/`.
- Lot 6 assets/niveaux : `lot0-validation/mcp-asset-57/mcp-editor-063c393946d44c98b536e847e4e8a4a0/mcp-tests.json`, **10 réussis, 0 échec**.

## Limites et méthode

Les tests hors moteur utilisent des processus simulés et sont distingués des
exécutions Unreal. Un service compilé ou un test unitaire réussi ne suffit pas à
annoncer son lot terminé. Les résultats sont enregistrés après chaque lot.
Le total hors moteur validé est maintenant 72 cas sous PowerShell 5.1 et 72 sous
7, plus 11 cas Python. Le cas NetFxSDK a été rejoué dans les deux PowerShell.

Aucun commit, push, publication ni changement du projet Hellas. Les scripts
restent soumis à confirmation et l'exécution automatique reste désactivée.
Les tests graphiques actuels utilisent la carte du PC; une validation matérielle
sur Intel intégrée reste à faire. Le ZIP historique du lot 0 est périmé et sera
remplacé après validation finale des sources.
