# Copyright Natali Caggiano. MIT license; fork regression tests.
# Offline tests: generated fake RunUAT fixtures, not an Unreal compilation.
[CmdletBinding()]
param([string]$WorkRoot = [IO.Path]::GetTempPath())
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$scripts = Split-Path -Parent $PSScriptRoot
Import-Module (Join-Path $scripts 'CompilerDiagnostics.psm1') -Force
$runRoot = Join-Path ([IO.Path]::GetFullPath($WorkRoot)) ('lot0-offline-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($runRoot) | Out-Null
$results = New-Object 'System.Collections.Generic.List[object]'
$shell = (Get-Process -Id $PID).Path
$utf8 = New-Object Text.UTF8Encoding($false)

function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
}
function Check([string]$Name, [scriptblock]$Body) {
    try {
        & $Body
        $results.Add([pscustomobject]@{name=$Name; passed=$true; message='OK'})
        Write-Output ('[test] ' + $Name + ' : true')
    } catch {
        $results.Add([pscustomobject]@{name=$Name; passed=$false; message=$_.Exception.Message})
        Write-Output ('[test] ' + $Name + ' : false - ' + $_.Exception.Message)
    }
}
function Invoke-Fixture([string]$Name, [string]$Body, [int]$Timeout = 10, [bool]$ExistingOutput = $false) {
    $root = Join-Path $runRoot $Name
    $engine = Join-Path $root 'Fake Engine'
    $plugin = Join-Path $root 'Fake Plugin\UnrealClaude.uplugin'
    $package = Join-Path $root 'Package output'
    [IO.Directory]::CreateDirectory((Join-Path $engine 'Engine\Build\BatchFiles')) | Out-Null
    [IO.Directory]::CreateDirectory((Split-Path -Parent $plugin)) | Out-Null
    [IO.File]::WriteAllText((Join-Path $engine 'Engine\Build\Build.version'), '{"MajorVersion":5,"MinorVersion":7,"PatchVersion":4}', $utf8)
    [IO.File]::WriteAllText($plugin, '{"FriendlyName":"Unreal Claude","Modules":[{"Name":"UnrealClaude","Type":"Editor"}]}', $utf8)
    [IO.File]::WriteAllText((Join-Path $engine 'Engine\Build\BatchFiles\RunUAT.bat'), "@echo off`r`n" + $Body, [Text.Encoding]::ASCII)
    if ($ExistingOutput) {
        [IO.Directory]::CreateDirectory($package) | Out-Null
        [IO.File]::WriteAllText((Join-Path $package 'keep.txt'), 'preserve', $utf8)
    }
    $output = & $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'BuildPlugin.ps1') -EngineRoot $engine -PluginPath $plugin -PackagePath $package -ReportRoot (Join-Path $root 'Reports') -TimeoutSeconds $Timeout 2>&1
    $code = $LASTEXITCODE
    $reportFile = @(Get-ChildItem -LiteralPath (Join-Path $root 'Reports') -Filter build-result.json -Recurse)[0].FullName
    [pscustomobject]@{code=$code; report=([IO.File]::ReadAllText($reportFile) | ConvertFrom-Json); package=$package; output=($output -join "`n")}
}

