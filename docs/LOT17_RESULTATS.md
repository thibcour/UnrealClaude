# Lot 17 : tester le jeu en une commande (résultats)

19 novembre 2026. Plan : [LOT17_PLAN.md](LOT17_PLAN.md). Vérifié sur le jeu
empaqueté **5.8.4** (RTX 4060, D3D12), éditeur 5.7.4 et 5.8.4 pour les corrections
d’outils. Preuves : `lot0-validation\lot17\` (chemins ci-dessous relatifs à ce dossier).

## 1. Ce qui a été ajouté

| Élément | Rôle |
|---|---|
| `Scripts\RunGameScenario.ps1` | une commande : partie, résultat attendu, captures, comparaison avec les références, mesure, historique ; `rapport.json`, `resume.txt`, code 0 seulement si tout va bien |
| `Scripts\CompareImages.mjs` | comparaison par blocs de 16 × 16 (moyenne de couleur, seuil 12/255) : pourcentage de blocs changés, bloc le plus différent, **image des différences** (capture en gris, blocs changés en rouge) |
| `Scripts\PerfHistory.mjs` | historique JSONL par scénario ; verdict par rapport à la dernière mesure acceptée |
| `UC.Capture` (runtime) | `expect` {étiquette, nombre} comme `UC.Input` ; vues nommées (`<nom>.png`) |
| `RunGameTest.ps1` | `-WindowWidth` / `-WindowHeight` : fenêtre fixe |
| `Tests\VerificationGame\Scenarios\` | `poser-une-sphere` (normal), `poser-ailleurs` (cassé exprès), `carte-alourdie` (même test, carte éclairée) |

Format d’un scénario : `name`, `map`, `steps` (gestes de `UC.Input`), `expect`,
`captures` (`screen` ou `position`/`target`/`fov`, chacune avec `name`), `width`/`height`
des captures, `window` du jeu, `bench` (`seconds`, `runs`, `quality`), `tolerance`
(`changed_blocks_percent`, `performance_percent`).

## 2. Preuve finale (dossier `preuve`, paquet `jeu58` du 19/11 20:43)

| Passage | Attendu | Obtenu | Code |
|---|---|---|---|
| 1. `poser-une-sphere` | réussi, références créées | 1 sphère trouvée ; 2 références créées ; 6,95 ms, première mesure ; **RÉUSSI** | 0 |
| 2. le même | identique et stable | images **0 %** de blocs changés ; 6,745 ms, **stable** (−2,95 %, bruit 10 %) ; **RÉUSSI** | 0 |
| 3. `poser-ailleurs` (références du 1) | échec sur l’objet et les images | « 2 attendus, 1 trouvé (300, 200, 50) » ; écran **0,47 %**, dessus **2,55 %** de blocs changés ; **ÉCHEC (3 problèmes)** | 1 |
| 4. `carte-alourdie` (même nom, même historique) | échec sur les images et la performance | sphère trouvée ; écran **26,75 %**, dessus **2,21 %** ; 31,88 ms, **plus lent +358,71 %** ; **ÉCHEC (3 problèmes)** | 1 |

Images des différences regardées : au passage 3, deux taches rouges sur chaque vue,
exactement à l’ancienne place de la sphère (vide) et à la nouvelle ; au passage 4,
l’ombre de la sphère et les bords éclairés par les 64 lampes. La carte alourdie
(`InputTestLourd`) est une copie d’`InputTest` avec 64 lampes mobiles qui
projettent des ombres (`Scripts\Tests\sessions\lot17-carte-eclairee.json`).

## 3. Défauts trouvés par ces essais, et corrigés

1. **Image différente sans raison** (essai 3) : la fenêtre du jeu prenait la taille
   de l’écran (2560 × 1440 puis 1920 × 1080), le pointeur survolait le bouton
   différemment. Fenêtre fixe, 1280 × 720 par défaut.
2. **Rapport du jeu illisible** (« Ã©tape ») : PowerShell 5.1 lisait l’UTF-8 comme
   de l’ANSI. Lecture explicite en UTF-8.
3. **Qualité par défaut à résolution réduite** (`sg.ResolutionQuality` 0) : elle
   masquait les différences. `bench.quality` (épique ici), et la qualité fait partie
   de la comparabilité.
4. **`unreal_open_level save_as` (outil d’origine) enregistrait une copie mais
   laissait l’éditeur sur l’original** : les modifications suivantes et
   `unreal_save_level` allaient dans la carte d’origine. Vu pour de vrai : 64 lampes
   enregistrées dans `InputTest`, 1 million de cônes dans `Q5Terrain` (la carte
   « lourde » mesurait donc la même chose que la normale, et la normale devenait
   lente : 31 ms au lieu de 6). Corrigé : l’éditeur ouvre la copie, la réponse
   donne `original_map` et `current_map`, erreur claire sinon. Preuve
   `Scripts\Tests\sessions\lot17-save-as.json` en **5.7.4 et 5.8.4** : marqueur
   ajouté à la copie, absent de Reference, `Reference.umap` identique octet par
   octet (`save-as-57`, `save-as-58`).
   Cartes réparées : les 64 lampes et les 5 groupes de cônes retirés
   (`restauration`) ; `InputTest.umap` 124 003 → 18 657 octets, `Q5Terrain.umap`
   147 Mo → 8,6 Mo ; cartes lourdes reconstruites sur la copie (contrôle
   `current_map` dans les sessions).
5. **`asset delete` annonçait une suppression qui n’avait pas eu lieu** (5.8.4,
   carte ouverte juste avant : « Deleted asset » mais `.umap` encore sur le disque ;
   en 5.7.4 le fichier disparaît bien). L’outil vérifie maintenant le fichier :
   `deleted:false`, fichier nommé, conseil (`delete-58`).
6. **Mesure instable prise comme référence** : premier lancement après un
   réempaquetage, passages 31,9 / 36,3 / 40,1 ms (écart 22,5 %). Une mesure dont les
   passages s’écartent de plus de 10 % est « mesure instable » : notée, jamais prise
   comme référence d’elle-même, et signalée comme problème.
7. **Plancher de bruit trop bas** : les passages d’un même lancement s’accordent à
   0,2–3 %, mais deux lancements du même jeu ont différé de **8 %** (7,415 puis
   6,872 ms) : avec 3 %, l’inverse aurait donné un faux « plus lent ». Plancher
   10 % par défaut, réglable (`tolerance.performance_percent`). Rejoué sur les
   mesures réelles : −7,3 % stable, +334,8 % plus lent.

## 4. Revérification

- Compilation du plugin 5.7.4 et 5.8.4 : réussie, sans avertissement.
- Tests C++ 5.8.4 : **299/299** (`automation58`).
- Pont : 282 tests réussis, 14 ignorés ; seule la doc de `save_as` change
  (`contexts/actor.md`).

## 5. Limites

- Le pont MCP ne lance pas `RunGameScenario.ps1` (il faudrait contourner la
  politique d’exécution de PowerShell, ce que les règles interdisent) : c’est une
  commande pour le développeur, la CI ou Claude Code par son terminal.
- Les références d’images dépendent de la carte graphique, du pilote et de la
  qualité : à recréer (`-UpdateBaseline`) en changeant de machine.
- Les performances ne se comparent qu’à résolution, qualité et carte graphique
  égales (avertissement sinon). Un écart de moins de 10 % n’est pas signalé.
- Le message « LIGHTING NEEDS TO BE REBUILT » des cartes non construites apparaît
  dans les captures du jeu Development ; il fait partie de l’image de référence.
- Vérifié sur le jeu empaqueté 5.8.4 ; le jeu 5.7.4 n’a pas été réempaqueté pour
  ce lot (le compagnon runtime modifié compile en 5.7.4, `build57-saveas.log` ;
  le script est le même).
