# Copyright Natali Caggiano. MIT license; fork additions.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$EngineRoot,
    [Parameter(Mandatory=$true)][string]$ProjectPath,
    [string]$TestPrefix = 'UnrealClaude',
    [string[]]$ExpectedTests = @(),
    # Optional list file (one test per line, # comments), e.g. Tests\ExpectedAutomationTests.txt.
    # Without expected tests a plugin that silently fails to load can look like a pass.
    [string]$ExpectedTestsFile = '',
    [string]$ReportRoot = '',
    [ValidateRange(1,86400)][int]$TimeoutSeconds = 1800,
    [switch]$WithRendering,
    # Explicit, closed choice: the engine found under EngineRoot must match exactly.
    [ValidateSet('5.7.4','5.8.4')][string]$ExpectedEngineVersion = '5.7.4'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'UnrealProcess.psm1') -Force
Import-Module (Join-Path $PSScriptRoot 'AutomationReport.psm1') -Force
if (-not $ReportRoot) { $ReportRoot = Join-Path $PSScriptRoot '..\TestResults' }
if ($ExpectedTestsFile) {
    $ExpectedTests = @($ExpectedTests) + @([IO.File]::ReadAllLines([IO.Path]::GetFullPath($ExpectedTestsFile)) | ForEach-Object { $_.Trim() } | Where-Object { $_ -and -not $_.StartsWith('#') })
    if ($ExpectedTests.Count -eq 0) { throw 'ExpectedTestsFile contains no test names.' }
}
$run = Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('automation-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmss') + '-' + [guid]::NewGuid().ToString('N').Substring(0,8))
[IO.Directory]::CreateDirectory($run) | Out-Null
$utf8 = New-Object Text.UTF8Encoding($false)
$report = [ordered]@{
    schema_version=1; started_utc=[DateTime]::UtcNow.ToString('o'); finished_utc=$null
    status='prerequisite_missing'; exit_code=2; process_exit_code=$null
    test_prefix=$TestPrefix; expected_tests=$ExpectedTests; engine_version=$null
    nullrhi=(-not $WithRendering); run_directory=$run; engine_report=$null
    results=$null; process=$null; message=''
}
try {
    if ($TestPrefix -notmatch '^[A-Za-z0-9_.]+$') { throw 'TestPrefix must be a literal dotted prefix; console command separators and wildcards are not accepted.' }
    $EngineRoot = [IO.Path]::GetFullPath($EngineRoot)
    $ProjectPath = [IO.Path]::GetFullPath($ProjectPath)
    $executable = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $versionPath = Join-Path $EngineRoot 'Engine\Build\Build.version'
    if (-not (Test-Path -LiteralPath $executable -PathType Leaf) -or -not (Test-Path -LiteralPath $versionPath -PathType Leaf)) { throw 'UnrealEditor-Cmd or Build.version is missing.' }
    if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf) -or [IO.Path]::GetExtension($ProjectPath) -ne '.uproject') { throw 'A valid existing .uproject path is required.' }
    $version = [IO.File]::ReadAllText($versionPath) | ConvertFrom-Json
    $report.engine_version = '{0}.{1}.{2}' -f $version.MajorVersion,$version.MinorVersion,$version.PatchVersion
    if ($report.engine_version -ne $ExpectedEngineVersion) { throw ('Expected Unreal ' + $ExpectedEngineVersion + ', found ' + $report.engine_version) }
    $export = Join-Path $run 'UnrealReport'
    $arguments = @($ProjectPath,('-ExecCmds=Automation RunTests '+$TestPrefix),'-TestExit=Automation Test Queue Empty',('-ReportExportPath='+$export),'-unattended','-nop4','-nosplash','-RenderOffScreen','-stdout','-FullStdOutLogOutput')
    if (-not $WithRendering) { $arguments += '-nullrhi' }
    $report.status = 'failed'; $report.exit_code = 1
    $started = [DateTime]::UtcNow
    $process = Invoke-UnrealProcess -Executable $executable -Arguments $arguments -WorkingDirectory (Split-Path -Parent $ProjectPath) -TimeoutSeconds $TimeoutSeconds
    $report.process = $process
    $report.process_exit_code = $process.exit_code
    [IO.File]::WriteAllText((Join-Path $run 'editor.log'), ($process.stdout + "`n" + $process.stderr), $utf8)
    if ($process.timed_out) { $report.exit_code=124; throw 'Automation process exceeded its deadline.' }
    if ($process.exit_code -ne 0) { $report.exit_code=$process.exit_code; throw ('UnrealEditor-Cmd exited with code '+$process.exit_code) }
    if (-not $process.capture_complete) { $report.exit_code=3; throw 'Process output capture is incomplete.' }
    $index = Join-Path $export 'index.json'
    if (-not (Test-Path -LiteralPath $index -PathType Leaf)) { $report.exit_code=3; throw 'Automation index.json is absent; a zero exit code alone is not a success.' }
    if ((Get-Item -LiteralPath $index).LastWriteTimeUtc -lt $started.AddSeconds(-2)) { $report.exit_code=3; throw 'Automation report is stale.' }
    $report.engine_report=$index
    $report.exit_code=3
    $report.results = ConvertFrom-UnrealAutomationReport -JsonText ([IO.File]::ReadAllText($index)) -FilterPrefix $TestPrefix -ExpectedTests $ExpectedTests
    $report.exit_code=1
    if (-not $report.results.passed) { throw 'Automation failed: missing, incomplete, unknown or failed tests. Inspect results for each test.' }
    $report.exit_code=0; $report.status='passed'; $report.message='All selected tests completed successfully and expected tests are present.'
} catch { $report.message=$_.Exception.Message }
$report.finished_utc=[DateTime]::UtcNow.ToString('o')
$resultPath=Join-Path $run 'automation-result.json'
[IO.File]::WriteAllText($resultPath,($report | ConvertTo-Json -Depth 20),$utf8)
Write-Output ('AUTOMATION_STATUS='+$report.status)
Write-Output ('AUTOMATION_REPORT='+$resultPath)
Write-Output $report.message
exit $report.exit_code
