# Copyright Natali Caggiano. MIT license; fork additions (lot 17).
<#
.SYNOPSIS
  Teste le jeu empaqueté en une commande : partie, vérification, captures, comparaison
  avec les images de référence, mesure de performance et historique, avec un verdict.

.DESCRIPTION
  Le scénario est un fichier JSON (schéma unrealclaude.game_scenario) :
    { "name": "poser-une-sphere", "map": "/Game/Maps/InputTest",
      "steps": [ ...étapes d'entrée, comme UC.Input... ], "settle_seconds": 1,
      "expect": { "tag": "UCInputPlaced", "count": 1 },
      "captures": [ {"name": "ecran", "screen": true}, {"name": "dessus", "position": [x,y,z], "target": [x,y,z]} ],
      "width": 960, "height": 540,
      "bench": { "seconds": 10, "runs": 3 },
      "tolerance": { "changed_blocks_percent": 2 } }
  1. Le jeu est lancé (scénario GameTest UC.Capture) : étapes, résultat attendu, captures.
  2. Chaque capture est comparée à sa référence (<références>\<nom>.png) par blocs ; une image
     des différences est écrite. Sans référence, la capture devient la référence.
  3. Si "bench" est donné, le jeu est mesuré (RunGameBench.ps1) et la mesure est ajoutée à
     l'historique ; verdict « plus lent » si l'écart dépasse le bruit.
  4. rapport.json et resume.txt dans le dossier du passage. Code de sortie 0 seulement si
     tout va bien. Seul le processus du jeu lancé ici est arrêté en cas de délai dépassé.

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
    # Accepte les captures de ce passage comme nouvelles références.
    [switch]$UpdateBaseline,
    # Accepte la mesure de ce passage comme nouvelle référence de performance.
    [switch]$AcceptPerformance,
    [switch]$SkipBench,
    [ValidateRange(30, 3600)][int]$TimeoutSeconds = 240
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$utf8 = New-Object Text.UTF8Encoding($false)
$problems = New-Object Collections.Generic.List[string]
$lines = New-Object Collections.Generic.List[string]
function Say([string]$t) { $lines.Add($t); Write-Output $t }

$Scenario = (Resolve-Path -LiteralPath $Scenario).Path
$spec = Get-Content -LiteralPath $Scenario -Raw -Encoding UTF8 | ConvertFrom-Json
foreach ($f in 'name', 'map', 'captures') { if (-not $spec.PSObject.Properties[$f]) { throw "Scénario incomplet : champ « $f » manquant ($Scenario)" } }
if ($spec.name -notmatch '^[A-Za-z0-9_.-]{1,64}$') { throw 'name : lettres, chiffres, point, tiret, souligné (64 au plus)' }
$dir = Split-Path -Parent $Scenario
if (-not $BaselineDir) { $BaselineDir = Join-Path $dir ($spec.name + '.references') }
if (-not $HistoryFile) { $HistoryFile = Join-Path $dir ($spec.name + '.performances.jsonl') }
if (-not $ReportRoot) { $ReportRoot = Join-Path $dir ($spec.name + '.passages') }
$run = Join-Path ([IO.Path]::GetFullPath($ReportRoot)) (Get-Date -Format 'yyyyMMdd-HHmmss')
New-Item -ItemType Directory -Force -Path $run, (Join-Path $run 'images'), (Join-Path $run 'differences'), $BaselineDir | Out-Null
$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) { throw 'Node.js introuvable dans le PATH (nécessaire pour comparer les images et tenir l''historique)' }
$report = [ordered]@{ schema = 'unrealclaude.game_scenario_run'; scenario = $spec.name; file = $Scenario; executable = $Executable; started = (Get-Date).ToString('s'); run = $run }
Say ("Scénario « {0} » ({1})" -f $spec.name, $spec.map)

