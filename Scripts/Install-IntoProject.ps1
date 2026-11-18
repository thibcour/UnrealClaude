# Copyright Natali Caggiano. MIT license; fork additions.
<#
.SYNOPSIS
  Installe le plugin UnrealClaude déjà compilé dans un projet Unreal et le branche à Claude Code.

.DESCRIPTION
  1. Vérifie Node.js 18+ et npm dans le PATH (sinon s'arrête : rien n'est téléchargé ni installé).
  2. Copie le paquet compilé final57 ou final58 dans <projet>\Plugins\UnrealClaude.
  3. Active le plugin dans le .uproject (une copie .uproject.avant-unrealclaude est gardée).
  4. Lance "npm ci --ignore-scripts" dans Resources\mcp-bridge si node_modules manque.
  5. Écrit le .mcp.json du projet (un fichier existant n'est jamais écrasé sans -Force ;
     avec -Force, seule l'entrée "unreal" est ajoutée ou remplacée).

.EXAMPLE
  .\Scripts\Install-IntoProject.ps1 -Project 'D:\Jeux\MonJeu\MonJeu.uproject' -Engine 5.7
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Project,
    [Parameter(Mandatory = $true)][ValidateSet('5.7', '5.8')][string]$Engine,
    # Dossier qui contient les paquets compilés final57 / final58 (BuildPlugin.ps1).
    [string]$PackageRoot = (Join-Path $env:USERPROFILE 'Game\UnrealClaudeBuilds'),
    [switch]$Force
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'Prerequisites.psm1') -Force
$utf8 = New-Object Text.UTF8Encoding($false)
function Say([string]$Status, [string]$Text) { Write-Output ('[{0}] {1}' -f $Status, $Text) }

