# Copyright Natali Caggiano. MIT license; fork additions.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$EngineRoot,
    [Parameter(Mandatory=$true)][string]$ProjectPath,
    [Parameter(Mandatory=$true)][string]$ArchivePath,
    [Parameter(Mandatory=$true)][string[]]$Maps,
    [ValidateSet('Development','Test','Shipping')][string]$Configuration='Development',
    [string]$ReportRoot='',
    [ValidateRange(1,86400)][int]$TimeoutSeconds=7200,
    # Explicit, closed choice: the engine found under EngineRoot must match exactly.
    [ValidateSet('5.7.4','5.8.4')][string]$ExpectedEngineVersion='5.7.4'
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'UnrealProcess.psm1') -Force
Import-Module (Join-Path $PSScriptRoot 'CompilerDiagnostics.psm1') -Force
if(-not $ReportRoot) { $ReportRoot=Join-Path $PSScriptRoot '..\TestResults' }
$run=Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('game-build-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
[IO.Directory]::CreateDirectory($run)|Out-Null
$log=Join-Path $run 'build.log'; $reportPath=Join-Path $run 'build-result.json'
$result=[ordered]@{schema_version=1;status='precondition_failed';exit_code=2;engine_version=$null;process=$null;diagnostics=@();artifacts=@();message='';configuration=$Configuration}
$utf8=New-Object Text.UTF8Encoding($false)
try {
    $EngineRoot=[IO.Path]::GetFullPath($EngineRoot).TrimEnd('\')
    $ProjectPath=[IO.Path]::GetFullPath($ProjectPath)
    $ArchivePath=[IO.Path]::GetFullPath($ArchivePath).TrimEnd('\')
    if(-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf) -or [IO.Path]::GetExtension($ProjectPath) -ne '.uproject') { throw 'ProjectPath must name an existing .uproject.' }
    $version=[IO.File]::ReadAllText((Join-Path $EngineRoot 'Engine\Build\Build.version'))|ConvertFrom-Json
    $result.engine_version='{0}.{1}.{2}' -f $version.MajorVersion,$version.MinorVersion,$version.PatchVersion
    if($result.engine_version -ne $ExpectedEngineVersion) { throw ('This runner was asked for UE '+$ExpectedEngineVersion+' but found '+$result.engine_version+'.') }
    $uat=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
    if(-not (Test-Path -LiteralPath $uat -PathType Leaf)) { throw 'RunUAT.bat is missing.' }
    if(Test-Path -LiteralPath $ArchivePath) { throw 'ArchivePath must be a new directory; no previous package will be removed.' }
    foreach($protected in @($EngineRoot,(Split-Path -Parent $ProjectPath),(Split-Path -Parent $PSScriptRoot))) {
        if($ArchivePath.Equals($protected,[StringComparison]::OrdinalIgnoreCase) -or $ArchivePath.StartsWith($protected.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)) { throw 'ArchivePath must be outside engine, project and fork sources.' }
    }
    if($Maps.Count -eq 0) { throw 'At least one explicit /Game map is required.' }
    foreach($map in $Maps) { if($map -notmatch '^/Game/[A-Za-z0-9_/]+$') { throw 'Maps must be literal /Game package paths without options or shell characters.' } }
    $arguments=@('BuildCookRun',('-project='+$ProjectPath),'-nop4','-platform=Win64',('-clientconfig='+$Configuration),'-build','-cook','-stage','-pak','-iostore','-package','-archive',('-archivedirectory='+$ArchivePath),('-map='+($Maps -join '+')),'-unattended','-utf8output')
    $result.status='failed';$result.exit_code=1
    $process=Invoke-UnrealProcess -Executable $uat -Arguments $arguments -WorkingDirectory (Split-Path -Parent $ProjectPath) -TimeoutSeconds $TimeoutSeconds -Batch
    $result.process=$process
    $text=$process.stdout+"`n"+$process.stderr
    [IO.File]::WriteAllText($log,$text,$utf8)
    $result.diagnostics=@(Get-CompilerDiagnostics -Text $text)
    if($process.timed_out) {$result.exit_code=124;throw 'BuildCookRun exceeded its deadline.'}
    if(-not $process.capture_complete) {throw 'Build output capture did not complete.'}
    if($process.exit_code -ne 0) {$result.exit_code=$process.exit_code;throw ('BuildCookRun returned '+$process.exit_code)}
    if(@($result.diagnostics|Where-Object severity -eq 'error').Count -gt 0) {throw 'Compiler diagnostics contain an error despite process exit zero.'}
    $name=[IO.Path]::GetFileNameWithoutExtension($ProjectPath)
    $exe=Join-Path $ArchivePath ('Windows\'+$name+'.exe')
    if(-not (Test-Path -LiteralPath $exe -PathType Leaf) -or (Get-Item -LiteralPath $exe).Length -eq 0) {throw ('Packaged game launcher missing or empty: '+$exe)}
    $paks=Join-Path $ArchivePath ('Windows\'+$name+'\Content\Paks')
    $data=@(Get-ChildItem -LiteralPath $paks -File -ErrorAction SilentlyContinue | Where-Object {$_.Extension -in @('.pak','.utoc','.ucas') -and $_.Length -gt 0})
    if(@($data|Where-Object Extension -eq '.utoc').Count -eq 0 -or @($data|Where-Object Extension -eq '.ucas').Count -eq 0) {throw 'IoStore package data is incomplete (nonempty .utoc and .ucas required).'}
    $result.artifacts=@(@(Get-Item -LiteralPath $exe)+$data | ForEach-Object {[ordered]@{path=$_.FullName;bytes=$_.Length}})
    $result.status='passed';$result.exit_code=0;$result.message='BuildCookRun returned zero and fresh launcher/IoStore data were found. Launch and game tests remain separate checks.'
} catch { $result.message=$_.Exception.Message }
[IO.File]::WriteAllText($reportPath,($result|ConvertTo-Json -Depth 12),$utf8)
Write-Output ('BUILD_GAME_REPORT='+$reportPath)
Write-Output $result.message
exit $result.exit_code
