# Copyright Natali Caggiano. MIT license; fork additions.
# Builds only the plugin. This is not the game's BuildCookRun (objective 7).
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$EngineRoot,
    [Parameter(Mandatory=$true)][string]$PackagePath,
    [string]$PluginPath = '',
    [string]$ReportRoot = '',
    [ValidateRange(1,86400)][int]$TimeoutSeconds = 1800,
    # Explicit, closed choice: the engine found under EngineRoot must match exactly.
    [ValidateSet('5.7.4','5.8.4')][string]$ExpectedEngineVersion = '5.7.4'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (-not $PluginPath) { $PluginPath = Join-Path $PSScriptRoot '..\UnrealClaude\UnrealClaude.uplugin' }
if (-not $ReportRoot) { $ReportRoot = Join-Path $PSScriptRoot '..\TestResults' }
Import-Module (Join-Path $PSScriptRoot 'CompilerDiagnostics.psm1') -Force
$utf8 = New-Object Text.UTF8Encoding($false)
$runDirectory = Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('build-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmss') + '-' + [guid]::NewGuid().ToString('N').Substring(0,8))
[IO.Directory]::CreateDirectory($runDirectory) | Out-Null
$logPath = Join-Path $runDirectory 'build.log'
$reportPath = Join-Path $runDirectory 'build-result.json'
$report = [ordered]@{
    schema_version = 1; started_utc = [DateTime]::UtcNow.ToString('o'); finished_utc = $null
    status = 'prerequisite_missing'; exit_code = 2; process_exit_code = $null
    engine_version = $null; plugin_path = $PluginPath; package_path = $PackagePath
    command = $null; log_path = $logPath; diagnostics = @(); errors = @(); warnings = @()
    artifacts_verified = $false; message = ''
    termination_exit_code = $null; termination_message = $null
}
$child = $null
$childStarted = $false
$outTask = $null
$errTask = $null
$captured = ''
try {
    $EngineRoot = [IO.Path]::GetFullPath($EngineRoot)
    $PluginPath = [IO.Path]::GetFullPath($PluginPath)
    $PackagePath = [IO.Path]::GetFullPath($PackagePath)
    $report.plugin_path = $PluginPath
    $report.package_path = $PackagePath
    # These paths are placed inside a fixed cmd.exe command for RunUAT.bat.
    # Reject shell expansion/control characters, including percent expansion.
    foreach ($value in @($EngineRoot,$PluginPath,$PackagePath)) {
        if ($value -match '["%!^&|<>\r\n]') {
            throw 'A build path contains an unsupported shell control character.'
        }
    }
    $uat = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
    $versionPath = Join-Path $EngineRoot 'Engine\Build\Build.version'
    if (-not (Test-Path -LiteralPath $uat -PathType Leaf) -or -not (Test-Path -LiteralPath $versionPath -PathType Leaf)) {
        throw 'Unreal Engine is not installed at EngineRoot (RunUAT.bat or Build.version missing).'
    }
    $version = [IO.File]::ReadAllText($versionPath) | ConvertFrom-Json
    $report.engine_version = '{0}.{1}.{2}' -f $version.MajorVersion,$version.MinorVersion,$version.PatchVersion
    if ($report.engine_version -ne $ExpectedEngineVersion) { throw ('Expected UE ' + $ExpectedEngineVersion + ', found ' + $report.engine_version) }
    if (-not (Test-Path -LiteralPath $PluginPath -PathType Leaf)) { throw 'Plugin descriptor missing.' }
    if (Test-Path -LiteralPath $PackagePath) { throw 'PackagePath already exists. Select a new output folder; no existing folder will be removed.' }
    foreach ($protected in @($EngineRoot, (Split-Path -Parent $PSScriptRoot), (Split-Path -Parent $PluginPath))) {
        $prefix = $protected.TrimEnd('\') + '\'
        if ($PackagePath.Equals($protected, [StringComparison]::OrdinalIgnoreCase) -or $PackagePath.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
            throw 'PackagePath must be outside the engine and source trees.'
        }
    }
    $descriptor = [IO.File]::ReadAllText($PluginPath) | ConvertFrom-Json
    $report.status = 'failed'
    $report.exit_code = 1
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $env:ComSpec
    $start.Arguments = '/d /s /c ""{0}" BuildPlugin "-Plugin={1}" "-Package={2}" -TargetPlatforms=Win64 -Unattended -UTF8Output"' -f $uat,$PluginPath,$PackagePath
    $start.WorkingDirectory = Split-Path -Parent $PluginPath
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $report.command = $start.FileName + ' ' + $start.Arguments
    $child = New-Object Diagnostics.Process
    $child.StartInfo = $start
    if (-not $child.Start()) { throw 'Could not start RunUAT.' }
    $childStarted = $true
    Write-Output ('BuildPlugin started; PID=' + $child.Id + '; log=' + $logPath)
    $outTask = $child.StandardOutput.ReadToEndAsync()
    $errTask = $child.StandardError.ReadToEndAsync()
    if (-not $child.WaitForExit($TimeoutSeconds * 1000)) {
        $report.exit_code = 124
        # Only this invocation's child tree is stopped.
        $report.termination_message = (& "$env:SystemRoot\System32\taskkill.exe" /PID $child.Id /T /F 2>&1 | Out-String)
        $report.termination_exit_code = $LASTEXITCODE
        if (-not $child.WaitForExit(5000)) { $child.Kill(); [void]$child.WaitForExit(5000) }
        throw 'BuildPlugin timed out. Termination was requested for this invocation only; see termination_exit_code and termination_message.'
    }
    $captured = $outTask.Result + [Environment]::NewLine + $errTask.Result
    $report.process_exit_code = $child.ExitCode
    $report.diagnostics = @(Get-CompilerDiagnostics -Text $captured)
    $report.errors = @($report.diagnostics | Where-Object severity -eq 'error')
    $report.warnings = @($report.diagnostics | Where-Object severity -eq 'warning')
    if ($child.ExitCode -ne 0) { $report.exit_code = $child.ExitCode; throw ('RunUAT exited with code ' + $child.ExitCode) }
    if ($report.errors.Count -gt 0) { throw 'Compiler errors were found despite a zero process exit code.' }
    $packagedDescriptor = Join-Path $PackagePath ([IO.Path]::GetFileName($PluginPath))
    if (-not (Test-Path -LiteralPath $packagedDescriptor -PathType Leaf)) { throw 'Packaged plugin descriptor missing.' }
    $packaged = [IO.File]::ReadAllText($packagedDescriptor) | ConvertFrom-Json
    if ($packaged.FriendlyName -ne $descriptor.FriendlyName) { throw 'Packaged descriptor does not match the requested plugin.' }
    foreach ($module in @($descriptor.Modules | Where-Object Type -eq 'Editor')) {
        $dll = Join-Path $PackagePath ('Binaries\Win64\UnrealEditor-' + $module.Name + '.dll')
        if (-not (Test-Path -LiteralPath $dll -PathType Leaf) -or (Get-Item -LiteralPath $dll).Length -eq 0) { throw ('Packaged editor DLL missing or empty: ' + $module.Name) }
    }
    $report.artifacts_verified = $true
    $report.status = 'passed'
    $report.exit_code = 0
    $report.message = 'BuildPlugin completed; a fresh descriptor and editor DLLs were found.'
} catch {
    $report.message = $_.Exception.Message
} finally {
    if ($childStarted -and -not $child.HasExited) {
        & "$env:SystemRoot\System32\taskkill.exe" /PID $child.Id /T /F 2>&1 | Out-Null
        if (-not $child.WaitForExit(5000)) { $child.Kill(); [void]$child.WaitForExit(5000) }
    }
    if ($outTask -and $errTask) {
        if ($outTask.Wait(5000) -and $errTask.Wait(5000)) {
            $captured = $outTask.Result + [Environment]::NewLine + $errTask.Result
        } else {
            $report.message += ' Output capture incomplete: a descendant may still hold a pipe open.'
        }
    }
    [IO.File]::WriteAllText($logPath, $captured, $utf8)
    $report.finished_utc = [DateTime]::UtcNow.ToString('o')
    [IO.File]::WriteAllText($reportPath, ($report | ConvertTo-Json -Depth 10), $utf8)
    if ($child) { $child.Dispose() }
}
Write-Output ('BUILD_STATUS=' + $report.status)
Write-Output ('BUILD_REPORT=' + $reportPath)
Write-Output $report.message
exit $report.exit_code
