# Lot 24 : commandes console par unreal_ue (résultats)

8 décembre 2026, à partir de dc6094b et du pont a246967. Demande remontée par la session
U0.1 de Hellas : elle devait faire taper une commande console du projet (`Hellas.Littoral`)
par le créateur, faute d'outil visible. Preuves dans `lot0-validation\lot24\`.

## Constat

L'outil `run_console_command` existe et il est déjà protégé en C++
(`MCPTool_RunConsoleCommand.cpp`) :
1. Une liste noire refuse d'office `py` (Python), `quit`, `exit`, les réglages `r.*`,
   `keybind` et `setbind`.
2. Tout le reste passe par la fenêtre d'autorisation de l'éditeur (`FScriptExecutionManager`,
   refus par défaut, refus quand personne ne peut répondre).

Mais il était masqué (`HIDDEN_TOOL_NAMES` du pont), donc invisible pour Claude. Le
commentaire du pont proposait déjà deux voies : le passer en outil simple, ou « ajouter un
domaine au routeur ».

## Changement (pont seulement, aucun C++)

- `unreal_ue {domain:"console", operation:"run", params:{command}}` est routé vers
  `run_console_command` : seul `command` est transmis.
- L'outil **reste masqué sous son propre nom** : rien n'est retiré de `HIDDEN_TOOL_NAMES`,
  et la liste principale ne gagne aucune entrée.
- L'aide détaillée dit que chaque commande attend un clic (5 min au plus : délai de la
  file asynchrone, `MCP_ASYNC_TIMEOUT_MS`), qu'elle est refusée sans personne, et ce qui
  est refusé d'office.
- Test `tests/unit/lot24.test.js` (routage, outil toujours masqué, aide, budget).
- Modèle `Templates/ProjetJeu/CLAUDE.md` : consigne « Console ».

## Vérifié

| Point | Résultat | Preuve |
|---|---|---|
| Pont | **335 réussis**, 1 ignoré (3 nouveaux) | sortie de Vitest |
| Tailles | routeur **3 170** caractères (limite 3 200) ; liste d'outils éditeur ouvert **15 765** (limite 18 000) | mesure Node ; étape `outils` |
| Essai réel, éditeur 5.8.4 sans personne (`-unattended`), par le domaine | **7/7** | `console\session-20261208-075139` (session `lot24-console.json`) |
| ↳ `stat fps` | refusée : « Script execution denied by user » (fenêtre d'autorisation, personne pour répondre) | idem |
| ↳ `py print(1)`, `quit`, `r.ScreenPercentage 50` | refusées d'office : « Command '…' is blocked for safety » | idem |
| ↳ opération inconnue | « Unknown operation "exec" for domain "console". Operations: run » | idem |
| ↳ éditeur toujours connecté après les refus | `connected: true` | idem |
| Paquets `final58` / `final57` | `tool-router.js` et le test copiés dans les deux paquets (empreintes identiques au dépôt). Aucun binaire à reconstruire : le C++ n'a pas changé. | contrôle SHA-256 |

Le premier passage (`…-075024`) a échoué sur la dernière étape seulement, à cause de
l'attente du test (`"connected":true` sans espace, alors que la réponse en a une). L'éditeur
était bien connecté.

## Ce qui n'est pas vérifié

- **Une commande acceptée par une personne** : il faut un clic humain dans la fenêtre
  d'autorisation, que je ne fais pas à la place du créateur. À essayer par la session U0.1,
  avec `Hellas.Littoral`.
- Le message « denied by user » apparaît aussi quand personne n'était là (mode
  `-unattended`). Il est exact sur le fond (refus), mais imprécis. Le message C++ est
  inchangé.
- Suivi à distance : tant que personne ne clique, la commande attend jusqu'à 5 min, puis
  le résultat est inconnu (`outcome_unknown`). L'approbation automatique reste désactivée.
- Les dépendances du pont du worktree ont été réinstallées par `npm ci --offline` (cache
  npm local, sans téléchargement) : le projet U0.1 qui les fournissait
  (`C:\Users\thiba\Game\HellasUnreal\U01-GrandeCite`) n'est plus à cet endroit : le
  dossier `C:\Users\thiba\Game\HellasUnreal` est vide (peut-être déplacé ; non vérifié).
  Je n'y ai pas touché.
