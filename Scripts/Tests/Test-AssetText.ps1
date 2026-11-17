# Copyright Natali Caggiano. MIT license; fork regression tests.
# Fake binary markers validate pairing, not the Unreal asset format.
[CmdletBinding()]
param([string]$WorkRoot=[IO.Path]::GetTempPath())
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$scripts=Split-Path -Parent $PSScriptRoot
$repo=Split-Path -Parent $scripts
$root=Join-Path ([IO.Path]::GetFullPath($WorkRoot)) ('asset-text-offline-'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($root) | Out-Null
$utf8=New-Object Text.UTF8Encoding($false)
$shell=(Get-Process -Id $PID).Path
$results=New-Object 'System.Collections.Generic.List[object]'
function Assert([bool]$Condition,[string]$Message) { if(-not $Condition) {throw $Message} }
function Check([string]$Name,[scriptblock]$Body) {
    try { & $Body; $results.Add([pscustomobject]@{name=$Name;passed=$true;message='OK'}); Write-Output ('[test] '+$Name+' : true') }
    catch { $results.Add([pscustomobject]@{name=$Name;passed=$false;message=$_.Exception.Message}); Write-Output ('[test] '+$Name+' : false - '+$_.Exception.Message) }
}
function Fixture([string]$Name) {
    $project=Join-Path $root ($Name+' with spaces [FR]')
    [IO.Directory]::CreateDirectory((Join-Path $project 'Content')) | Out-Null
    [IO.Directory]::CreateDirectory((Join-Path $project 'UnrealClaudeText')) | Out-Null
    $asset=Join-Path $project 'Content\BP.uasset'
    [IO.File]::WriteAllText($asset,'FAKE ASSET FOR HASH-PAIR TEST ONLY',$utf8)
    $manifest=Join-Path $project 'UnrealClaudeText\blueprints.json'
    [IO.File]::WriteAllText($manifest,(@{schema='unrealclaude.blueprint_manifest';schema_version=1;blueprints=@('Content/BP.uasset')} | ConvertTo-Json -Depth 8),$utf8)
    $snapshot=[ordered]@{schema='unrealclaude.blueprint';schema_version=1;snapshot_state='saved';asset=@{file='Content/BP.uasset';hash_algorithm='SHA1';hash=(Get-FileHash -LiteralPath $asset -Algorithm SHA1).Hash.ToLowerInvariant()};graphs=@()}
    $sidecar=$asset+'.json'
    [IO.File]::WriteAllText($sidecar,($snapshot | ConvertTo-Json -Depth 8),$utf8)
    [pscustomobject]@{project=$project;asset=$asset;manifest=$manifest;snapshot=$snapshot;sidecar=$sidecar}
}
function Save($Fixture) { [IO.File]::WriteAllText($Fixture.sidecar,($Fixture.snapshot | ConvertTo-Json -Depth 8),$utf8) }
function Run($Fixture,[bool]$Index=$false) {
    $json=Join-Path $Fixture.project 'pair-check.json'
    $args=@('-NoProfile','-ExecutionPolicy','Bypass','-File',(Join-Path $scripts 'CheckAssetText.ps1'),'-ProjectRoot',$Fixture.project,'-OutputPath',$json)
    if($Index) {$args+='-CheckGitIndex'}
    $null=& $shell @args
    $code=$LASTEXITCODE
    [pscustomobject]@{code=$code;data=([IO.File]::ReadAllText($json) | ConvertFrom-Json)}
}
function Init-Git($Fixture) {
    $null=& git -C $Fixture.project init -q 2>&1
    if($LASTEXITCODE -ne 0) {throw 'git init failed'}
    Copy-Item -LiteralPath (Join-Path $repo '.gitattributes') -Destination (Join-Path $Fixture.project '.gitattributes')
    $null=& git -C $Fixture.project lfs install --local --skip-smudge 2>&1
    if($LASTEXITCODE -ne 0) {throw 'Local Git LFS initialization failed'}
}
function Stage($Fixture,[string[]]$Paths) {
    $previous=$ErrorActionPreference
    try {
        # Line-ending warnings on stderr are not failed native commands in 5.1.
        $ErrorActionPreference='Continue'
        $null=& git -C $Fixture.project add -- $Paths 2>&1
        $gitCode=$LASTEXITCODE
    } finally {$ErrorActionPreference=$previous}
    if($gitCode -ne 0) {throw 'Git staging failed'}
}

Check 'Saved binary and text pair is accepted' {
    $f=Fixture 'saved'; $r=Run $f
    Assert ($r.code -eq 0 -and $r.data.checked_blueprints -eq 1) 'Valid pair rejected'
}
Check 'Changed binary with stale text is rejected' {
    $f=Fixture 'stale'; [IO.File]::AppendAllText($f.asset,'changed',$utf8); $r=Run $f
    Assert ($r.code -ne 0 -and $r.data.issues[0].message -match 'hash differs') 'Stale snapshot accepted'
}
Check 'Missing readable snapshot is rejected' {
    $f=Fixture 'missing'; Move-Item -LiteralPath $f.sidecar -Destination ($f.sidecar+'.fixture-backup'); $r=Run $f
    Assert ($r.code -ne 0) 'Missing snapshot accepted'
}
Check 'Dirty in-memory snapshot is rejected' {
    $f=Fixture 'dirty'; $f.snapshot.snapshot_state='dirty'; Save $f; $r=Run $f
    Assert ($r.code -ne 0 -and $r.data.issues[0].message -match 'unsaved') 'Dirty snapshot accepted'
}
Check 'Text belonging to another asset is rejected' {
    $f=Fixture 'other'; $f.snapshot.asset.file='Content/Other.uasset'; Save $f; $r=Run $f
    Assert ($r.code -ne 0) 'Wrong snapshot path accepted'
}
Check 'Unknown snapshot schema is rejected' {
    $f=Fixture 'schema'; $f.snapshot.schema_version=999; Save $f; $r=Run $f
    Assert ($r.code -ne 0) 'Unknown schema accepted'
}
Check 'Missing manifest is an explicit prerequisite failure' {
    $f=Fixture 'manifest'; Move-Item -LiteralPath $f.manifest -Destination ($f.manifest+'.fixture-backup'); $r=Run $f
    Assert ($r.code -eq 2) 'Missing manifest accepted'
}
Check 'Traversal is refused before reading any external file' {
    $f=Fixture 'traversal'
    [IO.File]::WriteAllText($f.manifest,(@{schema='unrealclaude.blueprint_manifest';schema_version=1;blueprints=@('../outside.uasset')} | ConvertTo-Json -Depth 8),$utf8)
    $r=Run $f
    Assert ($r.code -ne 0 -and $r.data.issues[0].message -match 'unsafe') 'Unsafe path accepted'
}
Check 'Duplicate manifest entry is rejected' {
    $f=Fixture 'duplicate'
    [IO.File]::WriteAllText($f.manifest,(@{schema='unrealclaude.blueprint_manifest';schema_version=1;blueprints=@('Content/BP.uasset','Content/BP.uasset')} | ConvertTo-Json -Depth 8),$utf8)
    $r=Run $f
    Assert ($r.code -ne 0 -and $r.data.issues[0].message -match 'Duplicate') 'Duplicate accepted'
}
Check 'LFS attributes cover Unreal binaries and textures while JSON stays text' {
    $f=Fixture 'attributes'; Init-Git $f
    $attrs=(& git -C $f.project check-attr filter text -- 'Content/BP.UASSET' 'Content/Map.umap' 'Textures/Mask.PNG' 'Content/BP.uasset.json') -join "`n"
    Assert ($attrs -match 'BP.UASSET: filter: lfs' -and $attrs -match 'Map.umap: filter: lfs' -and $attrs -match 'Mask.PNG: filter: lfs') 'Missing LFS rule'
    Assert ($attrs -match 'BP.uasset.json: filter: unspecified' -and $attrs -match 'BP.uasset.json: text: set') 'JSON incorrectly assigned to LFS'
}
Check 'Staged LFS binary and matching text pair is accepted' {
    $f=Fixture 'staged'; Init-Git $f; Stage $f @('.gitattributes','Content/BP.uasset','Content/BP.uasset.json')
    $r=Run $f $true
    Assert ($r.code -eq 0 -and $r.data.git_index_checked) ($r.data.issues | ConvertTo-Json)
}
Check 'Binary staged without its text is rejected' {
    $f=Fixture 'unstaged-text'; Init-Git $f; Stage $f @('.gitattributes','Content/BP.uasset')
    $r=Run $f $true
    Assert ($r.code -ne 0) 'Unstaged text accepted'
}
Check 'Old staged binary is rejected after a working-copy change' {
    $f=Fixture 'staged-old'; Init-Git $f; Stage $f @('.gitattributes','Content/BP.uasset','Content/BP.uasset.json')
    [IO.File]::AppendAllText($f.asset,'new',$utf8)
    $f.snapshot.asset.hash=(Get-FileHash -LiteralPath $f.asset -Algorithm SHA1).Hash.ToLowerInvariant(); Save $f
    $r=Run $f $true
    Assert ($r.code -ne 0 -and $r.data.issues[0].message -match 'Staged binary differs') 'Old staged binary accepted'
}
Check 'Unstaged graph-text edit is rejected even if binary hash matches' {
    $f=Fixture 'staged-graph'; Init-Git $f; Stage $f @('.gitattributes','Content/BP.uasset','Content/BP.uasset.json')
    $f.snapshot.graphs=@(@{name='Changed'}); Save $f; $r=Run $f $true
    Assert ($r.code -ne 0 -and $r.data.issues[0].message -match 'Staged snapshot') 'Unstaged graph text accepted'
}
function Upgrade-Manifest($Fixture,[bool]$Map=$false) {
    $assets=@('Content/BP.uasset');$maps=@()
    if($Map) {
        $mapFile=Join-Path $Fixture.project 'Content\Reference.umap'
        [IO.File]::WriteAllText($mapFile,'FAKE MAP FOR HASH TEST',$utf8)
        $maps=@('Content/Reference.umap');$assets+=$maps
        $snapshot=@{schema='unrealclaude.level';schema_version=1;snapshot_state='saved';asset=@{file=$maps[0];hash_algorithm='SHA1';hash=(Get-FileHash -LiteralPath $mapFile -Algorithm SHA1).Hash.ToLowerInvariant()}}
        [IO.File]::WriteAllText(($mapFile+'.json'),($snapshot|ConvertTo-Json -Depth 8),$utf8)
    }
    $manifest=@{schema='unrealclaude.blueprint_manifest';schema_version=2;blueprints=@('Content/BP.uasset');maps=$maps;assets=$assets;content_roots=@('Content')}
    [IO.File]::WriteAllText($Fixture.manifest,($manifest|ConvertTo-Json -Depth 8),$utf8)
}
Check 'Schema 2 accepts both saved Blueprint and map pairs' {
    $f=Fixture 'inventory-map';Upgrade-Manifest $f $true;$r=Run $f
    Assert ($r.code -eq 0 -and $r.data.checked_blueprints -eq 1 -and $r.data.checked_maps -eq 1) ($r.data.issues|ConvertTo-Json)
}
Check 'Schema 2 refuses new unclassified on-disk binary assets' {
    $f=Fixture 'inventory-new';Upgrade-Manifest $f
    [IO.File]::WriteAllText((Join-Path $f.project 'Content\Unknown.uasset'),'NEW BINARY',$utf8);$r=Run $f
    Assert ($r.code -ne 0 -and ($r.data.issues.message -join ' ') -match 'absent from inventory') 'New unclassified asset accepted'
}
Check 'Schema 2 refuses a map without its readable level source' {
    $f=Fixture 'inventory-no-map-text';Upgrade-Manifest $f $true
    Move-Item -LiteralPath (Join-Path $f.project 'Content\Reference.umap.json') -Destination (Join-Path $f.project 'Content\map-text-backup.json');$r=Run $f
    Assert ($r.code -ne 0 -and ($r.data.issues.message -join ' ') -match 'snapshot is absent') 'Map without text accepted'
}
Check 'Schema 2 refuses duplicate inventory entries' {
    $f=Fixture 'inventory-duplicate';Upgrade-Manifest $f
    $m=Get-Content -LiteralPath $f.manifest -Raw|ConvertFrom-Json;$m.assets=@('Content/BP.uasset','Content/BP.uasset')
    [IO.File]::WriteAllText($f.manifest,($m|ConvertTo-Json -Depth 8),$utf8);$r=Run $f
    Assert ($r.code -ne 0) 'Duplicate inventory accepted'
}
Check 'Schema 2 rejects staged new plugin binaries absent from inventory' {
    $f=Fixture 'inventory-plugin';Upgrade-Manifest $f;Init-Git $f
    $plugin=Join-Path $f.project 'Plugins\NewPlugin\Content';[IO.Directory]::CreateDirectory($plugin)|Out-Null
    [IO.File]::WriteAllText((Join-Path $plugin 'Unknown.uasset'),'NEW PLUGIN BINARY',$utf8)
    Stage $f @('.gitattributes','Content/BP.uasset','Content/BP.uasset.json','Plugins/NewPlugin/Content/Unknown.uasset')
    $r=Run $f $true
    Assert ($r.code -ne 0 -and ($r.data.issues.message -join ' ') -match 'Staged binary is absent') 'Unclassified plugin binary accepted'
}
$failed=@($results | Where-Object passed -eq $false).Count
$summary=[ordered]@{scope='Offline binary markers and temporary local Git/LFS repositories; no Unreal asset was loaded';powershell_version=$PSVersionTable.PSVersion.ToString();passed=$results.Count-$failed;failed=$failed;tests=@($results.ToArray())}
$path=Join-Path $root 'asset-text-offline-results.json'
[IO.File]::WriteAllText($path,($summary | ConvertTo-Json -Depth 10),$utf8)
Write-Output ('ASSET_TEXT_OFFLINE_REPORT='+$path)
Write-Output ('PASSED='+$summary.passed+'; FAILED='+$failed)
if($failed) {exit 1}; exit 0