try {
    # --- Vérifications avant toute écriture -------------------------------------------
    $Project = [IO.Path]::GetFullPath($Project)
    if (-not (Test-Path -LiteralPath $Project -PathType Leaf) -or [IO.Path]::GetExtension($Project) -ne '.uproject') {
        throw ('Projet introuvable ou pas un fichier .uproject : ' + $Project)
    }
    $projectDir = Split-Path -Parent $Project
    $node = Get-NodeExecutable
    $npm = Get-NpmCommand
    Say 'OK' ('Node.js ' + (Get-NodeInfo).Version + ' : ' + $node)

    $package = Join-Path $PackageRoot ('final' + $Engine.Replace('.', ''))
    $descriptor = Join-Path $package 'UnrealClaude.uplugin'
    if (-not (Test-Path -LiteralPath $descriptor -PathType Leaf)) {
        throw ('Paquet compilé introuvable : ' + $package + '. Le construire avec Scripts\BuildPlugin.ps1 (voir README).')
    }
    $packageVersion = (Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json).EngineVersion
    if (-not $packageVersion.StartsWith($Engine + '.')) { throw ('Le paquet ' + $package + ' vise ' + $packageVersion + ', pas ' + $Engine + '.') }
    if (-not (Test-Path -LiteralPath (Join-Path $package 'Resources\mcp-bridge\package-lock.json') -PathType Leaf)) {
        throw 'Le paquet ne contient pas Resources\mcp-bridge\package-lock.json.'
    }
    $uproject = Get-Content -LiteralPath $Project -Raw | ConvertFrom-Json
    if ($uproject.PSObject.Properties['EngineAssociation'] -and $uproject.EngineAssociation -and ($uproject.EngineAssociation -ne $Engine)) {
        Say 'ATTENTION' ('Le projet est associé au moteur ' + $uproject.EngineAssociation + ' ; installation demandée pour ' + $Engine + '.')
    }

    # --- 1. Copie du plugin ----------------------------------------------------------
    $dest = Join-Path $projectDir 'Plugins\UnrealClaude'
    if (Test-Path -LiteralPath $dest) {
        if (-not $Force) { throw ('Un plugin UnrealClaude existe déjà : ' + $dest + '. Relancer avec -Force pour le remplacer (l''ancien est déplacé dans Saved).') }
        $backup = Join-Path $projectDir ('Saved\UnrealClaude-avant-installation-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $backup) | Out-Null
        Move-Item -LiteralPath $dest -Destination $backup
        Say 'OK' ('Ancien plugin déplacé dans ' + $backup)
    }
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    $null = & robocopy $package $dest /E /NFL /NDL /NJH /NJS /NP
    if ($LASTEXITCODE -ge 8) { throw ('Échec de la copie du plugin (robocopy ' + $LASTEXITCODE + ').') }
    $global:LASTEXITCODE = 0
    Say 'OK' ('Plugin ' + $packageVersion + ' copié dans ' + $dest)

    # --- 2. Activation dans le .uproject --------------------------------------------
    $plugins = @()
    if ($uproject.PSObject.Properties['Plugins']) { $plugins = @($uproject.Plugins) }
    $entry = $plugins | Where-Object { $_.Name -eq 'UnrealClaude' } | Select-Object -First 1
    if ($entry -and $entry.Enabled) { Say 'OK' 'Plugin déjà activé dans le .uproject' }
    else {
        Copy-Item -LiteralPath $Project -Destination ($Project + '.avant-unrealclaude') -Force
        if ($entry) { $entry.Enabled = $true }
        else { $plugins += [pscustomobject]@{ Name = 'UnrealClaude'; Enabled = $true } }
        if ($uproject.PSObject.Properties['Plugins']) { $uproject.Plugins = $plugins } else { $uproject | Add-Member -NotePropertyName Plugins -NotePropertyValue $plugins }
        [IO.File]::WriteAllText($Project, ($uproject | ConvertTo-Json -Depth 20), $utf8)
        Say 'OK' 'Plugin activé dans le .uproject (copie : .uproject.avant-unrealclaude)'
    }

    # --- 3. Dépendances du pont -------------------------------------------------------
    $bridge = Join-Path $dest 'Resources\mcp-bridge'
    if (Test-Path -LiteralPath (Join-Path $bridge 'node_modules')) { Say 'OK' 'node_modules du pont déjà présent' }
    else {
        Push-Location -LiteralPath $bridge
        # Through cmd so npm notices on stderr stay plain text: Windows PowerShell 5.1 can turn
        # a native program's stderr into terminating errors when its own output is redirected.
        try {
            $npmOutput = & "$env:SystemRoot\System32\cmd.exe" /d /c ('"' + $npm + '" ci --ignore-scripts --no-audit --no-fund 2>&1')
            $npmOutput | Where-Object { "$_".Trim() } | ForEach-Object { Write-Output ('    npm : ' + $_) }
            if ($LASTEXITCODE -ne 0) { throw ('npm ci a échoué (code ' + $LASTEXITCODE + ').') }
        }
        finally { Pop-Location }
        Say 'OK' 'Dépendances du pont installées (npm ci --ignore-scripts)'
    }

    # --- 4. .mcp.json du projet --------------------------------------------------------
    $mcpFile = Join-Path $projectDir '.mcp.json'
    $server = [pscustomobject]@{ type = 'stdio'; command = 'node'; args = @('Plugins/UnrealClaude/Resources/mcp-bridge/index.js'); env = [pscustomobject]@{ UNREAL_MCP_URL = 'http://localhost:3000' } }
    if (-not (Test-Path -LiteralPath $mcpFile)) {
        $config = [pscustomobject]@{ mcpServers = [pscustomobject]@{ unreal = $server } }
        [IO.File]::WriteAllText($mcpFile, ($config | ConvertTo-Json -Depth 10), $utf8)
        Say 'OK' ('.mcp.json écrit : ' + $mcpFile)
    } elseif (-not $Force) {
        Say 'À FAIRE' ('.mcp.json existe déjà et n''a pas été modifié : vérifier qu''il contient le serveur "unreal" (modèle : Templates\mcp.json.example) ou relancer avec -Force.')
    } else {
        $config = Get-Content -LiteralPath $mcpFile -Raw | ConvertFrom-Json
        Copy-Item -LiteralPath $mcpFile -Destination ($mcpFile + '.avant-unrealclaude') -Force
        if (-not $config.PSObject.Properties['mcpServers']) { $config | Add-Member -NotePropertyName mcpServers -NotePropertyValue ([pscustomobject]@{}) }
        if ($config.mcpServers.PSObject.Properties['unreal']) { $config.mcpServers.unreal = $server } else { $config.mcpServers | Add-Member -NotePropertyName unreal -NotePropertyValue $server }
        [IO.File]::WriteAllText($mcpFile, ($config | ConvertTo-Json -Depth 10), $utf8)
        Say 'OK' '.mcp.json : entrée "unreal" ajoutée/remplacée, autres serveurs conservés (copie : .mcp.json.avant-unrealclaude)'
    }

    Write-Output ''
    Write-Output ('Installation terminée. Vérifier avec : .\Scripts\Doctor.ps1 -Project "' + $Project + '"')
    exit 0
} catch {
    Say 'ÉCHEC' $_.Exception.Message
    exit 1
}
