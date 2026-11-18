# Copyright Natali Caggiano. MIT license; fork additions (lot 15).
# Mesure de performance dans le jeu empaqueté (compagnon UnrealClaudeTestRuntime,
# mode -GameBench). Lance le jeu, attend son rapport JSON (mêmes champs que
# benchmark_scene), l'écrit dans result.json et affiche la conclusion. N'arrête que
# le processus qu'il a lancé.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Executable,
    [Parameter(Mandatory=$true)][ValidatePattern('^/Game/[A-Za-z0-9_/]+$')][string]$Map,
    [ValidateRange(1,120)][double]$Seconds=20,
    [ValidateRange(1,30)][double]$WarmupSeconds=5,
    [ValidateRange(1,10)][int]$Runs=3,
    [ValidateRange(320,7680)][int]$Width=1920,
    [ValidateRange(240,4320)][int]$Height=1080,
    [ValidateSet('','bas','moyen','haut','epique','cinematique')][string]$Quality='',
    [string]$PathFile='',
    [switch]$Fullscreen,
    [switch]$StatUnit,
    # Trace Unreal Insights (cpu, gpu, frame) écrite à côté du rapport.
    [switch]$Trace,
    [ValidateRange(-1,7)][int]$GraphicsAdapter=-1,
    [ValidateRange(0,7200)][int]$TimeoutSeconds=0,
    [string]$ReportRoot=''
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'UnrealProcess.psm1') -Force
if(-not $ReportRoot){$ReportRoot=Join-Path $PSScriptRoot '..\TestResults'}
$run=Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('game-bench-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
[IO.Directory]::CreateDirectory($run)|Out-Null
$runtime=Join-Path $run 'bench.json';$path=Join-Path $run 'result.json'
$utf8=New-Object Text.UTF8Encoding($false)
$inv=[Globalization.CultureInfo]::InvariantCulture
$report=[ordered]@{schema_version=1;status='precondition_failed';exit_code=2;map=$Map;process=$null;runtime=$null;message=''}
try{
    $Executable=[IO.Path]::GetFullPath($Executable)
    if(-not (Test-Path -LiteralPath $Executable -PathType Leaf) -or [IO.Path]::GetExtension($Executable) -ne '.exe'){throw 'Un .exe de jeu empaqueté existant est exigé.'}
    if([IO.Path]::GetFileName($Executable) -like 'UnrealEditor*'){throw "L'éditeur n'est pas un jeu empaqueté : utiliser benchmark_scene (target editor)."}
    $expected=15+$WarmupSeconds+30+$Seconds*$Runs  # +30 s : le préchauffage peut attendre la stabilité
    $gameTimeout=[Math]::Max(60,[int][Math]::Ceiling($expected*2))
    if($TimeoutSeconds -eq 0){$TimeoutSeconds=$gameTimeout+60}
    if($TimeoutSeconds -le $gameTimeout){throw 'TimeoutSeconds doit dépasser le délai du jeu (environ deux fois la durée attendue).'}
    $arguments=@($Map,('-GameBench='+$Seconds.ToString('R',$inv)),('-GameBenchWarmup='+$WarmupSeconds.ToString('R',$inv)),('-GameBenchRuns='+$Runs),
        ('-GameBenchReport='+$runtime),('-GameBenchTimeout='+$gameTimeout),('-ResX='+$Width),('-ResY='+$Height),'-nosplash','-nop4','-unattended','-stdout','-FullStdOutLogOutput')
    $arguments+= $(if($Fullscreen){'-fullscreen'}else{'-windowed'})
    if($Quality){$arguments+=('-GameBenchQuality='+$Quality)}
    if($PathFile){$PathFile=(Resolve-Path -LiteralPath $PathFile).Path;$arguments+=('-GameBenchPath='+$PathFile)}
    if($StatUnit){$arguments+='-GameBenchStatUnit'}
    if($Trace){$traceFile=Join-Path $run 'trace.utrace';$arguments+=@('-trace=default,gpu,frame',('-tracefile='+$traceFile));$report.trace_file=$traceFile}
    if($GraphicsAdapter -ge 0){$arguments+=('-graphicsadapter='+$GraphicsAdapter);$report.graphics_adapter=$GraphicsAdapter}
    $report.status='failed';$report.exit_code=1;$started=[DateTime]::UtcNow
    $process=Invoke-UnrealProcess -Executable $Executable -Arguments $arguments -WorkingDirectory (Split-Path -Parent $Executable) -TimeoutSeconds $TimeoutSeconds
    $report.process=$process
    [IO.File]::WriteAllText((Join-Path $run 'game.log'),($process.stdout+"`n"+$process.stderr),$utf8)
    if($process.timed_out){$report.exit_code=124;throw 'Le jeu a dépassé son délai : seul ce processus a été arrêté.'}
    # With an Insights trace, the engine crashes during its final shutdown, after "Exiting",
    # and returns 777003 (CrashReporterCrashed): seen in 5.8.4 also without -GameBench
    # (docs/LOT15_RESULTATS.md). Accepted only in that exact case, with a warning.
    $traceShutdownCrash=$Trace -and $process.exit_code -eq 777003
    if($traceShutdownCrash){$report.warning="Code 777003 à l'arrêt avec la trace Insights (plantage du moteur après 'Exiting', aussi sans GameBench) : rapport et trace vérifiés à part."}
    elseif($process.exit_code -ne 0){$report.exit_code=$process.exit_code}
    if(-not (Test-Path -LiteralPath $runtime -PathType Leaf)){$report.exit_code=3;throw "Aucun rapport du jeu : la sortie du processus seule ne suffit pas."}
    $item=Get-Item -LiteralPath $runtime
    if($item.Length -gt 64MB -or $item.LastWriteTimeUtc -lt $started.AddSeconds(-2)){$report.exit_code=3;throw 'Rapport du jeu trop gros ou périmé.'}
    $r=[IO.File]::ReadAllText($runtime)|ConvertFrom-Json;$report.runtime=$r
    if($r.target -ne 'package' -or $r.passed -isnot [bool]){$report.exit_code=3;throw "Le rapport ne vient pas du mode GameBench."}
    if(($process.exit_code -ne 0 -and -not $traceShutdownCrash) -or -not $r.passed){throw ('Mesure échouée : '+$r.message)}
    if($traceShutdownCrash -and -not (Test-Path -LiteralPath $traceFile -PathType Leaf)){throw 'Trace Insights absente.'}
    $report.status='passed';$report.exit_code=0
    $report.message=$r.limited_by.line
}catch{$report.message=$_.Exception.Message}
[IO.File]::WriteAllText($path,($report|ConvertTo-Json -Depth 30),$utf8)
Write-Output ('GAME_BENCH_REPORT='+$path)
if($report.runtime -and $report.runtime.frame_ms -and $report.runtime.frame_ms.available){
    $f=$report.runtime.frame_ms
    Write-Output ('Image : médiane {0:N2} ms, p95 {1:N2} ms, p99 {2:N2} ms ({3} passages, fenêtre {4}x{5} {6}, qualité {7})' -f $f.median,$f.p95,$f.p99,$report.runtime.run_count,$report.runtime.window.width,$report.runtime.window.height,$report.runtime.window.mode,$report.runtime.quality.applied.name)
}
Write-Output $report.message
if($report.Contains("warning")){Write-Output ("Avertissement : "+$report.warning)}
exit $report.exit_code
