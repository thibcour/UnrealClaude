# Copyright Natali Caggiano. MIT license; fork additions.
<#
.SYNOPSIS
  Diagnostic : dit, ligne par ligne, si tout est prêt pour utiliser UnrealClaude avec Claude Code.

.DESCRIPTION
  Statuts : OK, MANQUANT (à installer), À FAIRE (action à faire). Ne modifie rien,
  ne télécharge rien, n'arrête aucun processus. Code de sortie 0 seulement si tout est OK.

.EXAMPLE
  .\Scripts\Doctor.ps1 -Project 'D:\Jeux\MonJeu\MonJeu.uproject'
#>
[CmdletBinding()]
param(
    [string]$Project = '',
    # 5.7 ou 5.8 ; par défaut, la version associée au projet.
    [ValidateSet('', '5.7', '5.8')][string]$Engine = '',
    [string]$EngineRoot = ''
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'Prerequisites.psm1') -Force
$script:Problems = 0
function Line([string]$Status, [string]$What, [string]$Detail) {
    if ($Status -ne 'OK') { $script:Problems++ }
    Write-Output ('{0,-9} {1} : {2}' -f $Status, $What, $Detail)
}
# Lot 19 : avertissement visible qui ne bloque pas « Tout est prêt ».
$script:Warnings = 0
function Warn([string]$What, [string]$Detail) { $script:Warnings++; Write-Output ('{0,-9} {1} : {2}' -f 'ATTENTION', $What, $Detail) }
# Lot 19 : toutes les valeurs d'une clé dans une section d'un .ini (avec ou sans +), sans écrire.
function Get-IniValues([string]$File, [string]$Section, [string]$Key) {
    if (-not (Test-Path -LiteralPath $File)) { return @() }
    $in = $false; $out = @()
    foreach ($l in [IO.File]::ReadAllLines($File)) {
        $t = $l.Trim()
        if ($t.StartsWith('[')) { $in = ($t -eq ('[' + $Section + ']')); continue }
        if ($in -and $t -match ('^\+?' + [regex]::Escape($Key) + '\s*=\s*(.*)$')) { $out += $Matches[1].Trim() }
    }
    return $out
}
function Get-IniValue([string]$File, [string]$Section, [string]$Key) { $v = @(Get-IniValues $File $Section $Key); if ($v.Count) { $v[-1] } else { $null } }

Write-Output 'Diagnostic UnrealClaude pour Claude Code'
Write-Output '----------------------------------------'

# --- Node.js et npm --------------------------------------------------------------------
$node = Get-NodeInfo
if (-not $node) { Line 'MANQUANT' 'Node.js' 'absent du PATH. Installer Node.js LTS (18 minimum) depuis https://nodejs.org puis rouvrir le terminal' }
elseif ($node.Major -lt 18) { Line 'MANQUANT' 'Node.js' ($node.Version + ' trop ancien (18 minimum). Installer la version LTS depuis https://nodejs.org') }
else { Line 'OK' 'Node.js' ($node.Version + ' (' + $node.Path + ')') }
if ($node -and $node.NpmPath) { Line 'OK' 'npm' $node.NpmPath } else { Line 'MANQUANT' 'npm' 'absent du PATH (installé avec Node.js)' }

# --- Projet -------------------------------------------------------------------------------
$projectDir = $null; $uproject = $null
if (-not $Project) { Line 'À FAIRE' 'Projet' 'indiquer -Project <chemin du .uproject> pour vérifier le plugin, le pont et .mcp.json' }
elseif (-not (Test-Path -LiteralPath $Project -PathType Leaf) -or [IO.Path]::GetExtension($Project) -ne '.uproject') { Line 'MANQUANT' 'Projet' ('fichier .uproject introuvable : ' + $Project) }
else {
    $Project = (Resolve-Path -LiteralPath $Project).Path; $projectDir = Split-Path -Parent $Project
    $uproject = Get-Content -LiteralPath $Project -Raw | ConvertFrom-Json
    Line 'OK' 'Projet' $Project
    if (-not $Engine -and $uproject.PSObject.Properties['EngineAssociation'] -and ($uproject.EngineAssociation -in @('5.7', '5.8'))) { $Engine = $uproject.EngineAssociation }
}

