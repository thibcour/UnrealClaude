# Brancher Claude Code sur Unreal (plugin UnrealClaude + pont MCP)

Ce guide explique comment Claude Code, lancé dans un terminal, peut piloter et
vérifier l'éditeur Unreal de votre projet. Il ne demande aucune clé : Claude Code
gère lui-même votre connexion.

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

## Méthode A (recommandée) : un fichier `.mcp.json` dans le projet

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
