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
     avec -Force, seules nos entrées "unreal" et "unreal-epic" sont ajoutées ou remplacées).
  6. Lot 16, -WithEpicMcp (5.8 seulement) : active aussi le serveur MCP d'Epic
     (plugins ModelContextProtocol + AllToolsets, démarrage automatique sur -EpicPort)
     et ajoute l'entrée "unreal-epic" au .mcp.json. Les deux serveurs tournent ensemble :
     le nôtre pour tester, mesurer, capturer ; celui d'Epic pour construire et éditer.
  7. Lot 16, -Port : port de notre serveur s'il ne doit pas être 3000
     (écrit dans Config\DefaultEngine.ini, section [UnrealClaude], clé McpPort).

.EXAMPLE
  .\Scripts\Install-IntoProject.ps1 -Project 'D:\Jeux\MonJeu\MonJeu.uproject' -Engine 5.7
.EXAMPLE
  .\Scripts\Install-IntoProject.ps1 -Project 'D:\Jeux\MonJeu\MonJeu.uproject' -Engine 5.8 -WithEpicMcp
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Project,
    [Parameter(Mandatory = $true)][ValidateSet('5.7', '5.8')][string]$Engine,
    # Dossier qui contient les paquets compilés final57 / final58 (BuildPlugin.ps1).
    [string]$PackageRoot = (Join-Path $env:USERPROFILE 'Game\UnrealClaudeBuilds'),
    [switch]$Force,
    # Lot 16 : serveur MCP d'Epic en plus du nôtre (Unreal 5.8 seulement).
    [switch]$WithEpicMcp,
    [ValidateRange(1024, 65535)][int]$Port = 3000,
    [ValidateRange(1024, 65535)][int]$EpicPort = 8000,
    # Lot 19 : avec -WithEpicMcp, les statistiques d'usage d'Epic sont coupées par défaut ;
    # -KeepEpicAnalytics les laisse comme Epic les livre (actives).
    [switch]$KeepEpicAnalytics,
    # Lot 19 : masque l'outil Python d'Epic (execute_tool_script, sans confirmation).
    [switch]$BlockEpicPython
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'Prerequisites.psm1') -Force
$utf8 = New-Object Text.UTF8Encoding($false)
$script:Report = New-Object Collections.Generic.List[string]
function Say([string]$Status, [string]$Text) { $l = '[{0}] {1}' -f $Status, $Text; $script:Report.Add($l); Write-Output $l }
# Sets keys in one section of an .ini file (created if missing); other lines are kept.
function Set-IniValues([string]$File, [string]$Section, [hashtable]$Values) {
    $lines = New-Object Collections.Generic.List[string]
    if (Test-Path -LiteralPath $File) {
        Copy-Item -LiteralPath $File -Destination ($File + '.avant-unrealclaude') -Force
        foreach ($l in [IO.File]::ReadAllLines($File)) { $lines.Add($l) }
    } else { New-Item -ItemType Directory -Force -Path (Split-Path -Parent $File) | Out-Null }
    $start = $lines.IndexOf('[' + $Section + ']')
    if ($start -lt 0) { if ($lines.Count -and $lines[$lines.Count - 1].Trim()) { $lines.Add('') }; $lines.Add('[' + $Section + ']'); $start = $lines.Count - 1 }
    $end = $start + 1; while ($end -lt $lines.Count -and -not $lines[$end].StartsWith('[')) { $end++ }
    foreach ($key in $Values.Keys) {
        $line = $key + '=' + $Values[$key]; $done = $false
        for ($i = $start + 1; $i -lt $end; $i++) { if ($lines[$i] -match ('^' + [regex]::Escape($key) + '\s*=')) { $lines[$i] = $line; $done = $true } }
        if (-not $done) { $lines.Insert($end, $line); $end++ }
    }
    [IO.File]::WriteAllLines($File, $lines, $utf8)
}
# Lot 19 : ajoute une ligne à la fin d'une section (créée au besoin) ; rien d'autre ne change.
function Add-IniLine([string]$File, [string]$Section, [string]$Line) {
    $lines = New-Object Collections.Generic.List[string]
    if (Test-Path -LiteralPath $File) {
        Copy-Item -LiteralPath $File -Destination ($File + '.avant-unrealclaude') -Force
        foreach ($l in [IO.File]::ReadAllLines($File)) { $lines.Add($l) }
    } else { New-Item -ItemType Directory -Force -Path (Split-Path -Parent $File) | Out-Null }
    $start = $lines.IndexOf('[' + $Section + ']')
    if ($start -lt 0) { if ($lines.Count -and $lines[$lines.Count - 1].Trim()) { $lines.Add('') }; $lines.Add('[' + $Section + ']'); $start = $lines.Count - 1 }
    $end = $start + 1; while ($end -lt $lines.Count -and -not $lines[$end].StartsWith('[')) { $end++ }
    while ($end -gt $start + 1 -and -not $lines[$end - 1].Trim()) { $end-- }
    $lines.Insert($end, $Line)
    [IO.File]::WriteAllLines($File, $lines, $utf8)
}
# Lot 19 : vrai si [/Script/ToolsetRegistry.ToolsetRegistrySettings] masque le toolset Python d'Epic.
function Test-EpicPythonBlocked([string]$File) {
    if (-not (Test-Path -LiteralPath $File)) { return $false }
    $in = $false
    foreach ($l in [IO.File]::ReadAllLines($File)) {
        $t = $l.Trim()
        if ($t.StartsWith('[')) { $in = ($t -eq '[/Script/ToolsetRegistry.ToolsetRegistrySettings]'); continue }
        if ($in -and $t -match '^\+?BlockedNames\s*=\s*(.+)$' -and $Matches[1] -match '(?i)programmatic|execute_tool_script') { return $true }
    }
    return $false
}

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

    # --- 2b. Lot 16 : port de notre serveur et serveur MCP d'Epic ---------------------------
    if ($Port -ne 3000) {
        Set-IniValues (Join-Path $projectDir 'Config\DefaultEngine.ini') 'UnrealClaude' @{ McpPort = $Port }
        Say 'OK' ('Port de notre serveur : ' + $Port + ' (Config\DefaultEngine.ini, [UnrealClaude] McpPort)')
    }
    if ($Port -eq $EpicPort) { throw ('-Port et -EpicPort valent tous deux ' + $Port + ' : choisir deux ports différents.') }
    $epic = $false
    if ($WithEpicMcp -and $Engine -eq '5.7') {
        Say 'ATTENTION' 'Le serveur MCP d''Epic n''existe qu''à partir d''Unreal 5.8 : -WithEpicMcp est ignoré en 5.7 (rien d''Epic n''est activé ; notre serveur est installé normalement).'
    } elseif ($WithEpicMcp) {
        $engineInfo = Find-UnrealEngine -Version '5.8'
        $epicPlugin = if ($engineInfo) { Join-Path $engineInfo.Root 'Engine\Plugins\Experimental\ModelContextProtocol\ModelContextProtocol.uplugin' } else { $null }
        if ($epicPlugin -and -not (Test-Path -LiteralPath $epicPlugin)) { throw ('Plugin ModelContextProtocol introuvable dans ' + $engineInfo.Root + ' : Unreal 5.8 complet requis.') }
        $uproject = Get-Content -LiteralPath $Project -Raw | ConvertFrom-Json
        $plugins = @(); if ($uproject.PSObject.Properties['Plugins']) { $plugins = @($uproject.Plugins) }
        $changed = $false
        foreach ($name in 'ModelContextProtocol', 'AllToolsets') {
            $p = $plugins | Where-Object { $_.Name -eq $name } | Select-Object -First 1
            if (-not $p) { $plugins += [pscustomobject]@{ Name = $name; Enabled = $true }; $changed = $true }
            elseif (-not $p.Enabled) { $p.Enabled = $true; $changed = $true }
        }
        if ($changed) {
            Copy-Item -LiteralPath $Project -Destination ($Project + '.avant-epic-mcp') -Force
            if ($uproject.PSObject.Properties['Plugins']) { $uproject.Plugins = $plugins } else { $uproject | Add-Member -NotePropertyName Plugins -NotePropertyValue $plugins }
            [IO.File]::WriteAllText($Project, ($uproject | ConvertTo-Json -Depth 20), $utf8)
            Say 'OK' 'Plugins Epic ModelContextProtocol et AllToolsets activés (copie : .uproject.avant-epic-mcp)'
        } else { Say 'OK' 'Plugins Epic ModelContextProtocol et AllToolsets déjà activés' }
        Set-IniValues (Join-Path $projectDir 'Config\DefaultEditorPerProjectUserSettings.ini') '/Script/ModelContextProtocolEngine.ModelContextProtocolSettings' @{ bAutoStartServer = 'True'; ServerPortNumber = $EpicPort }
        Say 'OK' ('Serveur d''Epic : démarrage automatique sur le port ' + $EpicPort + ' (Config\DefaultEditorPerProjectUserSettings.ini)')
        # Lot 19 : statistiques d'usage d'Epic coupées par défaut (variable de console, vraie chez Epic).
        if ($KeepEpicAnalytics) {
            Say 'ATTENTION' 'Statistiques d''usage d''Epic laissées ACTIVES (-KeepEpicAnalytics) : ModelContextProtocol.EnableAnalytics vaut vrai chez Epic.'
        } else {
            Set-IniValues (Join-Path $projectDir 'Config\DefaultEngine.ini') 'ConsoleVariables' @{ 'ModelContextProtocol.EnableAnalytics' = '0' }
            Say 'OK' 'Statistiques d''usage d''Epic COUPÉES : ModelContextProtocol.EnableAnalytics=0 (Config\DefaultEngine.ini, [ConsoleVariables] ; -KeepEpicAnalytics pour les garder)'
        }
        # Lot 19 : outil Python d'Epic (toolset ProgrammaticToolset, execute_tool_script).
        $toolsetIni = Join-Path $projectDir 'Config\DefaultEditorPerProjectUserSettings.ini'
        if (Test-EpicPythonBlocked $toolsetIni) {
            Say 'OK' 'Outil Python d''Epic déjà masqué (BlockedNames contient ProgrammaticToolset)'
        } elseif ($BlockEpicPython) {
            # Ajout d'une ligne : les autres +BlockedNames de l'utilisateur restent tels quels.
            Add-IniLine $toolsetIni '/Script/ToolsetRegistry.ToolsetRegistrySettings' '+BlockedNames=ProgrammaticToolset'
            Say 'OK' 'Outil Python d''Epic MASQUÉ : +BlockedNames=ProgrammaticToolset (Config\DefaultEditorPerProjectUserSettings.ini)'
        } else {
            Say 'ATTENTION' 'OUTIL PYTHON D''EPIC ACTIF : execute_tool_script s''exécute SANS confirmation, peut modifier la scène et lire des fichiers. Pour le masquer : relancer avec -BlockEpicPython. Voir docs\COMPARAISON_EPIC_MCP.md.'
        }
        $epic = $true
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
    $server = [pscustomobject]@{ type = 'stdio'; command = 'node'; args = @('Plugins/UnrealClaude/Resources/mcp-bridge/index.js'); env = [pscustomobject]@{ UNREAL_MCP_URL = ('http://localhost:' + $Port) } }
    $epicUrl = 'http://127.0.0.1:' + $EpicPort + '/mcp'
    $epicServer = [pscustomobject]@{ type = 'http'; url = $epicUrl }
    $entries = [ordered]@{ unreal = $server }
    if ($epic) { $entries['unreal-epic'] = $epicServer }
    if (-not (Test-Path -LiteralPath $mcpFile)) {
        $config = [pscustomobject]@{ mcpServers = [pscustomobject]$entries }
        [IO.File]::WriteAllText($mcpFile, ($config | ConvertTo-Json -Depth 10), $utf8)
        Say 'OK' ('.mcp.json écrit : ' + $mcpFile + ' (serveurs : ' + (@($entries.Keys) -join ', ') + ')')
    } elseif (-not $Force) {
        Say 'À FAIRE' ('.mcp.json existe déjà et n''a pas été modifié : vérifier qu''il contient le serveur "unreal"' + $(if ($epic) { ' et "unreal-epic" (' + $epicUrl + ')' } else { '' }) + ' (modèle : Templates\mcp.json.example) ou relancer avec -Force.')
    } else {
        $config = Get-Content -LiteralPath $mcpFile -Raw | ConvertFrom-Json
        Copy-Item -LiteralPath $mcpFile -Destination ($mcpFile + '.avant-unrealclaude') -Force
        if (-not $config.PSObject.Properties['mcpServers']) { $config | Add-Member -NotePropertyName mcpServers -NotePropertyValue ([pscustomobject]@{}) }
        # Epic's own generator (GenerateClientConfig) names its entry "unreal-mcp": no duplicate.
        if ($epic -and $config.mcpServers.PSObject.Properties['unreal-mcp'] -and $config.mcpServers.'unreal-mcp'.PSObject.Properties['url'] -and $config.mcpServers.'unreal-mcp'.url -eq $epicUrl) {
            $entries.Remove('unreal-epic'); Say 'OK' ('.mcp.json : le serveur d''Epic y est déjà sous le nom « unreal-mcp » (' + $epicUrl + ') ; pas de doublon ajouté')
        }
        foreach ($name in @($entries.Keys)) {
            if ($config.mcpServers.PSObject.Properties[$name]) { $config.mcpServers.$name = $entries[$name] } else { $config.mcpServers | Add-Member -NotePropertyName $name -NotePropertyValue $entries[$name] }
        }
        [IO.File]::WriteAllText($mcpFile, ($config | ConvertTo-Json -Depth 10), $utf8)
        Say 'OK' ('.mcp.json : entrée(s) ' + (@($entries.Keys) -join ', ') + ' ajoutée(s)/remplacée(s), autres serveurs conservés (copie : .mcp.json.avant-unrealclaude)')
    }

    # Lot 19 : compte rendu de l'installation écrit dans le projet.
    $reportFile = Join-Path $projectDir 'Saved\UnrealClaude-installation.txt'
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $reportFile) | Out-Null
    [IO.File]::WriteAllLines($reportFile, (@('Installation UnrealClaude du ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + ' (moteur ' + $Engine + ')') + $script:Report), (New-Object Text.UTF8Encoding($true)))
    Write-Output ''
    Write-Output ('Compte rendu : ' + $reportFile)
    Write-Output ('Installation terminée. Vérifier avec : .\Scripts\Doctor.ps1 -Project "' + $Project + '"')
    exit 0
} catch {
    Say 'ÉCHEC' $_.Exception.Message
    exit 1
}
