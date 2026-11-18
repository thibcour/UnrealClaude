# Copyright Natali Caggiano. MIT license; runs a scripted MCP session against an owned editor.
<#
  Lance son propre éditeur hors écran sur le projet de test, attend le serveur MCP
  (port 3000 possédé par ce processus), exécute Mcp-Session.mjs, puis n'arrête que
  cet éditeur. -Culture fr lance l'éditeur en français (test des accents).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EngineRoot,
    [Parameter(Mandatory = $true)][string]$ProjectPath,
    [Parameter(Mandatory = $true)][string]$StepsFile,
    [Parameter(Mandatory = $true)][string]$ReportRoot,
    [string]$BridgeDirectory = '',
    [string]$Map = '/Game/Maps/Reference',
    [ValidateSet('', 'fr', 'en')][string]$Culture = '',
    # Lot 15: GPU index for -graphicsadapter (e.g. 1 = Intel UHD 770 on this PC).
    [ValidateRange(-1, 7)][int]$GraphicsAdapter = -1,
    # Lot 16: keep Live Coding available (compile_cpp) instead of -NoLiveCoding.
    [switch]$LiveCoding,
    [ValidateRange(30, 900)][int]$EditorTimeoutSeconds = 180
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$scripts = Split-Path -Parent $PSScriptRoot
if (-not $BridgeDirectory) { $BridgeDirectory = Join-Path (Split-Path -Parent $scripts) 'UnrealClaude\Resources\mcp-bridge' }
Import-Module (Join-Path $scripts 'Prerequisites.psm1') -Force
Import-Module (Join-Path $scripts 'UnrealProcess.psm1') -Force
if ([IO.Path]::GetFileNameWithoutExtension($ProjectPath) -ne 'UCVerificationGame') { throw 'Projet de test UCVerificationGame uniquement.' }
if (Get-NetTCPConnection -LocalPort 3000 -State Listen -ErrorAction SilentlyContinue) { throw 'Port 3000 déjà utilisé : aucun processus existant ne sera arrêté.' }
$run = Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('session-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force -Path $run | Out-Null
$editor = $null; $code = 1
try {
    $exe = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $args = @($ProjectPath, $Map, '-unattended', '-RenderOffScreen', '-nosplash', '-nosound', '-nop4', ('-abslog=' + (Join-Path $run 'editor.log')))
    if ($Culture) { $args += @(('-culture=' + $Culture), ('-language=' + $Culture)) }
    if (-not $LiveCoding) { $args += '-NoLiveCoding' }
    if ($GraphicsAdapter -ge 0) { $args += ('-graphicsadapter=' + $GraphicsAdapter) }
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $exe; $start.Arguments = (($args | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ')
    $start.UseShellExecute = $false; $start.CreateNoWindow = $true
    $editor = [Diagnostics.Process]::Start($start)
    $deadline = [DateTime]::UtcNow.AddSeconds($EditorTimeoutSeconds); $ready = $false
    while ([DateTime]::UtcNow -lt $deadline -and -not $editor.HasExited) {
        try { $null = Invoke-RestMethod -Uri 'http://127.0.0.1:3000/mcp/status' -TimeoutSec 2
              if (@(Get-NetTCPConnection -LocalPort 3000 -State Listen | Where-Object OwningProcess -ne $editor.Id).Count) { throw 'port' }
              $ready = $true; break } catch { Start-Sleep -Milliseconds 500 }
    }
    if (-not $ready) { throw 'Serveur MCP non prêt.' }
    $node = Get-NodeExecutable
    $p = Start-Process -FilePath $node -ArgumentList ((@((Join-Path $PSScriptRoot 'Mcp-Session.mjs'), $BridgeDirectory, $StepsFile, (Join-Path $run 'session.json')) | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ') -NoNewWindow -Wait -PassThru -RedirectStandardOutput (Join-Path $run 'session.log') -RedirectStandardError (Join-Path $run 'session.err')
    Get-Content -LiteralPath (Join-Path $run 'session.log') -Encoding UTF8
    $code = $p.ExitCode
} finally {
    if ($editor -and -not $editor.HasExited) { try { & "$env:SystemRoot\System32\taskkill.exe" /PID $editor.Id /T /F 2>&1 | Out-Null } catch { }; [void]$editor.WaitForExit(10000) }
}
Write-Output ('SESSION_REPORT=' + (Join-Path $run 'session.json'))
exit $code