Check 'PowerShell syntax' {
    foreach ($file in @(Get-ChildItem -LiteralPath $scripts -Recurse -File | Where-Object Extension -in @('.ps1','.psm1'))) {
        $tokens = $null; $errors = $null
        [void][Management.Automation.Language.Parser]::ParseFile($file.FullName,[ref]$tokens,[ref]$errors)
        Assert-True ($errors.Count -eq 0) ('Syntax errors in ' + $file.Name)
    }
}
Check 'MSVC file line column and repeated summary' {
    $line = 'C:\Game with spaces\Actor.cpp(42,7): error C2065: undeclared identifier'
    $items = @(Get-CompilerDiagnostics -Text ($line + "`n" + $line))
    Assert-True ($items.Count -eq 1) 'Repeated error not deduplicated'
    Assert-True ($items[0].file -eq 'C:\Game with spaces\Actor.cpp' -and $items[0].line -eq 42 -and $items[0].column -eq 7) 'Wrong location'
    Assert-True ($items[0].code -eq 'C2065' -and $items[0].severity -eq 'error') 'Wrong diagnostic'
}
Check 'Clang and UHT' {
    $items = @(Get-CompilerDiagnostics -Text "/src/Actor.cpp:12:9: warning: unused variable`nC:\Game\Actor.h(8): Error: unknown reflected type")
    Assert-True ($items.Count -eq 2) 'Missing diagnostics'
    Assert-True ($items[0].line -eq 12 -and $items[0].column -eq 9 -and $items[0].severity -eq 'warning') 'Wrong Clang diagnostic'
    Assert-True ($items[1].line -eq 8 -and $items[1].message -eq 'unknown reflected type') 'Wrong UHT diagnostic'
}
Check 'Linker and missing location' {
    $items = @(Get-CompilerDiagnostics -Text "Actor.obj : error LNK2019: unresolved external symbol`nerror: toolchain missing")
    Assert-True ($items.Count -eq 2) 'Missing linker error'
    Assert-True ($items[0].code -eq 'LNK2019' -and $null -eq $items[0].line) 'Invented linker source line'
    Assert-True ($null -eq $items[1].file -and $null -eq $items[1].line) 'Invented toolchain location'
}
Check 'Unicode localized output ANSI and build prefix' {
    $file = 'C:\Projet\Cit' + [char]0xE9 + '\Acteur.cpp'
    $items = @(Get-CompilerDiagnostics -Text ([char]27 + '[31m[1/4] ' + $file + '(21): erreur C2143: symbole manquant' + [char]27 + '[0m'))
    Assert-True ($items.Count -eq 1 -and $items[0].file -eq $file -and $items[0].line -eq 21) 'Unicode/prefix parsing failed'
}
Check 'Clean log yields no diagnostic' {
    $items = @(Get-CompilerDiagnostics -Text "Building UnrealClaude...`nBUILD SUCCESSFUL")
    Assert-True ($items.Count -eq 0) 'Clean log misclassified'
}
Check 'UnrealBuildTool environment failure has no invented source location' {
    $items = @(Get-CompilerDiagnostics -Text 'Platform Win64 is not a valid platform to build. Check that the SDK is installed properly.')
    Assert-True ($items.Count -eq 1 -and $items[0].severity -eq 'error') 'Environment failure missing'
    Assert-True ($null -eq $items[0].file -and $null -eq $items[0].line) 'Environment failure has an invented source location'
}
Check 'Unreal .NET Framework SDK prerequisite is reported without a source location' {
    $items = @(Get-CompilerDiagnostics -Text "Unable to instantiate module 'SwarmInterface': Could not find NetFxSDK install dir; this will prevent SwarmInterface from installing.")
    Assert-True ($items.Count -eq 1 -and $items[0].severity -eq 'error' -and $null -eq $items[0].file -and $null -eq $items[0].line) 'NetFxSDK prerequisite was lost or assigned an invented line'
}
Check 'Diagnostic CLI writes valid JSON' {
    $log = Join-Path $runRoot 'compiler.log'
    $json = Join-Path $runRoot 'compiler.json'
    [IO.File]::WriteAllText($log, 'Actor.cpp(3): error C2001: example', $utf8)
    $null = & $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'Get-CppDiagnostics.ps1') -LogPath $log -OutputPath $json
    Assert-True ($LASTEXITCODE -eq 0) 'Diagnostic CLI failed'
    $data = [IO.File]::ReadAllText($json) | ConvertFrom-Json
    Assert-True ($data.error_count -eq 1 -and $data.diagnostics[0].line -eq 3) 'Wrong JSON result'
}
Check 'Diagnostic CLI reports missing log' {
    $previousPreference = $ErrorActionPreference
    try {
        # Windows PowerShell 5.1 turns redirected native stderr into ErrorRecords.
        # This test deliberately expects a failing child, then checks its exit code.
        $ErrorActionPreference = 'Continue'
        $null = & $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'Get-CppDiagnostics.ps1') -LogPath (Join-Path $runRoot 'absent.log') 2>&1
        $childCode = $LASTEXITCODE
    } finally { $ErrorActionPreference = $previousPreference }
    Assert-True ($childCode -ne 0) 'Missing file falsely accepted'
}
Check 'Missing engine with default plugin path produces a prerequisite report' {
    $reportRoot = Join-Path $runRoot 'MissingEngineReports'
    $null = & $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'BuildPlugin.ps1') -EngineRoot (Join-Path $runRoot 'AbsentEngine') -PackagePath (Join-Path $runRoot 'UnusedPackage') -ReportRoot $reportRoot
    Assert-True ($LASTEXITCODE -eq 2) 'Missing engine/default path not handled'
    $reportFile = @(Get-ChildItem -LiteralPath $reportRoot -Recurse -Filter build-result.json)[0].FullName
    $data = [IO.File]::ReadAllText($reportFile) | ConvertFrom-Json
    Assert-True ($data.status -eq 'prerequisite_missing' -and $null -eq $data.process_exit_code) 'False compilation claim'
    Assert-True (Test-Path -LiteralPath $data.plugin_path -PathType Leaf) 'Default plugin descriptor path is invalid'
}
$successBody = @'
set "source=%~2"
set "source=%source:~8%"
set "package=%~3"
set "package=%package:~9%"
mkdir "%package%\Binaries\Win64"
copy /y "%source%" "%package%\UnrealClaude.uplugin" >nul
echo fixture>"%package%\Binaries\Win64\UnrealEditor-UnrealClaude.dll"
exit /b 0
'@
Check 'Build wrapper accepts fresh fixture artifacts and paths with spaces' {
    $run = Invoke-Fixture 'success' $successBody
    Assert-True ($run.code -eq 0 -and $run.report.status -eq 'passed' -and $run.report.artifacts_verified) $run.output
}
Check 'Build wrapper preserves failed process exit code' {
    $run = Invoke-Fixture 'failure' "echo C:\Game\Actor.cpp(6): error C2065: undeclared identifier`r`nexit /b 7"
    Assert-True ($run.code -eq 7 -and $run.report.process_exit_code -eq 7) $run.output
    Assert-True ($run.report.errors.Count -eq 1 -and $run.report.errors[0].line -eq 6) 'Compiler error missing from build report'
}
Check 'Build wrapper rejects zero exit with compiler error' {
    $run = Invoke-Fixture 'false-success' "echo Actor.cpp(6): error C2065: failure`r`nexit /b 0"
    Assert-True ($run.code -ne 0 -and $run.report.status -eq 'failed') 'False success accepted'
}
Check 'Build wrapper rejects missing output artifacts' {
    $run = Invoke-Fixture 'missing-artifacts' 'exit /b 0'
    Assert-True ($run.code -ne 0 -and -not $run.report.artifacts_verified) 'Missing package accepted'
}
Check 'Build wrapper never removes an existing output' {
    $run = Invoke-Fixture 'existing-output' $successBody 10 $true
    Assert-True ($run.code -ne 0 -and $null -eq $run.report.process_exit_code) 'Existing output accepted'
    Assert-True ([IO.File]::ReadAllText((Join-Path $run.package 'keep.txt')) -eq 'preserve') 'Existing output damaged'
}
Check 'Build wrapper times out its own child tree' {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $run = Invoke-Fixture 'timeout' ('"' + $shell + '" -NoProfile -Command "Start-Sleep -Seconds 10"' + "`r`nexit /b 0") 1
    Assert-True ($run.code -eq 124 -and $run.report.status -eq 'failed') $run.output
    Assert-True ($run.report.termination_exit_code -eq 0 -and $timer.Elapsed.TotalSeconds -lt 6) ('Timeout did not stop the fixture promptly: ' + $run.report.termination_message)
}

$failed = @($results | Where-Object passed -eq $false).Count
$summary = [ordered]@{
    scope = 'Offline parser/process-fixture tests. No Unreal Engine compilation or editor execution.'
    powershell_version = $PSVersionTable.PSVersion.ToString()
    passed = $results.Count - $failed; failed = $failed; tests = @($results.ToArray())
}
$reportPath = Join-Path $runRoot 'offline-results.json'
[IO.File]::WriteAllText($reportPath, ($summary | ConvertTo-Json -Depth 8), $utf8)
Write-Output ('OFFLINE_REPORT=' + $reportPath)
Write-Output ('PASSED=' + $summary.passed + '; FAILED=' + $failed)
if ($failed) { exit 1 }
exit 0
