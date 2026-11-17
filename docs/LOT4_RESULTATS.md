# Lot 4 — Planches d'images vérifiées

État du 17 novembre 2026 : **deux tests C++ et cinq vérifications MCP réelles
réussis sous UE 5.7.4**. Deux vues Full HD 1920×1080 ont été rendues hors écran,
puis une vue avec la même caméra après déplacement de 60 cm du cube de test.
Les images avant/après ont été ouvertes et contrôlées visuellement : objet visible
et différence de position nette. Le cube est restauré en mémoire, sans sauvegarde
de la carte. Le premier déplacement testé sortait du cadre; ce scénario a été
corrigé et l'essai antérieur conservé.

Preuves : `lot0-validation/mcp-capture-framed-57/mcp-editor-9b7fe075bfb84c21bbda21a1e4a5f887/`.
Fichiers : mcp-tests.json, capture-manifest.json, before-view-0.png,
before-view-1.png, after-view-0.png, after-cancel.png et journaux.

| Vérification réelle | Résultat |
|---|---|
| Caméra dont position et cible sont identiques | Refus explicite |
| Deux vues PNG Full HD, paramètres et manifeste | Réussi, en-têtes/dimensions/fichiers contrôlés |
| Même caméra, scène modifiée puis restaurée | Réussi, empreintes différentes et contrôle visuel |
| Partie et modification MCP pendant une capture | Refusées; annulation de la capture réussie |
| Nouvelle capture après annulation | Réussie, verrou libéré |
| Tests C++ InputContract et RenderSmoke | Réussis dans la suite globale de 292 tests; RenderSmoke vérifie aussi le retrait des composants |

## Utilisation

Outil MCP unreal_capture_board : start, status, cancel. Une opération retourne
request_id; interroger son statut jusqu'à completed puis contrôler passed.
Chaque vue donne position [x,y,z], target [x,y,z] et fov en degrés. Les PNG et
leur manifeste sont enregistrés dans Saved/UnrealClaude/Captures/identifiant.
Une cible de rendu et une caméra temporaires sont réutilisées puis libérées.
La caméra de l'utilisateur n'est pas déplacée dans le code.

```json
{"operation":"start","views":[{"position":[500,-500,350],"target":[0,0,50],"fov":55}],"width":1920,"height":1080,"warmup_frames":12}
```

Attendu : état completed, passed true, images avec chemins PNG et manifeste.
Résolution 64..4096 par axe, 1..16 vues, 1..240 images de stabilisation et délai
réel de 180 secondes. Les erreurs de lecture GPU/écriture sont explicites.

## Fichiers et compilation

Private/Verification/CaptureBoardService.*, MCP/Tools/MCPTool_CaptureBoard.h et
Tests/RenderVerificationTests.cpp sous UnrealClaude/Source/UnrealClaude.
Harness : Scripts/TestMcpEditor.ps1 -Suite Capture, module McpCaptureChecks.mjs.

```powershell
.\Scripts\BuildPlugin.ps1 -EngineRoot 'C:\Program Files\Epic Games\UE_5.7' -PackagePath 'C:\UEBuilds\Plugin-neuf' -ReportRoot 'C:\UEBuilds\Rapports'
```

Le service est compilé en 5.7.4. Le dernier BuildPlugin des sources finales sera
refait après les autres lots. Un vrai RHI est indispensable; nullrhi ne peut pas
valider les images. RenderOffScreen permet le rendu sans fenêtre visible.

## Limites

SceneCapture2D utilise la couleur finale LDR et les réglages présents de la scène.
L'image PNG est sans perte de compression, mais cela ne signifie pas rendu cinéma.
Le flou de mouvement et le ray tracing propre à la capture sont désactivés;
aucune dépendance NVIDIA propriétaire. Les côtés noirs du cube sur notre scène
minimale viennent de son éclairage unique, sans ciel ni lumière d'ambiance.
Les erreurs disque/GPU forcées et une carte Intel intégrée n'ont pas été testées.
L'égalité des pixels entre matériels ou versions Unreal n'est pas promise.

## Texte court pour le README

capture_board produit des vues PNG et leur manifeste depuis des caméras
indépendantes. Les vues Full HD avant/après, l'annulation et le verrouillage
contre les modifications concurrentes sont vérifiés par le vrai MCP en 5.7.4.
Les images ont aussi été contrôlées visuellement; le rendu fonctionne hors écran.