# Copyright Natali Caggiano. MIT license; end-to-end check of the real user path.
<#
  Projet vierge -> Install-IntoProject.ps1 -> Doctor.ps1 (tout OK) -> éditeur lancé ->
  le pont, démarré comme l'indique .mcp.json, répond à la liste d'outils -> Doctor.ps1
  avec le serveur actif. N'arrête que l'éditeur qu'il a lancé. Le projet créé est gardé.
#>
[CmdletBinding()]
param(
    [ValidateSet('5.7', '5.8')][string]$Engine = '5.8',
    [string]$WorkRoot = (Join-Path $env:USERPROFILE 'Game\UCValidation'),
    [Parameter(Mandatory = $true)][string]$ReportRoot,
    [ValidateRange(30, 600)][int]$EditorTimeoutSeconds = 180
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$scripts = Split-Path -Parent $PSScriptRoot
Import-Module (Join-Path $scripts 'Prerequisites.psm1') -Force
Import-Module (Join-Path $scripts 'UnrealProcess.psm1') -Force
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$run = Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('bout-en-bout-' + $stamp)
New-Item -ItemType Directory -Force -Path $run | Out-Null
$utf8 = New-Object Text.UTF8Encoding($false)
$steps = [ordered]@{}
$editor = $null
function Step([string]$Name, [bool]$Ok, [string]$Detail) { $steps[$Name] = [ordered]@{ ok = $Ok; detail = $Detail }; Write-Output ('{0,-6} {1} : {2}' -f $(if ($Ok) { 'OK' } else { 'ÉCHEC' }), $Name, $Detail); if (-not $Ok) { throw $Detail } }
$powershell = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
function Invoke-Script([string]$Script, [string[]]$Arguments, [string]$LogName) {
    # Separate process with both streams to a file: npm notices on stderr must not
    # become terminating errors (Windows PowerShell 5.1 turns redirected stderr into errors).
    $log = Join-Path $run $LogName
    $argList = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $scripts $Script)) + $Arguments | ForEach-Object { ConvertTo-WindowsArgument $_ }
    $p = Start-Process -FilePath $powershell -ArgumentList ($argList -join ' ') -NoNewWindow -Wait -PassThru -RedirectStandardOutput $log -RedirectStandardError ($log + '.err')
    $text = @(Get-Content -LiteralPath $log -Encoding UTF8 -ErrorAction SilentlyContinue)
    return [pscustomobject]@{ Code = $p.ExitCode; Lines = $text }
}
try {
    if (Get-NetTCPConnection -LocalPort 3000 -State Listen -ErrorAction SilentlyContinue) { throw 'Le port 3000 est déjà utilisé : aucun processus existant ne sera arrêté.' }
    $engineInfo = Find-UnrealEngine -Version $Engine
    if (-not $engineInfo) { throw ('Moteur ' + $Engine + ' introuvable.') }

    # 1. Projet vierge (Blueprint, sans code ni contenu).
    $name = 'ProjetVierge' + ($stamp -replace '-', '')
    $projectDir = Join-Path $WorkRoot $name
    New-Item -ItemType Directory -Path (Join-Path $projectDir 'Content'), (Join-Path $projectDir 'Config') -Force | Out-Null
    $uproject = Join-Path $projectDir ($name + '.uproject')
    [IO.File]::WriteAllText($uproject, ('{"FileVersion": 3, "EngineAssociation": "' + $Engine + '", "Category": "", "Description": "Projet vierge de vérification bout en bout"}'), $utf8)
    Step 'Projet vierge' $true $uproject

    # 2. Installation.
    $r = Invoke-Script 'Install-IntoProject.ps1' @('-Project', $uproject, '-Engine', $Engine) 'install.log'
    Step 'Install-IntoProject.ps1' ($r.Code -eq 0) ('code ' + $r.Code + ' ; ' + ($r.Lines | Select-Object -Last 1))

    # 3. Diagnostic avant éditeur : tout doit être OK.
    $r = Invoke-Script 'Doctor.ps1' @('-Project', $uproject) 'doctor-avant.log'
    Step 'Doctor.ps1 (avant éditeur)' ($r.Code -eq 0) ('code ' + $r.Code + ' ; ' + ($r.Lines | Select-Object -Last 1))

    # 4. Éditeur (hors écran) et serveur MCP sur le port 3000, possédé par ce processus.
    $exe = Join-Path $engineInfo.Root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $exe
    $start.Arguments = ((@($uproject, '-unattended', '-RenderOffScreen', '-nosplash', '-nosound', '-nop4', '-NoLiveCoding', ('-abslog=' + (Join-Path $run 'editor.log'))) | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ')
    $start.UseShellExecute = $false; $start.CreateNoWindow = $true
    $editor = [Diagnostics.Process]::Start($start)
    $deadline = [DateTime]::UtcNow.AddSeconds($EditorTimeoutSeconds); $ready = $false
    while ([DateTime]::UtcNow -lt $deadline -and -not $editor.HasExited) {
        try {
            $null = Invoke-RestMethod -Uri 'http://127.0.0.1:3000/mcp/status' -TimeoutSec 2
            if (@(Get-NetTCPConnection -LocalPort 3000 -State Listen | Where-Object OwningProcess -ne $editor.Id).Count) { throw 'port pris par un autre processus' }
            $ready = $true; break
        } catch { Start-Sleep -Milliseconds 500 }
    }
    Step 'Éditeur et serveur MCP' $ready $(if ($ready) { 'PID ' + $editor.Id + ' écoute sur 3000' } else { 'serveur non prêt, voir editor.log' })

    # 5. Le pont, lancé comme Claude Code via .mcp.json, répond.
    $node = Get-NodeExecutable
    $report = Join-Path $run 'mcp-tools.json'
    $p = Start-Process -FilePath $node -ArgumentList ((@((Join-Path $PSScriptRoot 'List-McpTools.mjs'), $projectDir, $report) | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ') -NoNewWindow -Wait -PassThru -RedirectStandardOutput (Join-Path $run 'mcp-client.log') -RedirectStandardError (Join-Path $run 'mcp-client.err')
    $mcp = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
    Step 'Pont MCP (liste des outils)' ($p.ExitCode -eq 0 -and $mcp.passed) ([string]$mcp.tool_count + ' outils, unreal_status répond, Node ' + $mcp.node)

    # 6. Diagnostic avec le serveur actif.
    $r = Invoke-Script 'Doctor.ps1' @('-Project', $uproject) 'doctor-editeur-ouvert.log'
    $portLine = $r.Lines | Where-Object { $_ -like '*Port 3000*' } | Select-Object -First 1
    Step 'Doctor.ps1 (éditeur ouvert)' ($r.Code -eq 0 -and $portLine -like '*répond*') ([string]$portLine).Trim()
    $status = 'passed'
} catch {
    $status = 'failed'; $steps['erreur'] = $_.Exception.Message
} finally {
    if ($editor -and -not $editor.HasExited) { try { & "$env:SystemRoot\System32\taskkill.exe" /PID $editor.Id /T /F 2>&1 | Out-Null } catch { }; [void]$editor.WaitForExit(10000) }
}
$summary = [ordered]@{ status = $status; engine = $Engine; project = $uproject; steps = $steps; run = $run }
[IO.File]::WriteAllText((Join-Path $run 'result.json'), ($summary | ConvertTo-Json -Depth 6), $utf8)
Write-Output ('BOUT_EN_BOUT=' + $status + ' ' + (Join-Path $run 'result.json'))
if ($status -eq 'passed') { exit 0 } else { exit 1 }
