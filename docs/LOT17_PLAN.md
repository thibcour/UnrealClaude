# Lot 17 : tester le jeu en une commande (plan)

19 novembre 2026. Objectif : relancer, après chaque modification, un **test de
non-régression du jeu empaqueté** qui joue, vérifie, capture, compare et mesure,
puis donne un verdict clair. Toutes les briques existent depuis le lot 16 (entrées
`UC.Input`, captures `UC.Capture`, mesures `RunGameBench`). Ce lot les assemble et
ajoute ce qui manque : la comparaison d’images avec des références, et le suivi des
performances dans le temps.

Mêmes règles qu’avant : français, aucune clé, confirmations de scripts conservées,
ne pas toucher à Hellas, n’arrêter que nos propres processus, ajouts seulement,
preuves réelles, petits commits, publication quand un point est vérifié.

## 1. Un fichier de scénario lisible

Format `unrealclaude.game_scenario`, par exemple :

```json
{
 "name": "poser-une-sphere",
 "map": "/Game/Maps/InputTest",
 "steps": [ {"click": {"world": [0, 0, 0]}}, {"wait": 0.3} ],
 "expect": { "tag": "UCInputPlaced", "count": 1 },
 "captures": [ {"name": "ecran", "screen": true},
               {"name": "dessus", "position": [0, -900, 700], "target": [0, 0, 0]} ],
 "bench": { "seconds": 10, "runs": 3 },
 "tolerance": { "changed_blocks_percent": 2 }
}
```

## 2. Étapes

| Étape | Contenu | Preuve attendue |
|---|---|---|
| A | `UC.Capture` vérifie aussi le résultat attendu (`expect` : étiquette et nombre d’objets), comme `UC.Input`. | Un scénario qui attend 1 objet réussit ; s’il en attend 2, il échoue avec le nombre trouvé. |
| B | Comparaison d’images avec des **références** : moyenne par blocs (le grain ne compte pas), pourcentage de blocs changés, **image des différences** en couleur. Pas de référence : elle est créée et signalée. | Même scène : identique. Objet déplacé : différence détectée, à l’endroit montré par l’image des différences. |
| C | **Historique des performances** par scénario (une ligne par passage). Verdict « plus lent », « plus rapide » ou « stable », selon l’écart et la dispersion entre passages. | Deux passages identiques : stable. Scène alourdie : « plus lent » avec le pourcentage. |
| D | `Scripts\RunGameScenario.ps1 -Scenario <fichier> -Executable <jeu>` enchaîne tout : partie, vérification, captures, comparaison, mesure, historique. Un rapport JSON et un résumé en français, avec un code de sortie nul seulement si tout va bien. `-UpdateBaseline` accepte les nouvelles images comme références. | Un passage réussi, puis un passage cassé exprès (objet en moins, performance dégradée) qui échoue en nommant chaque problème. |
| E | Documentation (README, passation, résultats du lot) et publication. | — |

## 3. Choix

- **Exécuté par un script PowerShell**, comme `RunGameTest.ps1` : il lance le jeu
  empaqueté et n’arrête que son propre processus. Le pont MCP ne lance pas de
  script PowerShell : il faudrait contourner la politique d’exécution, ce que les
  règles interdisent.
- Les références d’images et l’historique sont des fichiers ordinaires, à
  versionner avec le projet si on le souhaite.
- Rien n’est retiré ni renommé : `UC.Input`, `UC.Capture` et `RunGameBench`
  gardent leur comportement.