# --- 1. Partie : étapes, résultat attendu, captures (UC.Capture) ---------------------------
$views = @(); $i = 0
foreach ($c in @($spec.captures)) {
    $v = [ordered]@{}; foreach ($p in $c.PSObject.Properties) { $v[$p.Name] = $p.Value }
    if (-not $v.Contains('name')) { $v['name'] = 'vue_{0:00}' -f $i }
    if ($v['name'] -notmatch '^[A-Za-z0-9_.-]{1,64}$') { throw "Nom de capture invalide : $($v['name'])" }
    $views += [pscustomobject]$v; $i++
}
$capture = [ordered]@{ views = $views; output_dir = (Join-Path $run 'images') }
foreach ($p in 'steps', 'settle_seconds', 'expect', 'width', 'height') { if ($spec.PSObject.Properties[$p]) { $capture[$p] = $spec.$p } }
$captureFile = Join-Path $run 'captures.json'
[IO.File]::WriteAllText($captureFile, ([pscustomobject]$capture | ConvertTo-Json -Depth 20), $utf8)
# Fixed game window (default 1280 x 720): the same size every run, so UI scaling and the cursor repeat.
$win = @(1280, 720); if ($spec.PSObject.Properties['window']) { $win = @([int]$spec.window[0], [int]$spec.window[1]) }
$gt = & (Join-Path $PSScriptRoot 'RunGameTest.ps1') -Executable $Executable -Scenario 'UC.Capture' -Map $spec.map -WithRendering -CaptureFile $captureFile -ReportRoot (Join-Path $run 'partie') -TimeoutSeconds $TimeoutSeconds -WindowWidth $win[0] -WindowHeight $win[1] 2>&1
$gtReport = (($gt | Select-String 'GAME_TEST_REPORT=') | Select-Object -Last 1).Line -replace '^GAME_TEST_REPORT=', ''
$game = if ($gtReport -and (Test-Path -LiteralPath $gtReport)) { [IO.File]::ReadAllText($gtReport, [Text.Encoding]::UTF8) | ConvertFrom-Json } else { $null }
$detail = $null
if ($game -and $game.runtime -and $game.runtime.detail) { try { $detail = $game.runtime.detail | ConvertFrom-Json } catch { } }
$report.game = [ordered]@{ status = $(if ($game) { $game.status } else { 'absent' }); report = $gtReport; message = $(if ($game) { $game.message } else { 'pas de rapport' }) }
if (-not $detail) { $problems.Add('partie : ' + $report.game.message); Say ('Partie : ÉCHEC — ' + $report.game.message) }
else {
    if ($detail.PSObject.Properties['expect']) {
        $e = $detail.expect; $report.expect = $e
        if ($e.passed) { Say ("Résultat attendu : {0} objet(s) « {1} », trouvé(s) {2} — OK" -f $e.expected, $e.tag, $e.found) }
        else { $problems.Add("résultat attendu : $($e.expected) objet(s) « $($e.tag) », trouvé(s) $($e.found)"); Say ("Résultat attendu : ÉCHEC — {0} attendu(s), {1} trouvé(s) ({2})" -f $e.expected, $e.found, (@($e.actors) -join ', ')) }
    }
    $uniform = @($detail.images | Where-Object { $_.uniform })
    foreach ($u in $uniform) { $problems.Add("capture « $($u.name) » uniforme (vide ou noire)"); Say "Capture « $($u.name) » : ÉCHEC — image uniforme (vide ou noire)" }
}

