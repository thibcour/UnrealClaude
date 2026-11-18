<#
.SYNOPSIS
  Vérifie le projet dans l'ordre : compilation C++, tests Automation, scénarios GameTest.
  Affiche un verdict unique : RÉUSSI ou ÉCHEC, avec le détail de chaque étape.

.DESCRIPTION
  À placer dans <projet>\Scripts\tests.ps1. Ne modifie pas le projet, ne télécharge rien,
  n'arrête que les processus qu'il a lui-même lancés (en cas de délai dépassé).
  Rapports et journaux : <projet>\Saved\Tests\<date>\.

  - Compilation : seulement si le projet a un dossier Source (sinon « sautée »).
  - Automation : tests dont le nom commence par -TestPrefix (par défaut le nom du projet
    suivi d'un point). Aucun test trouvé = ÉCHEC (pas de faux succès).
  - GameTest : chaque scénario de -Scenarios est joué en mode -game sur -Map avec le
    compagnon UnrealClaudeTestRuntime. Sans -Scenarios, l'étape est « non configurée ».

.EXAMPLE
  .\Scripts\tests.ps1
  .\Scripts\tests.ps1 -TestPrefix MonJeu. -Map /Game/Maps/Niveau1 -Scenarios Partie.Simple,Sauvegarde
#>
[CmdletBinding()]
param(
    [string]$TestPrefix = '',
    [string]$Map = '',
    [string[]]$Scenarios = @(),
    [ValidateSet('', '5.7', '5.8')][string]$Engine = '',
    [string]$EngineRoot = '',
    [int]$Seed = 7031,
    [ValidateRange(30, 7200)][int]$TimeoutSeconds = 900,
    [ValidateRange(10, 3600)][int]$ScenarioTimeoutSeconds = 120
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$projectDir = Split-Path -Parent $PSScriptRoot
$uprojectFile = @(Get-ChildItem -LiteralPath $projectDir -Filter *.uproject -File)
if ($uprojectFile.Count -ne 1) { Write-Output ('ÉCHEC : un seul fichier .uproject attendu dans ' + $projectDir); exit 1 }
$uprojectFile = $uprojectFile[0].FullName
$name = [IO.Path]::GetFileNameWithoutExtension($uprojectFile)
if (-not $TestPrefix) { $TestPrefix = $name + '.' }
$run = Join-Path $projectDir ('Saved\Tests\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force -Path $run | Out-Null
$steps = New-Object System.Collections.Generic.List[object]
function Add-Step([string]$Name, [string]$Status, [string]$Detail) { $steps.Add([pscustomobject]@{ Etape = $Name; Statut = $Status; Detail = $Detail }); Write-Output ('{0,-11} {1} : {2}' -f $Status, $Name, $Detail) }

function Invoke-Owned([string]$Exe, [string[]]$Arguments, [int]$Timeout, [string]$Log) {
    # Lance un processus, garde sa sortie dans $Log et n'arrête que lui (et ses enfants) au délai.
    $quoted = $Arguments | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ } }
    $p = Start-Process -FilePath $Exe -ArgumentList ($quoted -join ' ') -NoNewWindow -PassThru -RedirectStandardOutput $Log -RedirectStandardError ($Log + '.err')
    $null = $p.Handle  # Windows PowerShell 5.1 : sans cela ExitCode reste vide
    if (-not $p.WaitForExit($Timeout * 1000)) {
        & "$env:SystemRoot\System32\taskkill.exe" /PID $p.Id /T /F 2>$null | Out-Null
        return [pscustomobject]@{ Code = 124; TimedOut = $true }
    }
    return [pscustomobject]@{ Code = $p.ExitCode; TimedOut = $false }
}

# --- Moteur ------------------------------------------------------------------------------
$uproject = Get-Content -LiteralPath $uprojectFile -Raw | ConvertFrom-Json
if (-not $Engine -and $uproject.PSObject.Properties['EngineAssociation']) { $Engine = [string]$uproject.EngineAssociation }
if (-not $EngineRoot) { $EngineRoot = Join-Path $env:ProgramFiles ('Epic Games\UE_' + $Engine) }
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$buildBat = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if (-not (Test-Path -LiteralPath $editor)) { Write-Output ('ÉCHEC : moteur introuvable (' + $EngineRoot + '). Indiquer -EngineRoot.'); exit 1 }
Write-Output ('Projet : ' + $uprojectFile)
Write-Output ('Moteur : ' + $EngineRoot)
Write-Output ('Rapports : ' + $run)
Write-Output ''

# --- 1. Compilation C++ ---------------------------------------------------------------------
if (-not (Test-Path -LiteralPath (Join-Path $projectDir 'Source'))) { Add-Step 'Compilation C++' 'SAUTÉE' 'projet sans dossier Source' }
else {
    $r = Invoke-Owned $buildBat @(($name + 'Editor'), 'Win64', 'Development', ('-Project=' + $uprojectFile), '-WaitMutex', '-NoHotReloadFromIDE', '-NoLiveCoding') $TimeoutSeconds (Join-Path $run 'compilation.log')
    if ($r.Code -eq 0) { Add-Step 'Compilation C++' 'OK' ('cible ' + $name + 'Editor compilée') }
    else { Add-Step 'Compilation C++' 'ÉCHEC' ('code ' + $r.Code + $(if ($r.TimedOut) { ' (délai dépassé)' } else { '' }) + ', voir compilation.log') }
}

# --- 2. Tests Automation ----------------------------------------------------------------------
$compileFailed = @($steps | Where-Object { $_.Statut -eq 'ÉCHEC' }).Count -gt 0
if ($compileFailed) { Add-Step 'Tests Automation' 'NON LANCÉ' 'la compilation a échoué' }
else {
    $export = Join-Path $run 'automation'
    $r = Invoke-Owned $editor @($uprojectFile, ('-ExecCmds=Automation RunTests ' + $TestPrefix), '-TestExit=Automation Test Queue Empty', ('-ReportExportPath=' + $export), '-unattended', '-nullrhi', '-nosplash', '-nop4', '-stdout') $TimeoutSeconds (Join-Path $run 'automation.log')
    $index = Join-Path $export 'index.json'
    if ($r.TimedOut) { Add-Step 'Tests Automation' 'ÉCHEC' 'délai dépassé' }
    elseif (-not (Test-Path -LiteralPath $index) -and $r.Code -eq 0) { Add-Step 'Tests Automation' 'ÉCHEC' ('aucun test trouvé pour le préfixe « ' + $TestPrefix + ' » (Unreal ne produit alors pas de rapport) : en écrire, ou indiquer -TestPrefix') }
    elseif (-not (Test-Path -LiteralPath $index)) { Add-Step 'Tests Automation' 'ÉCHEC' ('aucun rapport produit (code ' + $r.Code + '), voir automation.log') }
    else {
        $doc = Get-Content -LiteralPath $index -Raw | ConvertFrom-Json
        $tests = @($doc.tests | Where-Object { $_.fullTestPath -like ($TestPrefix + '*') })
        $bad = @($tests | Where-Object { $_.state -notin @('Success', 'SuccessWithWarnings') })
        if ($tests.Count -eq 0) { Add-Step 'Tests Automation' 'ÉCHEC' ('aucun test trouvé pour le préfixe « ' + $TestPrefix + ' » (en écrire, ou indiquer -TestPrefix)') }
        elseif ($bad.Count -gt 0) { Add-Step 'Tests Automation' 'ÉCHEC' ([string]$bad.Count + ' échoué(s) sur ' + $tests.Count + ' : ' + (($bad | Select-Object -First 5 | ForEach-Object { $_.fullTestPath }) -join ', ')) }
        else { Add-Step 'Tests Automation' 'OK' ([string]$tests.Count + ' test(s) réussi(s) pour « ' + $TestPrefix + ' »') }
    }
}

# --- 3. Scénarios GameTest (éditeur en mode -game) ------------------------------------------
$Scenarios = @($Scenarios | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($Scenarios.Count -eq 0) { Add-Step 'GameTest éditeur' 'NON CONFIGURÉ' 'indiquer -Map et -Scenarios pour jouer les scénarios du jeu' }
elseif (-not $Map) { Add-Step 'GameTest éditeur' 'ÉCHEC' 'des scénarios sont demandés mais -Map manque' }
elseif ($compileFailed) { Add-Step 'GameTest éditeur' 'NON LANCÉ' 'la compilation a échoué' }
else {
    foreach ($scenario in $Scenarios) {
        $report = Join-Path $run ('gametest-' + $scenario + '.json')
        $r = Invoke-Owned $editor @($uprojectFile, $Map, '-game', ('-GameTest=' + $scenario), ('-Seed=' + $Seed), ('-GameTestTimeout=' + [Math]::Max(5, $ScenarioTimeoutSeconds - 15)), ('-GameTestReport=' + $report), '-unattended', '-nullrhi', '-nosplash', '-nop4', '-stdout') $ScenarioTimeoutSeconds (Join-Path $run ('gametest-' + $scenario + '.log'))
        $ok = $false; $detail = ''
        if ($r.TimedOut) { $detail = 'délai dépassé (processus arrêté)' }
        elseif (-not (Test-Path -LiteralPath $report)) { $detail = 'aucun rapport du jeu (compagnon UnrealClaudeTestRuntime absent ou scénario non lancé), code ' + $r.Code }
        else {
            $g = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
            $ok = ($r.Code -eq 0 -and $g.passed -eq $true -and $g.scenario -eq $scenario)
            $detail = 'code ' + $r.Code + ', ' + $g.detail
        }
        Add-Step ('GameTest ' + $scenario) $(if ($ok) { 'OK' } else { 'ÉCHEC' }) $detail
    }
}

# --- Verdict ---------------------------------------------------------------------------------
$failed = @($steps | Where-Object { $_.Statut -in @('ÉCHEC', 'NON LANCÉ') })
$steps | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $run 'verdict.json') -Encoding UTF8
Write-Output ''
if ($failed.Count -eq 0) { Write-Output 'VERDICT : RÉUSSI'; exit 0 }
Write-Output ('VERDICT : ÉCHEC (' + $failed.Count + ' étape(s) : ' + (($failed | ForEach-Object { $_.Etape }) -join ', ') + ')'); exit 1
