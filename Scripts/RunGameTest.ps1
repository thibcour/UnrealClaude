# Copyright Natali Caggiano. MIT license; fork additions.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Executable,
    [Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9_.]{1,128}$')][string]$Scenario,
    [Parameter(Mandatory=$true)][ValidatePattern('^/Game/[A-Za-z0-9_/]+$')][string]$Map,
    [string]$ProjectPath='',
    [int]$Seed=7031,
    [ValidateRange(0.01,16.0)][double]$SimSpeed=1,
    [ValidateRange(2,3600)][int]$TimeoutSeconds=120,
    # Game-side deadline, counted only after engine start-up. 0 = automatic margin
    # (a quarter of TimeoutSeconds, 1..30 s) so the game reports 124 itself before
    # the wrapper has to kill it.
    [ValidateRange(0,3599)][int]$GameTimeoutSeconds=0,
    [string]$ReportRoot='',
    [switch]$WithRendering,
    # Optional GPU index for -graphicsadapter (e.g. an integrated GPU); requires -WithRendering.
    [ValidateRange(-1,7)][int]$GraphicsAdapter=-1,
    # Lot 16: JSON steps for the built-in scenario UC.Input (simulated input), passed as -GameTestInput=.
    [string]$InputFile='',
    # Lot 16 (Q11): JSON views for the built-in scenario UC.Capture (screenshots), passed as -GameTestCapture=.
    [string]$CaptureFile='',
    # Lot 17: fixed window size (with -WithRendering), so captures and UI scaling repeat exactly.
    [ValidateRange(0,7680)][int]$WindowWidth=0,
    [ValidateRange(0,4320)][int]$WindowHeight=0
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'UnrealProcess.psm1') -Force
if(-not $ReportRoot){$ReportRoot=Join-Path $PSScriptRoot '..\TestResults'}
$run=Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('game-test-'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($run)|Out-Null
$runtime=Join-Path $run 'runtime.json';$path=Join-Path $run 'result.json'
$utf8=New-Object Text.UTF8Encoding($false)
$report=[ordered]@{schema_version=1;status='precondition_failed';exit_code=2;scenario=$Scenario;seed=$Seed;process=$null;runtime=$null;message=''}
try{
    $Executable=[IO.Path]::GetFullPath($Executable)
    if(-not (Test-Path -LiteralPath $Executable -PathType Leaf) -or [IO.Path]::GetExtension($Executable) -ne '.exe'){throw 'An existing packaged game or UnrealEditor-Cmd executable is required.'}
    if([double]::IsNaN($SimSpeed) -or [double]::IsInfinity($SimSpeed)){throw 'SimSpeed must be finite.'}
    if($GameTimeoutSeconds -eq 0){$GameTimeoutSeconds=$TimeoutSeconds-[Math]::Max(1,[Math]::Min(30,[int][Math]::Floor($TimeoutSeconds/4)))}
    if($GameTimeoutSeconds -lt 1 -or $GameTimeoutSeconds -ge $TimeoutSeconds){throw 'GameTimeoutSeconds must be at least 1 and below TimeoutSeconds.'}
    $arguments=@()
    if($ProjectPath){$ProjectPath=(Resolve-Path -LiteralPath $ProjectPath).Path;if([IO.Path]::GetExtension($ProjectPath) -ne '.uproject'){throw 'ProjectPath must be a .uproject.'};$arguments+=@($ProjectPath,$Map,'-game')}
    else{$arguments+=$Map}
    $arguments+=@(('-GameTest='+$Scenario),('-Seed='+$Seed),('-SimSpeed='+$SimSpeed.ToString('R',[Globalization.CultureInfo]::InvariantCulture)),('-GameTestTimeout='+$GameTimeoutSeconds),('-GameTestReport='+$runtime),'-unattended','-nosplash','-nop4','-stdout','-FullStdOutLogOutput')
    if($InputFile){$InputFile=(Resolve-Path -LiteralPath $InputFile).Path;$arguments+=('-GameTestInput='+$InputFile);$report.input_file=$InputFile}
    if($CaptureFile){$CaptureFile=(Resolve-Path -LiteralPath $CaptureFile).Path;$arguments+=('-GameTestCapture='+$CaptureFile);$report.capture_file=$CaptureFile}
    if(-not $WithRendering){$arguments+='-nullrhi'}
    if($WindowWidth -gt 0 -and $WindowHeight -gt 0){$arguments+=@('-windowed',('-ResX='+$WindowWidth),('-ResY='+$WindowHeight));$report.window="$($WindowWidth)x$($WindowHeight)"}
    if($GraphicsAdapter -ge 0){if(-not $WithRendering){throw 'GraphicsAdapter requires -WithRendering.'};$arguments+=('-graphicsadapter='+$GraphicsAdapter);$report.graphics_adapter=$GraphicsAdapter}
    $report.status='failed';$report.exit_code=1;$started=[DateTime]::UtcNow
    $process=Invoke-UnrealProcess -Executable $Executable -Arguments $arguments -WorkingDirectory (Split-Path -Parent $Executable) -TimeoutSeconds $TimeoutSeconds
    $report.process=$process
    [IO.File]::WriteAllText((Join-Path $run 'game.log'),($process.stdout+"`n"+$process.stderr),$utf8)
    if($process.timed_out){$report.exit_code=124;throw 'GameTest process exceeded its deadline.'}
    if(-not $process.capture_complete){throw 'GameTest output capture was incomplete.'}
    if($process.exit_code -ne 0){$report.exit_code=$process.exit_code}
    if(-not (Test-Path -LiteralPath $runtime -PathType Leaf)){$report.exit_code=3;throw 'No fresh runtime report; process exit alone is insufficient.'}
    $item=Get-Item -LiteralPath $runtime
    if($item.Length -gt 1MB -or $item.LastWriteTimeUtc -lt $started.AddSeconds(-2)){$report.exit_code=3;throw 'Runtime report is oversized or stale.'}
    $r=[IO.File]::ReadAllText($runtime)|ConvertFrom-Json;$report.runtime=$r
    if($r.schema_version -ne 1 -or $r.scenario -cne $Scenario -or $r.seed -ne $Seed -or $r.passed -isnot [bool]){$report.exit_code=3;throw 'Runtime report does not match the requested scenario and seed.'}
    if($process.exit_code -ne 0 -or -not $r.passed -or $r.exit_code -ne 0){throw ('Scenario failed: '+$r.detail)}
    $report.status='passed';$report.exit_code=0;$report.message='Runtime report and process exit agree on success.'
}catch{$report.message=$_.Exception.Message}
[IO.File]::WriteAllText($path,($report|ConvertTo-Json -Depth 14),$utf8)
Write-Output ('GAME_TEST_REPORT='+$path);Write-Output $report.message
exit $report.exit_code