# --- 2. Comparaison avec les références -------------------------------------------------------
# Default tolerance: two shots of the same scene differ by 0 % of blocks (measured), a small
# object moved on a 1920x1080 screen by about 0.4 %.
$tol = 0.5; if ($spec.PSObject.Properties['tolerance'] -and $spec.tolerance.PSObject.Properties['changed_blocks_percent']) { $tol = [double]$spec.tolerance.changed_blocks_percent }
$images = @()
if ($detail) {
    foreach ($img in @($detail.images)) {
        $name = $img.name; $ref = Join-Path $BaselineDir ($name + '.png'); $row = [ordered]@{ name = $name; capture = $img.file; reference = $ref }
        if ($UpdateBaseline -or -not (Test-Path -LiteralPath $ref)) {
            $row.status = $(if (Test-Path -LiteralPath $ref) { 'référence mise à jour' } else { 'référence créée' })
            Copy-Item -LiteralPath $img.file -Destination $ref -Force
            Say "Image « $name » : $($row.status)"
        } else {
            $diff = Join-Path $run ('differences\' + $name + '.png')
            $out = & $node (Join-Path $PSScriptRoot 'CompareImages.mjs') $ref $img.file $diff $tol 2>&1 | Select-Object -Last 1
            $cmp = $null; try { $cmp = $out | ConvertFrom-Json } catch { }
            if (-not $cmp) { $row.status = 'erreur'; $problems.Add("image « $name » : comparaison impossible ($out)"); Say "Image « $name » : ERREUR — $out" }
            elseif ($cmp.identical) { $row.status = 'identique'; $row.changed_blocks_percent = $cmp.changed_blocks_percent; Say ("Image « {0} » : identique à la référence ({1} % de blocs changés, tolérance {2} %)" -f $name, $cmp.changed_blocks_percent, $tol) }
            else {
                $row.status = 'différente'; $row.changed_blocks_percent = $cmp.changed_blocks_percent; $row.differences = $diff; $row.worst_block = $cmp.worst_block
                $why = if ($cmp.PSObject.Properties['reason']) { $cmp.reason } else { "{0} % de blocs changés (tolérance {1} %), plus forte différence vers x={2}, y={3}" -f $cmp.changed_blocks_percent, $tol, $cmp.worst_block.x, $cmp.worst_block.y }
                $problems.Add("image « $name » différente : $why"); Say "Image « $name » : DIFFÉRENTE — $why ; voir $diff"
            }
        }
        $images += [pscustomobject]$row
    }
}
$report.images = $images

# --- 3. Performance et historique ------------------------------------------------------------
if ($spec.PSObject.Properties['bench'] -and -not $SkipBench) {
    $sec = 10; $runs = 3
    if ($spec.bench.PSObject.Properties['seconds']) { $sec = [double]$spec.bench.seconds }
    if ($spec.bench.PSObject.Properties['runs']) { $runs = [int]$spec.bench.runs }
    # Quality set and read back by the bench (bas, moyen, haut, epique, cinematique); the game's own
    # settings otherwise (they may render at a reduced resolution and hide differences).
    $bArgs = @{ Executable = $Executable; Map = $spec.map; Seconds = $sec; Runs = $runs; ReportRoot = (Join-Path $run 'mesure') }
    if ($spec.bench.PSObject.Properties['quality']) { $bArgs.Quality = [string]$spec.bench.quality }
    $b = & (Join-Path $PSScriptRoot 'RunGameBench.ps1') @bArgs 2>&1
    $bReport = (($b | Select-String 'GAME_BENCH_REPORT=') | Select-Object -Last 1).Line -replace '^GAME_BENCH_REPORT=', ''
    if (-not $bReport -or -not (Test-Path -LiteralPath $bReport)) { $problems.Add('mesure : pas de rapport'); Say 'Performance : ÉCHEC — pas de rapport de mesure' }
    else {
        $hArgs = @((Join-Path $PSScriptRoot 'PerfHistory.mjs'), $bReport, $HistoryFile, $spec.name); if ($AcceptPerformance) { $hArgs += '--accept' }
        if ($spec.PSObject.Properties['tolerance'] -and $spec.tolerance.PSObject.Properties['performance_percent']) { $hArgs += ('--min-noise=' + ([double]$spec.tolerance.performance_percent).ToString([Globalization.CultureInfo]::InvariantCulture)) }
        $out = & $node @hArgs 2>&1 | Select-Object -Last 1
        $perf = $null; try { $perf = $out | ConvertFrom-Json } catch { }
        $report.performance = $perf
        if (-not $perf -or $perf.verdict -eq 'erreur') { $problems.Add("mesure : $out"); Say "Performance : ERREUR — $out" }
        else {
            $txt = "Performance : image médiane {0} ms (p95 {1} ms) — {2}" -f $perf.current.median_ms, $perf.current.p95_ms, $perf.verdict
            if ($perf.verdict -in 'plus lent', 'plus rapide', 'stable') { $txt += (" ({0:+0.##;-0.##;0} % par rapport à la référence {1} ms, bruit {2} %)" -f $perf.delta_percent, $perf.reference_median_ms, $perf.noise_percent) }
            if ($perf.PSObject.Properties['warning']) { $txt += ' ; ' + $perf.warning }
            Say $txt
            if ($perf.verdict -eq 'plus lent') { $problems.Add("performance : plus lent de $($perf.delta_percent) %") }
            if ($perf.verdict -eq 'mesure instable') { $problems.Add("performance : $($perf.reason)"); Say ('  ' + $perf.reason) }
        }
    }
}

# --- 4. Verdict --------------------------------------------------------------------------------
$report.problems = @($problems); $report.passed = ($problems.Count -eq 0); $report.finished = (Get-Date).ToString('s')
Say $(if ($report.passed) { 'VERDICT : RÉUSSI' } else { "VERDICT : ÉCHEC ($($problems.Count) problème(s))" })
[IO.File]::WriteAllText((Join-Path $run 'rapport.json'), ([pscustomobject]$report | ConvertTo-Json -Depth 20), $utf8)
[IO.File]::WriteAllLines((Join-Path $run 'resume.txt'), $lines, $utf8)
Write-Output ('GAME_SCENARIO_REPORT=' + (Join-Path $run 'rapport.json'))
exit $(if ($report.passed) { 0 } else { 1 })
