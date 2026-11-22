# Lot 22 : sauver et compter (résultats)

22 novembre 2026, à partir de 1920fca et du pont 1e620b7. Ce lot vient de la revue de l'audit
GPT-6.1 (`C:\Users\thiba\Game\Hellas\hellas3d\docs\audit_unreal_gpt61_2026-11-22.md`). On n'a
gardé que le minimum nécessaire avant de construire U0.1 : enregistrer tout le travail, et
compter pour de vrai ce qui est posé. Essais réels sur l'éditeur **5.8.4** (RTX 4060).
Plugin compilé en **5.7.4**. Preuves dans `lot0-validation\lot22\` (chemins relatifs à ce
dossier).

## Défauts constatés avant correction

- **Couches de terrain jamais enregistrées.** `save_level` n'enregistre que la carte, et
  `terrain.landscape` crée des fichiers de couches `LI_*` qu'il laisse en mémoire. Constaté
  sur le disque : la carte `Q5Terrain.umap` du lot 16 existe, mais `LI_Herbe` et `LI_Roche`
  n'ont jamais été écrits.
- **Nombre posé non comparé au nombre demandé.** `scatter` répondait « réussi » même avec
  moins d'instances que demandé. Sa rotation était toujours tirée au hasard, même avec des
  points imposés : impossible d'aligner des maisons sur une rue.
- **Aucune relecture du nombre d'instances** dans la carte. `scene` ne couvre pas ces
  composants : c'est écrit dans sa propre description de couverture.
- **`import.folder`** répondait « réussi » et faisait avancer son manifeste même quand
  l'enregistrement échouait.
- **Matériau de terrain introuvable** : il était ignoré sans rien dire.
- **`unreal_status`, éditeur fermé** : il n'avait pas d'annotations de sécurité.

## Corrections (ajouts ; noms et paramètres existants gardés)

| Ajout | Détail |
|---|---|
| `unreal_ue {domain:"asset", operation:"save_all"}` | Liste les fichiers modifiés sous `path_prefix` (par défaut `/Game/`) : cartes, acteurs externes, couches de terrain, instances de matériau. Il les enregistre puis **relit chacun** : plus « modifié », fichier présent. `dry_run` les liste seulement. Il refuse pendant une partie. Une carte jamais enregistrée, ou un seul fichier resté non enregistré, donne une erreur avec le détail. Il ne touche jamais `/Temp`, `/Engine` ni `/Script`. |
| `unreal_ue {domain:"terrain", operation:"instances"}` | Lecture seule. Pour chaque groupe ISM/HISM de la carte : acteur, modèle, nombre, étendue en cm, et **empreinte** (SHA-1 des positions arrondies, triées : la même après enregistrement et réouverture). Total des instances. `name` filtre par début d'étiquette. |
| `terrain.scatter` | La réponse ajoute `target_count`, `placed`, `shortfall` et `yaw_mode`, et le message dit « ATTENTION n manquante(s) ». Nouveaux paramètres : `yaw` (orientation fixe), points `[x, y, yaw]`, et `require_exact`, qui refuse **avant tout changement** si le compte n'est pas atteignable. Sans ces paramètres, les tirages au hasard restent les mêmes qu'avant. |
| `terrain.landscape` | Un matériau donné mais introuvable est une erreur, et rien n'est créé. Le chemin est contrôlé en lecture : `/Engine` est permis. |
| `import.folder` | L'enregistrement est relu. En cas d'échec : erreur, `save_failed`, et le manifeste n'avance pas pour les fichiers importés pendant cet appel. |
| Pont | Opérations ajoutées au routeur (`FORK_DOMAINS.terrain.instances`, listes d'opérations), aide détaillée, annotations de `unreal_status` éditeur fermé, test `tests/unit/lot22.test.js`. |
| Bibliothèque testable | `Verification/InstanceInventory.h` (empreinte, filtre des fichiers à enregistrer), 3 tests C++ `UnrealClaude.Instances.*` : **308** attendus. |
| Modèle de projet | `Templates/ProjetJeu/CLAUDE.md` : consignes « enregistrer », « compter », import sans fenêtre d'autorisation. Ajoutées aussi au `CLAUDE.md` du projet U0.1. |

## Vérifié

| Point | Résultat | Preuve |
|---|---|---|
| Compilation éditeur 5.8.4 et 5.7.4 | Réussie, aucun avertissement | `build58.log`, `build57.log` |
| Construction réelle, éditeur 5.8.4 | **18/18** | `construire\session-20261122-102100` (session `lot22-construire.json`, produite par `make-lot22.mjs`) |
| ↳ terrain de **13,4 km** | `size_m` 13 400, 1 009 sommets par côté (environ 13,3 m entre deux), 64 composants, couches relues 0,784 et 0,215, en 1,9 s | idem |
| ↳ matériau absent | erreur « material introuvable… rien n'a été créé » | idem |
| ↳ fichiers modifiés avant enregistrement | `LI_Herbe`, `LI_Roche`, `/Game/Maps/Lot22Cite` | idem |
| ↳ **5 000 maisons** en 5 groupes de 1 000, orientées par point, `require_exact` | chaque groupe : `placed` 1000, `shortfall` 0, `yaw_mode` per_point (environ 60 ms par groupe) | idem |
| ↳ forêt sur masque | 20 000 demandées, 20 000 posées | idem |
| ↳ masque presque vide | 5 000 demandées, **63 posées, `shortfall` 4937**, message ATTENTION | idem |
| ↳ `require_exact` avec un point hors du terrain | erreur, `shortfall` 1, **aucun groupe créé** (7 groupes ensuite, pas 8) | idem |
| ↳ `save_all` | 3 fichiers enregistrés et relus, `complete:true` ; un second passage trouve 0 fichier modifié | idem |
| **Réouverture dans un éditeur neuf** | 7 groupes, 25 063 instances dont **exactement 5 000 maisons** ; **les 7 empreintes identiques** avant et après ; 0 fichier modifié après ouverture ; `LI_Herbe.uasset` et `LI_Roche.uasset` présents sur le disque | `relire\session-20261122-102215` |
| Import dont l'enregistrement échoue | 1) import normal ; 2) fichier de test `carre.uasset` mis en lecture seule et source changée → **erreur** « 1 paquet(s) non enregistré(s)… le manifeste n'a pas avancé », fichier du disque inchangé (même empreinte), simulation suivante `would_be_reimported` ; 3) remis en écriture → réimport réussi, puis suppression contrôlée (`file_present:false`) | `import-1`, `import-2`, `import-3` |
| Suite C++ 5.8.4 | **308/308**, aucun manquant | `automation58\automation-20261122T092518-369e5ae0` |
| Pont | **328 réussis**, 1 ignoré (3 nouveaux) ; le contrôle de correspondance confirme `save_all` et `instances` côté C++ | sortie de Vitest |
| Tailles | liste d'outils éditeur ouvert **15 618** caractères (limite 18 000) ; description du routeur **3 045** (limite 3 200) | étape `outils` de la session ; mesure Node |
| Paquets `final58` / `final57` | reconstruits, 0 avertissement ; anciens gardés en `*-avant-lot22` ; pont du lot 22 inclus, sans `node_modules` | `build-final58`, `build-final57` |
| Projet U0.1 | plugin mis à jour (`Install-IntoProject.ps1 -Force`) | `reinstall-u01.txt` |

## Ce qui n'est pas vérifié

- La suite C++ n'a pas été rejouée en 5.7.4 : seule la compilation l'a été.
- Les maisons sont des cubes du moteur et la forêt des cônes : les modèles Tripo ne sont
  pas encore là (ce sera U0.1). Aucune mesure de performance dans ce lot.
- `save_all` n'a pas été essayé sur une carte World Partition (acteurs externes) : le
  filtre les couvre par le test C++, sans essai réel.
- Le cas « carte jamais enregistrée » de `save_all` n'a été vérifié qu'à la lecture du code.
- Le contrôle du port réseau du plugin (écoute limitée à ce PC ou non) reste à faire,
  éditeur ouvert.
- Les tests du pont ont tourné avec les `node_modules` du projet U0.1 (même version),
  reliés par une jonction locale dans le worktree.
