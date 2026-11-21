# Lot 21 : matériaux du moteur acceptés en lecture (résultats)

21 novembre 2026, à partir de f201fcf. Le défaut a été trouvé par l'utilisateur pendant
le premier usage (projet U0.1) : il demandait de rendre une sphère rouge.

`unreal_ue {domain:"material", operation:"create_material_instance"}`, avec pour parent
`/Engine/BasicShapes/BasicShapeMaterial`, répondait « Cannot access engine or script
Blueprints ». Claude a dû passer par les outils d'Epic. Preuves dans
`lot0-validation\lot21\`.

## Cause

`FMCPParamValidator::ValidateBlueprintPath` interdit `/Engine/` et `/Script/`. Ce contrôle
protège les chemins **où l'on écrit**. Mais l'outil matériau l'appliquait aussi à quatre
chemins qui ne sont que **lus** :
- le parent de `create_material_instance` ;
- le matériau posé par `set_actor_material` (il change l'acteur, pas l'asset) ;
- le matériau posé par `set_skeletal_mesh_material` (le maillage du projet garde le contrôle d'écriture) ;
- `get_material_info`.

## Correction (ajout, aucune protection retirée)

- Nouveau contrôle `FMCPParamValidator::ValidateReadableAssetPath`, et son raccourci
  `ValidateReadableAssetPathParam` dans `MCPToolBase.h`. Il accepte `/Engine/` et
  refuse :
  - `/Script/`, avec un message clair (« a class, not an asset ») ;
  - `..` ;
  - les caractères dangereux ;
  - les chemins vides ou trop longs.
- Ce contrôle remplace l'ancien seulement aux quatre endroits de lecture ci-dessus.
  `package_path`, `set_material_parameters` et le maillage squelettique gardent
  `ValidateBlueprintPath`.
- 5 tests C++ ajoutés (`UnrealClaude.MCP.ParamValidator.ValidateReadableAssetPath.*`),
  dont un qui vérifie que le contrôle d'écriture refuse toujours `/Engine/`. Liste
  attendue : **305**.
- Le pont n'est pas modifié.

## Vérifié

| Point | Résultat | Preuve |
|---|---|---|
| Compilation éditeur 5.8.4 et 5.7.4 | Réussie, aucun avertissement C++ | `build58.log`, `build57.log` |
| Essai réel par le protocole MCP, éditeur 5.8.4 | **13/13** | `mcp58\session-20261121-211954\session.json` (session `Scripts\Tests\sessions\lot21-materiau-moteur.json`) |
| ↳ instance créée depuis un matériau du moteur | `MI_Lot21Rouge`, enregistrée ; parent relu `/Engine/BasicShapes/BasicShapeMaterial` ; `Color` relu 0,8 / 0,02 / 0,02 | idem |
| ↳ matériaux posés sur une sphère | l'instance, puis `/Engine/EngineMaterials/WorldGridMaterial` directement | idem |
| ↳ refus conservés | créer dans `/Engine/Lot21/` refusé ; modifier les paramètres d'un matériau du moteur refusé ; parent `/Script/Engine.Material` refusé avec le nouveau message ; `..` refusé | idem |
| ↳ nettoyage | acteur supprimé ; instance supprimée, `file_present:false` | idem |
| Suite C++ 5.8.4 | **305/305**, aucun test manquant | `automation58\automation-20261121T202051-0c93292a` |
| Pont | 325 réussis, 1 ignoré (inchangé) | sortie de Vitest, pont 1e620b7 |
| Paquets `final58` / `final57` reconstruits (leçon du lot 20) | réussis, 5.8.4 et 5.7.4, 0 avertissement ; anciens gardés en `*-avant-lot21` | `build-final58`, `build-final57` |
| Projet U0.1 mis à jour | `Install-IntoProject.ps1 -Force` ; Doctor : seul le port 8000 est à faire (éditeur fermé) | `reinstall-u01.txt` |

## Ce qui n'est pas vérifié

- La suite C++ n'a pas été rejouée en 5.7.4 : seule la compilation l'a été, comme le
  demandent les règles.
- Le message de `ValidateBlueprintPath` (« … Blueprints ») reste le même pour les autres
  outils qui écrivent. Il est exact pour un refus, mais il parle de Blueprints même pour
  un autre type d'asset.
- Les tests du pont ont tourné sur la copie du pont du projet U0.1 (même version
  1e620b7), parce que le pont du worktree n'a pas de `node_modules`.
- L'essai depuis l'application n'a pas été refait après le correctif. L'essai par le
  protocole MCP utilise le même pont et le même éditeur.
- L'installation a de nouveau lancé `npm ci` (156 paquets, 6 s).
