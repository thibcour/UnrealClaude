# Copyright Natali Caggiano. MIT license; fork regression tests (lot 23).
# Compiles the editor target with ONE unity file per module (NumIncludedBytesPerUnityCPP = 1 << 30),
# the harshest grouping: a name clash between the plugin and Unreal (e.g. FOnInputAction vs
# UMG, lot 23) shows up whatever the project. The target file gets the line for the build only
# and is always restored (copy next to it, then moved back), even after an error.
# Exit code: 0 compiled, 1 compile failed, 2 setup problem.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EngineRoot,
    [Parameter(Mandatory = $true)][string]$ProjectPath,
    [Parameter(Mandatory = $true)][string]$ReportRoot,
    [string]$Target = ''
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$utf8 = New-Object Text.UTF8Encoding($false)
$ProjectPath = [IO.Path]::GetFullPath($ProjectPath)
$name = [IO.Path]::GetFileNameWithoutExtension($ProjectPath)
if (-not $Target) { $Target = $name + 'Editor' }
$targetFile = Join-Path (Split-Path -Parent $ProjectPath) ('Source\' + $Target + '.Target.cs')
$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if (-not (Test-Path -LiteralPath $targetFile)) { Write-Output ('Cible introuvable : ' + $targetFile); exit 2 }
if (-not (Test-Path -LiteralPath $build)) { Write-Output ('Moteur introuvable : ' + $EngineRoot); exit 2 }
$run = Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('unity-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmss'))
[IO.Directory]::CreateDirectory($run) | Out-Null
$log = Join-Path $run 'build.log'
$backup = $targetFile + '.avant-unity-test'
if (Test-Path -LiteralPath $backup) { Write-Output ('Une copie de sauvegarde existe déjà (essai interrompu ?) : ' + $backup + '. La remettre en place à la main.'); exit 2 }

$text = [IO.File]::ReadAllText($targetFile)
$anchor = $text.LastIndexOf('}')
$anchor = if ($anchor -gt 0) { $text.LastIndexOf('}', $anchor - 1) } else { -1 }
if ($anchor -lt 0) { Write-Output 'Constructeur de la cible introuvable.'; exit 2 }
$line = "        // Test-UnityTogether.ps1 (temporaire) : un seul fichier unity par module.`r`n        NumIncludedBytesPerUnityCPP = 1 << 30;`r`n    "
$code = 2
Copy-Item -LiteralPath $targetFile -Destination $backup
try {
    [IO.File]::WriteAllText($targetFile, $text.Insert($anchor, $line), $utf8)
    & $build $Target Win64 Development ('-Project=' + $ProjectPath) -WaitMutex -NoHotReloadFromIDE -NoLiveCoding -UTF8Output *> $log
    $code = if ($LASTEXITCODE -eq 0) { 0 } else { 1 }
}
finally {
    Move-Item -LiteralPath $backup -Destination $targetFile -Force
}
$errors = @(Select-String -LiteralPath $log -Pattern 'error C\d+|error LNK\d+|: error ' | ForEach-Object { $_.Line.Trim() })
$warnings = @(Select-String -LiteralPath $log -Pattern 'warning C\d+' | ForEach-Object { $_.Line.Trim() })
$report = [ordered]@{ schema_version = 1; target = $Target; project = $ProjectPath; engine_root = $EngineRoot; unity = 'one file per module (NumIncludedBytesPerUnityCPP = 1 << 30)'
    exit_code = $code; errors = $errors; warnings = $warnings; log = $log; target_restored = -not (Select-String -LiteralPath $targetFile -Pattern 'Test-UnityTogether' -Quiet) }
[IO.File]::WriteAllText((Join-Path $run 'unity-result.json'), ($report | ConvertTo-Json -Depth 4), $utf8)
Write-Output ('UNITY_STATUS=' + $(if ($code -eq 0) { 'passed' } else { 'failed' }) + ' erreurs=' + $errors.Count + ' avertissements=' + $warnings.Count + ' cible_remise=' + $report.target_restored)
Write-Output ('UNITY_REPORT=' + (Join-Path $run 'unity-result.json'))
foreach ($e in ($errors | Select-Object -First 10)) { Write-Output $e }
exit $code
