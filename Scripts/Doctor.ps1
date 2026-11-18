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

# --- Port 3000 ----------------------------------------------------------------------------------
$listen = @(Get-NetTCPConnection -LocalPort 3000 -State Listen -ErrorAction SilentlyContinue)
if ($listen.Count -eq 0) { Line 'OK' 'Port 3000' 'libre : l''éditeur pourra y démarrer son serveur MCP' }
else {
    $answer = $null
    try { $answer = Invoke-RestMethod -Uri 'http://127.0.0.1:3000/mcp/status' -TimeoutSec 3 } catch { }
    $owner = (Get-Process -Id $listen[0].OwningProcess -ErrorAction SilentlyContinue).ProcessName
    if ($answer) { Line 'OK' 'Port 3000' ('le serveur MCP Unreal répond (processus ' + $owner + ')') }
    else { Line 'À FAIRE' 'Port 3000' ('occupé par « ' + $owner + ' » qui n''est pas le serveur Unreal : fermer ce programme') }
}

# --- Git LFS ------------------------------------------------------------------------------------
$git = Get-Command git -ErrorAction SilentlyContinue
if (-not $git) { Line 'MANQUANT' 'Git' 'absent du PATH (https://git-scm.com)' }
else {
    $lfs = & git lfs version 2>$null
    if ($LASTEXITCODE -eq 0 -and $lfs) { Line 'OK' 'Git LFS' ($lfs | Select-Object -First 1) } else { Line 'MANQUANT' 'Git LFS' 'installer Git LFS (inclus dans Git pour Windows) puis « git lfs install »' }
}

Write-Output '----------------------------------------'
if ($script:Problems -eq 0) { Write-Output 'Tout est prêt.'; exit 0 }
Write-Output ('' + $script:Problems + ' point(s) à régler avant de continuer.'); exit 1