# --- Moteur ---------------------------------------------------------------------------------
$engineInfo = $null
if (-not $Engine) {
    $found = @('5.7', '5.8' | ForEach-Object { Find-UnrealEngine -Version $_ } | Where-Object { $_ })
    if ($found.Count -eq 0) { Line 'MANQUANT' 'Unreal Engine' 'ni 5.7 ni 5.8 trouvé (Epic Games Launcher > Unreal Engine > Installer)' }
    else { $engineInfo = $found[0]; Line 'OK' 'Unreal Engine' (($found | ForEach-Object { $_.Version + ' (' + $_.Root + ')' }) -join ' ; ') }
} else {
    $engineInfo = Find-UnrealEngine -Version $Engine -EngineRoot $EngineRoot
    if ($engineInfo) { Line 'OK' ('Unreal Engine ' + $Engine) ($engineInfo.Version + ' (' + $engineInfo.Root + ')') }
    else { Line 'MANQUANT' ('Unreal Engine ' + $Engine) 'introuvable (Epic Games Launcher, ou indiquer -EngineRoot)' }
}

# --- Visual Studio / MSVC / Windows SDK ---------------------------------------------------------
$needsCpp = $projectDir -and (Test-Path -LiteralPath (Join-Path $projectDir 'Source'))
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = $null
if (Test-Path -LiteralPath $vswhere) { $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null | Select-Object -First 1 }
$msvc = $null; if ($vs) { $msvc = Get-ChildItem -LiteralPath (Join-Path $vs 'VC\Tools\MSVC') -Directory -ErrorAction SilentlyContinue | Sort-Object Name | Select-Object -Last 1 }
$sdk = Get-ChildItem -LiteralPath (Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Include') -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -like '10.*' } | Sort-Object Name | Select-Object -Last 1
$toolchain = if ($vs -and $msvc -and $sdk) { 'Visual Studio + MSVC ' + $msvc.Name + ' + Windows SDK ' + $sdk.Name } else { $null }
if ($toolchain) { Line 'OK' 'Compilateur C++' $toolchain }
elseif (-not $needsCpp) { Line 'OK' 'Compilateur C++' 'non requis : projet sans code C++ et plugin déjà compilé' }
else { Line 'MANQUANT' 'Compilateur C++' 'projet avec code C++ : installer Visual Studio 2022 avec « Développement Desktop en C++ » et un Windows 10/11 SDK' }

# --- Plugin, pont et .mcp.json dans le projet -------------------------------------------------------
if ($projectDir) {
    $plugin = Join-Path $projectDir 'Plugins\UnrealClaude'
    $descriptor = Join-Path $plugin 'UnrealClaude.uplugin'
    if (-not (Test-Path -LiteralPath $descriptor)) { Line 'À FAIRE' 'Plugin UnrealClaude' 'absent du projet : lancer Scripts\Install-IntoProject.ps1' }
    else {
        $pv = (Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json).EngineVersion
        $dll = Test-Path -LiteralPath (Join-Path $plugin 'Binaries\Win64\UnrealEditor-UnrealClaude.dll')
        if ($Engine -and -not $pv.StartsWith($Engine + '.')) { Line 'À FAIRE' 'Plugin UnrealClaude' ('compilé pour ' + $pv + ', projet en ' + $Engine + ' : réinstaller le bon paquet') }
        elseif (-not $dll -and -not $needsCpp) { Line 'À FAIRE' 'Plugin UnrealClaude' 'pas de DLL compilée : installer un paquet final57/final58' }
        else { Line 'OK' 'Plugin UnrealClaude' ('présent, moteur ' + $pv) }
    }
    $bridge = Join-Path $plugin 'Resources\mcp-bridge'
    if (-not (Test-Path -LiteralPath (Join-Path $bridge 'index.js'))) { Line 'À FAIRE' 'Pont MCP' 'index.js absent : installer le plugin' }
    elseif (-not (Test-Path -LiteralPath (Join-Path $bridge 'node_modules\@modelcontextprotocol\sdk'))) { Line 'À FAIRE' 'Pont MCP (node_modules)' ('lancer « npm ci --ignore-scripts » dans ' + $bridge) }
    else { Line 'OK' 'Pont MCP (node_modules)' $bridge }
    $mcp = Join-Path $projectDir '.mcp.json'
    if (-not (Test-Path -LiteralPath $mcp)) { Line 'À FAIRE' '.mcp.json' 'absent : lancer Install-IntoProject.ps1 ou copier Templates\mcp.json.example' }
    else {
        try {
            $cfg = Get-Content -LiteralPath $mcp -Raw | ConvertFrom-Json
            $u = if ($cfg.PSObject.Properties['mcpServers'] -and $cfg.mcpServers.PSObject.Properties['unreal']) { $cfg.mcpServers.unreal } else { $null }
            $entryScript = if ($u -and $u.PSObject.Properties['args']) { @($u.args) | Where-Object { $_ -like '*index.js' } | Select-Object -First 1 } else { $null }
            $resolved = if ($entryScript) { if ([IO.Path]::IsPathRooted($entryScript)) { $entryScript } else { Join-Path $projectDir $entryScript } } else { $null }
            if (-not $u) { Line 'À FAIRE' '.mcp.json' 'pas de serveur « unreal » (modèle : Templates\mcp.json.example)' }
            elseif (-not $resolved -or -not (Test-Path -LiteralPath $resolved)) { Line 'À FAIRE' '.mcp.json' ('le serveur « unreal » pointe vers un index.js introuvable : ' + $entryScript) }
            else { Line 'OK' '.mcp.json' 'serveur « unreal » vers le pont du projet' }
        } catch { Line 'À FAIRE' '.mcp.json' 'fichier JSON illisible' }
    }
}

# --- Notre serveur (port 3000 par défaut, ou celui du .mcp.json) -------------------------------------
$ourPort = 3000; $epicUrl = $null; $epicWanted = $false
if ($projectDir) {
    try {
        $cfg2 = Get-Content -LiteralPath (Join-Path $projectDir '.mcp.json') -Raw -ErrorAction Stop | ConvertFrom-Json
        $u2 = if ($cfg2.mcpServers.PSObject.Properties['unreal']) { $cfg2.mcpServers.unreal } else { $null }
        if ($u2 -and $u2.PSObject.Properties['env'] -and $u2.env.PSObject.Properties['UNREAL_MCP_URL'] -and ($u2.env.UNREAL_MCP_URL -match ':(\d+)')) { $ourPort = [int]$Matches[1] }
        foreach ($n in 'unreal-epic', 'unreal-mcp') { if (-not $epicUrl -and $cfg2.mcpServers.PSObject.Properties[$n]) { $epicUrl = $cfg2.mcpServers.$n.url } }
    } catch { }
    if ($uproject -and $uproject.PSObject.Properties['Plugins']) { $epicWanted = [bool](@($uproject.Plugins) | Where-Object { $_.Name -eq 'ModelContextProtocol' -and $_.Enabled }) }
}
$listen = @(Get-NetTCPConnection -LocalPort $ourPort -State Listen -ErrorAction SilentlyContinue)
if ($listen.Count -eq 0) { Line 'OK' ('Port ' + $ourPort) 'libre : l''éditeur pourra y démarrer notre serveur MCP' }
else {
    # Read as text: the status carries the whole tool list, which ConvertFrom-Json (PowerShell 5.1)
    # can fail to parse; the two fields needed are read directly.
    $answer = $null; $count = 0
    try {
        $raw = Invoke-WebRequest -Uri ('http://127.0.0.1:' + $ourPort + '/mcp/status') -TimeoutSec 5 -UseBasicParsing
        $text = [Text.Encoding]::UTF8.GetString($raw.RawContentStream.ToArray())
        if ($text -match '"status"\s*:\s*"running"') { $answer = $true }
        if ($text -match '"toolCount"\s*:\s*(\d+)') { $count = [int]$Matches[1] }
    } catch { }
    $owner = (Get-Process -Id $listen[0].OwningProcess -ErrorAction SilentlyContinue).ProcessName
    if ($answer -and $count -gt 0) { Line 'OK' ('Port ' + $ourPort) ('notre serveur MCP répond, ' + $count + ' outils (processus ' + $owner + ')') }
    elseif ($answer) { Line 'À FAIRE' ('Port ' + $ourPort) 'notre serveur répond mais sa liste d''outils est vide ou illisible' }
    else { Line 'À FAIRE' ('Port ' + $ourPort) ('occupé par « ' + $owner + ' » qui n''est pas notre serveur Unreal : fermer ce programme ou choisir un autre port (Install-IntoProject.ps1 -Port)') }
}

# --- Lot 16 : serveur MCP d'Epic (5.8), s'il est activé dans le projet ou déclaré dans .mcp.json ------------
function Invoke-EpicMcp([string]$Url, [string]$Method, [object]$Params, [string]$Session) {
    $body = @{ jsonrpc = '2.0'; method = $Method }; if ($null -ne $Params) { $body.params = $Params }
    if ($Method -notlike 'notifications/*') { $body.id = [int](Get-Random -Maximum 100000) }
    $headers = @{ Accept = 'application/json, text/event-stream' }; if ($Session) { $headers['Mcp-Session-Id'] = $Session }
    $r = Invoke-WebRequest -Uri $Url -Method Post -Body ($body | ConvertTo-Json -Depth 6 -Compress) -ContentType 'application/json' -Headers $headers -UseBasicParsing -TimeoutSec 10
    $text = [Text.Encoding]::UTF8.GetString($r.RawContentStream.ToArray())
    $json = ($text -split "`n" | Where-Object { $_ -like 'data:*' } | ForEach-Object { $_.Substring(5).Trim() } | Select-Object -Last 1)
    if (-not $json) { $json = $text }
    $sid = $r.Headers['Mcp-Session-Id']; if ($sid -is [array]) { $sid = $sid[0] }
    return [pscustomobject]@{ Session = $sid; Body = $(if ($json.Trim()) { $json | ConvertFrom-Json } else { $null }) }
}
if ($epicWanted -or $epicUrl) {
    if (-not $epicUrl) { $epicUrl = 'http://127.0.0.1:8000/mcp' }
    if ($Engine -and $Engine -ne '5.8') { Line 'À FAIRE' 'Serveur MCP d''Epic' ('n''existe qu''en Unreal 5.8 (projet en ' + $Engine + ') : retirer ModelContextProtocol du .uproject et « unreal-epic » du .mcp.json') }
    elseif (-not $epicWanted) { Line 'À FAIRE' 'Serveur MCP d''Epic' 'déclaré dans .mcp.json mais le plugin ModelContextProtocol n''est pas activé : Install-IntoProject.ps1 -WithEpicMcp' }
    else {
        Line 'OK' 'Plugin MCP d''Epic' 'ModelContextProtocol activé dans le .uproject'
        # Lot 19 : statistiques d'usage d'Epic et outil Python d'Epic (sans confirmation).
        $analytics = Get-IniValue (Join-Path $projectDir 'Config\DefaultEngine.ini') 'ConsoleVariables' 'ModelContextProtocol.EnableAnalytics'
        if ($analytics -and $analytics -match '^(0|false|False)$') { Line 'OK' 'Statistiques d''Epic' ('coupées (ModelContextProtocol.EnableAnalytics=' + $analytics + ', Config\DefaultEngine.ini)') }
        else { Line 'À FAIRE' 'Statistiques d''Epic' ('ACTIVES (ModelContextProtocol.EnableAnalytics ' + $(if ($analytics) { '=' + $analytics } else { 'non réglé : vrai chez Epic' }) + ') : Install-IntoProject.ps1 -WithEpicMcp les coupe, ou ajouter ModelContextProtocol.EnableAnalytics=0 sous [ConsoleVariables] de Config\DefaultEngine.ini') }
        $blocked = @(Get-IniValues (Join-Path $projectDir 'Config\DefaultEditorPerProjectUserSettings.ini') '/Script/ToolsetRegistry.ToolsetRegistrySettings' 'BlockedNames') | Where-Object { $_ -match '(?i)programmatic|execute_tool_script' }
        if ($blocked) { Line 'OK' 'Outil Python d''Epic' ('masqué (BlockedNames=' + ($blocked -join ',') + ')') }
        else { Warn 'Outil Python d''Epic' 'ACTIF : execute_tool_script s''exécute SANS confirmation, peut modifier la scène et lire des fichiers (Install-IntoProject.ps1 -WithEpicMcp -BlockEpicPython le masque)' }
        $epicPortNum = if ($epicUrl -match ':(\d+)/') { [int]$Matches[1] } else { 8000 }
        if ($epicPortNum -eq $ourPort) { Line 'À FAIRE' 'Ports' ('les deux serveurs utilisent le port ' + $ourPort + ' : en choisir deux différents') }
        if (@(Get-NetTCPConnection -LocalPort $epicPortNum -State Listen -ErrorAction SilentlyContinue).Count -eq 0) {
            Line 'À FAIRE' ('Port ' + $epicPortNum) 'personne n''écoute : ouvrir l''éditeur (démarrage automatique réglé par Install-IntoProject.ps1 -WithEpicMcp) ou lancer la commande console ModelContextProtocol.StartServer'
        } else {
            try {
                $init = Invoke-EpicMcp $epicUrl 'initialize' @{ protocolVersion = '2025-06-18'; capabilities = @{}; clientInfo = @{ name = 'unrealclaude-doctor'; version = '1' } } $null
                $null = Invoke-EpicMcp $epicUrl 'notifications/initialized' $null $init.Session
                $list = Invoke-EpicMcp $epicUrl 'tools/list' @{} $init.Session
                $names = @($list.Body.result.tools | ForEach-Object { $_.name })
                if ($names.Count -gt 0) { Line 'OK' ('Port ' + $epicPortNum) ('le serveur d''Epic répond (adresse ' + $epicUrl + '), outils : ' + ($names -join ', ')) }
                else { Line 'À FAIRE' ('Port ' + $epicPortNum) 'le serveur d''Epic répond mais sans liste d''outils' }
                if ($names | Where-Object { $_ -like 'unreal_*' }) { Line 'À FAIRE' 'Noms d''outils' 'un outil d''Epic porte un nom en unreal_* : conflit possible avec les nôtres' }
                elseif ($names.Count) { Line 'OK' 'Noms d''outils' 'aucun nom commun entre nos outils (unreal_*) et ceux d''Epic' }
            } catch { Line 'À FAIRE' ('Port ' + $epicPortNum) ('le serveur d''Epic ne répond pas au protocole MCP : ' + $_.Exception.Message) }
        }
    }
}

# --- Git LFS ------------------------------------------------------------------------------------
$git = Get-Command git -ErrorAction SilentlyContinue
if (-not $git) { Line 'MANQUANT' 'Git' 'absent du PATH (https://git-scm.com)' }
else {
    $lfs = & git lfs version 2>$null
    if ($LASTEXITCODE -eq 0 -and $lfs) { Line 'OK' 'Git LFS' ($lfs | Select-Object -First 1) } else { Line 'MANQUANT' 'Git LFS' 'installer Git LFS (inclus dans Git pour Windows) puis « git lfs install »' }
}

Write-Output '----------------------------------------'
if ($script:Problems -eq 0) { Write-Output ('Tout est prêt.' + $(if ($script:Warnings) { ' (' + $script:Warnings + ' avertissement(s) ci-dessus)' } else { '' })); exit 0 }
Write-Output ('' + $script:Problems + ' point(s) à régler avant de continuer.'); exit 1
