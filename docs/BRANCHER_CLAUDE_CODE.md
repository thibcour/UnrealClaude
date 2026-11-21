# Brancher Claude Code sur Unreal (plugin UnrealClaude + pont MCP)

Ce guide explique comment Claude Code peut piloter et vérifier l'éditeur Unreal de
votre projet. Il se lance soit dans l'**application de bureau Claude (onglet Code)**,
la méthode principale ci-dessous, soit dans un terminal (méthodes A et B, plus bas).
Il ne demande aucune clé : Claude Code gère lui-même votre connexion.

## Dans l'application de bureau Claude (onglet Code) — méthode principale

L'application de bureau et la commande `claude` lisent **les mêmes fichiers de
réglages** et le même `.mcp.json`
([réglages](https://code.claude.com/docs/en/settings)). Rien n'est à taper dans un
terminal.

1. **Le fichier `.mcp.json`** se place à la **racine du projet Unreal**, à côté du
   `.uproject` : « a .mcp.json file at your project's root directory »
   ([MCP, portée projet](https://code.claude.com/docs/en/mcp)).
   `Scripts\Install-IntoProject.ps1` l'écrit, avec le serveur `unreal` (le nôtre) et,
   avec `-WithEpicMcp`, `unreal-epic`. Son chemin `Plugins/UnrealClaude/...` est
   relatif à ce dossier.
2. **Ouvrir le projet dans l'onglet Code** : choisir comme dossier de la session le
   **dossier du projet Unreal** (celui du `.uproject`), pas un sous-dossier ni le
   dépôt du fork. Sinon le `.mcp.json` n'est pas trouvé.
3. **Approuver le serveur** : Claude Code demande d'approuver les serveurs d'un
   `.mcp.json` de projet avant de s'en servir. Accepter `unreal` (et `unreal-epic` si
   présent). Si la demande n'apparaît pas ou si un refus a été donné :
   - ajouter dans le fichier **personnel** du projet `.claude\settings.local.json`
     (jamais partagé) : `{ "enabledMcpjsonServers": ["unreal"] }`. La documentation
     prévient qu'une approbation écrite dans le `.claude/settings.json` **partagé**
     d'un dossier non approuvé est ignorée ;
   - ou, dans un terminal, `claude mcp reset-project-choices` pour revoir la question.
4. **Vérifier que les outils sont visibles** :
   - ouvrir l'éditeur Unreal **avant ou après**, peu importe. Depuis le lot 19, le
     pont annonce `notifications/tools/list_changed` quand l'éditeur apparaît ou
     disparaît, et Claude Code recharge alors la liste
     (« Dynamic tool updates », [MCP](https://code.claude.com/docs/en/mcp)) ;
   - demander à Claude : « appelle `unreal_status` ». La réponse doit dire
     `connected: true` et le nom du projet ;
   - éditeur fermé, seuls `unreal_status`, `unreal_compile_cpp` et `unreal_ue`
     (domaines `gametest`, `build` et `package`) sont listés. Un autre domaine répond
     « needs the Unreal Editor… Open the editor », pas « outil inconnu » ;
   - `/mcp` (dans le terminal, et dans l'application si elle le propose) montre l'état
     de chaque serveur et son nombre d'outils ;
   - `Scripts\Doctor.ps1 -Project <votre .uproject>` vérifie tout, ligne par ligne.
5. **Constaté à l'essai réel (lot 20, docs/LOT20_RESULTATS.md)** :
   - éditeur ouvert après l'application : la liste `unreal` passe seule de 3 à
     29 outils. Mais l'application garde les **anciennes descriptions** de
     `unreal_status` et de `unreal_ue` (« éditeur fermé »). Les appels marchent quand même.
     `unreal_status` et `unreal_get_ue_context {tool:"ue"}` disent l'état réel ;
   - `unreal-epic` (serveur http d'Epic) **ne se reconnecte pas seul**. Ouvrir l'éditeur
     **avant** la session, ou relancer la connexion avec `/mcp` ;
   - une session ouverte dans un worktree ne peut pas être déplacée vers le dossier du
     projet : ouvrir une session directement dans ce dossier.

### Durée des appels longs (scénario de jeu)

D'après la [documentation MCP de Claude Code](https://code.claude.com/docs/en/mcp),
section « Time limits on MCP tool calls » :
- **délai total d'un appel** : `MCP_TOOL_TIMEOUT`, en millisecondes. Par défaut,
  « about 28 hours when that variable is unset ». Un champ `"timeout"` (en ms) dans
  l'entrée du serveur, dans `.mcp.json`, le remplace pour ce serveur seulement ;
- **inactivité** : un appel sans réponse **ni notification de progression**
  pendant la fenêtre d'inactivité est coupé. Pour un serveur stdio comme le nôtre,
  cette fenêtre vaut **30 minutes**. Elle se règle avec
  `CLAUDE_CODE_MCP_TOOL_IDLE_TIMEOUT` (en ms, 0 la désactive) ;
- un appel qui dure **plus de 2 minutes** passe en tâche de fond, sans bloquer la
  conversation.

Conséquence : un passage de 40 s à 4 min n'est **pas** coupé. Il pourrait l'être
au-delà de 30 min sans nouvelles (`timeout_seconds` va jusqu'à 3600). Parade retenue,
la plus simple : pendant un passage, le pont envoie une notification de progression
à chaque ligne du verdict et toutes les 30 s, si le client en a demandé (jeton de
progression). Essai réel : 8 notifications en 42,6 s, dont « passage en cours (30 s) ».
Le mode asynchrone (`scenario_start` / `scenario_result`) n'a donc pas été fait. Si un
client ne demandait pas la progression, il suffirait de garder `timeout_seconds` sous
1800, ou de régler `CLAUDE_CODE_MCP_TOOL_IDLE_TIMEOUT` dans le bloc `env` de
`~/.claude/settings.json`.

### Scénario prêt à jouer depuis Claude

Fichier : `Tests\VerificationGame\Scenarios\poser-une-sphere.json`. Une copie
avec ses références est déjà créée pour le jeu de ce PC, dans
`lot0-validation\lot19\pret-pour-claude\`. Phrase à donner à Claude :

> Appelle `unreal_ue` avec `domain:"gametest"`, `operation:"scenario"` et
> `params:{ "scenario": "C:\Users\thiba\.codex\visualizations\2026\11\15\01a1e0d0-8534-73a2-b67c-c299587c5869\lot0-validation\lot19\pret-pour-claude\poser-une-sphere.json", "executable": "C:\Users\thiba\Game\UnrealClaudeBuilds\jeu58\Windows\UCVerificationGame.exe" }`,
> puis donne-moi le verdict.

Attendu : `VERDICT : RÉUSSI` et `exit_code 0` (images identiques, performance stable),
en 40 à 60 s. L'éditeur n'a pas besoin d'être ouvert.

## Comment ça marche, en une phrase

L'éditeur Unreal (avec le plugin UnrealClaude) ouvre un petit serveur local sur
`http://localhost:3000`. Le **pont MCP** (`index.js`, un programme Node.js) fait
l'interprète entre Claude Code et ce serveur. Il faut donc dire à Claude Code
comment lancer ce pont.

> Attention : les anciennes instructions disaient d'écrire `mcpServers` dans
> `~/.claude/settings.json`. **C'est faux pour Claude Code** : ce fichier ne
> déclare pas de serveurs MCP. Utilisez l'une des deux méthodes ci-dessous.

## Prérequis

- **Node.js 18 ou plus récent** dans le PATH (recommandé : la version LTS de
  https://nodejs.org). Vérifier : ouvrir PowerShell et taper `node --version`.
- Le plugin installé dans `VotreProjet\Plugins\UnrealClaude` et ses dépendances
  (`npm ci --ignore-scripts` dans `Plugins\UnrealClaude\Resources\mcp-bridge`).
  Le script `Scripts\Install-IntoProject.ps1` fait ces deux étapes.

## Dans un terminal (méthode de secours)

## Méthode A : un fichier `.mcp.json` dans le projet

Créer à la **racine du projet Unreal** (à côté du `.uproject`) un fichier
`.mcp.json` avec ce contenu (modèle : `Templates/mcp.json.example`) :

```json
{
  "mcpServers": {
    "unreal": {
      "type": "stdio",
      "command": "node",
      "args": ["Plugins/UnrealClaude/Resources/mcp-bridge/index.js"],
      "env": { "UNREAL_MCP_URL": "http://localhost:3000" }
    }
  }
}
```

Le chemin est relatif : **lancez `claude` depuis la racine du projet**. Au premier
lancement, Claude Code demande d'approuver ce serveur du projet : répondez oui.
`Scripts\Install-IntoProject.ps1` écrit ce fichier pour vous (sans écraser un
fichier existant, sauf avec `-Force`).

## Méthode B : la commande `claude mcp add`

Depuis la racine du projet :

```powershell
claude mcp add unreal -e UNREAL_MCP_URL=http://localhost:3000 -- node "C:\Chemin\VotreProjet\Plugins\UnrealClaude\Resources\mcp-bridge\index.js"
```

Par défaut, le serveur n'est enregistré que pour vous et pour ce dossier.
Ajoutez `--scope project` pour l'écrire dans le `.mcp.json` du projet (méthode A).
Vérifier avec `claude mcp list`.

## Utilisation

1. Ouvrir le projet dans l'éditeur Unreal (le serveur démarre seul sur le port 3000).
2. Dans un terminal, à la racine du projet : `claude`.
3. Taper `/mcp` dans Claude Code : le serveur `unreal` doit être « connected ».
4. Lancer `Scripts\Doctor.ps1 -Project <votre .uproject>` en cas de doute : il dit
   ligne par ligne ce qui est prêt ou à faire.

## Sécurité (inchangée)

Les scripts, commandes console et imports passent toujours par la fenêtre
d'autorisation de l'éditeur. Sans personne devant l'éditeur (mode `-unattended`),
ils sont refusés. L'approbation automatique est désactivée par défaut; ne
l'activez que sur une machine et un projet de confiance.
