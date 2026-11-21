# Copyright Natali Caggiano. MIT license; fork additions (lots 17-18).
<#
.SYNOPSIS
  Teste le jeu empaqueté en une commande : partie, vérification, captures, comparaison
  avec les images de référence, mesure de performance et historique, avec un verdict.

.DESCRIPTION
  Depuis le lot 18, ce script appelle Scripts\RunGameScenario.mjs (Node), le même code que le
  pont MCP (unreal_ue {domain:"gametest", operation:"scenario"}) : un seul comportement.

  Le scénario est un fichier JSON (schéma unrealclaude.game_scenario) :
    { "name": "poser-une-sphere", "map": "/Game/Maps/InputTest",
      "steps": [ ...étapes d'entrée, comme UC.Input... ], "settle_seconds": 1,
      "expect": { "tag": "UCInputPlaced", "count": 1 },
      "captures": [ {"name": "ecran", "screen": true}, {"name": "dessus", "position": [x,y,z], "target": [x,y,z], "fov": 60} ],
      "width": 960, "height": 540,          (taille des captures de caméra)
      "window": [1280, 720],                (fenêtre du jeu, identique à chaque passage ; défaut 1280 x 720)
      "bench": { "seconds": 10, "runs": 3, "quality": "epique", "warmup_seconds": 5 },
      "tolerance": { "changed_blocks_percent": 0.5, "performance_percent": 10 },
      "comment": "texte libre" }
  Un champ inconnu est signalé par un avertissement et ignoré.

  1. Le jeu est lancé (scénario GameTest UC.Capture) : étapes, résultat attendu, captures.
  2. Chaque capture est comparée à sa référence (<références>\<nom>.png, avec sa signature de
     machine <nom>.png.signature.json). Sans référence, la capture devient la référence, mais
     seulement si la partie a réussi. Une référence d'une autre machine (carte graphique, pilote,
     qualité, taille) donne « référence d'une autre machine » ; -AddMachineBaseline crée celles de
     cette machine (<références>\machines\<clé>\).
  3. Si "bench" est donné et que la partie a réussi, le jeu est mesuré et la mesure ajoutée à
     l'historique ; elle ne devient la référence que si tout le passage a réussi.
  4. rapport.json et resume.txt toujours écrits. Code 0 réussi, 1 test en échec, 2 scénario,
     exécutable ou outil invalide. Seul le processus du jeu lancé ici est arrêté.

.EXAMPLE
  .\Scripts\RunGameScenario.ps1 -Scenario .\Scenarios\poser.json -Executable D:\Builds\MonJeu\Windows\MonJeu.exe
.EXAMPLE
  .\Scripts\RunGameScenario.ps1 -Scenario .\Scenarios\poser.json -Executable ... -UpdateBaseline -AcceptPerformance
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Scenario,
    [Parameter(Mandatory = $true)][string]$Executable,
    # Dossier des images de référence (défaut : <dossier du scénario>\<nom>.references).
    [string]$BaselineDir = '',
    # Historique des mesures (défaut : <dossier du scénario>\<nom>.performances.jsonl).
    [string]$HistoryFile = '',
    [string]$ReportRoot = '',
    # Accepte les captures de ce passage comme nouvelles références (refusé si la partie échoue).
    [switch]$UpdateBaseline,
    # Accepte la mesure de ce passage comme nouvelle référence (refusé si le passage échoue).
    [switch]$AcceptPerformance,
    # Lot 18 : crée les références de CETTE machine quand celles du dossier viennent d'une autre.
    [switch]$AddMachineBaseline,
    [switch]$SkipBench,
    # Lot 19, essai seulement : fige le jeu (debug softlock) pour vérifier le délai dépassé (code 2).
    [switch]$TestFreeze,
    [ValidateRange(30, 3600)][int]$TimeoutSeconds = 240
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) {
    # Without Node there is nothing to run: still write the report, as promised.
    $root = if ($ReportRoot) { $ReportRoot } else { Join-Path (Split-Path -Parent ([IO.Path]::GetFullPath($Scenario))) 'scenario.passages' }
    $run = Join-Path ([IO.Path]::GetFullPath($root)) ((Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [guid]::NewGuid().ToString('N').Substring(0, 6))
    New-Item -ItemType Directory -Force -Path $run | Out-Null
    $msg = 'Node.js introuvable dans le PATH (nécessaire pour lancer le scénario)'
    $rep = [ordered]@{ schema = 'unrealclaude.game_scenario_run'; schema_version = 2; file = $Scenario; executable = $Executable; run = $run; tool_errors = @($msg); problems = @(); exit_code = 2; passed = $false }
    [IO.File]::WriteAllText((Join-Path $run 'rapport.json'), ($rep | ConvertTo-Json -Depth 5), (New-Object Text.UTF8Encoding($false)))
    [IO.File]::WriteAllText((Join-Path $run 'resume.txt'), "ERREUR : $msg`r`nVERDICT : ERREUR`r`n", (New-Object Text.UTF8Encoding($true)))
    Write-Output "ERREUR : $msg"; Write-Output ('GAME_SCENARIO_REPORT=' + (Join-Path $run 'rapport.json'))
    exit 2
}
$a = @((Join-Path $PSScriptRoot 'RunGameScenario.mjs'), '--scenario', $Scenario, '--executable', $Executable, '--timeout-seconds', $TimeoutSeconds)
if ($BaselineDir) { $a += @('--baseline-dir', $BaselineDir) }
if ($HistoryFile) { $a += @('--history-file', $HistoryFile) }
if ($ReportRoot) { $a += @('--report-root', $ReportRoot) }
if ($UpdateBaseline) { $a += '--update-baseline' }
if ($AcceptPerformance) { $a += '--accept-performance' }
if ($AddMachineBaseline) { $a += '--add-machine-baseline' }
if ($SkipBench) { $a += '--skip-bench' }
if ($TestFreeze) { $a += '--test-freeze' }
# Node writes UTF-8: read it as such so accents survive in Windows PowerShell 5.1.
$previous = [Console]::OutputEncoding
try {
    [Console]::OutputEncoding = New-Object Text.UTF8Encoding($false)
    & $node @a
    $code = $LASTEXITCODE
} finally { [Console]::OutputEncoding = $previous }
exit $code
