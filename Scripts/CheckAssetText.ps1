# Copyright Natali Caggiano. MIT license; fork additions.
# Schema 2 inventories all project assets and rejects unknown binaries. Legacy
# schema 1 remains supported with its explicit, narrower coverage.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$ProjectRoot,
    [string]$ManifestPath='',
    [string]$OutputPath='',
    [switch]$CheckGitIndex
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath($ProjectRoot).TrimEnd('\','/')
if(-not $ManifestPath) { $ManifestPath=Join-Path $root 'UnrealClaudeText\blueprints.json' }
$issues=New-Object 'System.Collections.Generic.List[object]'
$checked=0
$checkedMaps=0
$exitCode=0

function Resolve-ProjectAsset([string]$Relative) {
    if([IO.Path]::IsPathRooted($Relative) -or $Relative -match '(^|[\\/])\.\.([\\/]|$)|[\x00\r\n]') { throw 'Manifest contains an unsafe path.' }
    $full=[IO.Path]::GetFullPath((Join-Path $root $Relative))
    if(-not $full.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Path leaves project root.' }
    $cursor=$full
    while($cursor.Length -ge $root.Length) {
        if(Test-Path -LiteralPath $cursor) {
            if((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Reparse points are not accepted by this read-only checker.' }
        }
        if($cursor.Equals($root,[StringComparison]::OrdinalIgnoreCase)) { break }
        $cursor=Split-Path -Parent $cursor
    }
    $full
}
function Issue([string]$Asset,[string]$Message) { $issues.Add([pscustomobject]@{asset=$Asset;message=$Message}) }

try {
    if(-not (Test-Path -LiteralPath $ManifestPath -PathType Leaf)) { $exitCode=2; throw 'Blueprint manifest is missing; generate it with the editor exporter before checking pairs.' }
    $manifest=[IO.File]::ReadAllText((Resolve-Path -LiteralPath $ManifestPath).Path) | ConvertFrom-Json
    if($manifest.schema -ne 'unrealclaude.blueprint_manifest' -or $manifest.schema_version -notin @(1,2)) { $exitCode=2; throw 'Unsupported Blueprint manifest.' }
    $inventory=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $maps=@()
    if($manifest.schema_version -eq 2) {
        foreach($relative in @($manifest.assets)) {
            $null=Resolve-ProjectAsset $relative
            if([IO.Path]::GetExtension($relative) -notin @('.uasset','.umap') -or -not $inventory.Add($relative.Replace('\','/'))) {throw 'Invalid or duplicate asset inventory entry.'}
        }
        $maps=@($manifest.maps)
        foreach($directory in @('Content')+@($manifest.content_roots)) {
            $content=Resolve-ProjectAsset $directory
            if(-not (Test-Path -LiteralPath $content -PathType Container)) {continue}
            $pending=New-Object 'System.Collections.Generic.Queue[string]';$pending.Enqueue($content)
            while($pending.Count) {
                foreach($entry in Get-ChildItem -LiteralPath $pending.Dequeue() -Force) {
                    if($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) {throw 'Reparse points are not accepted during asset inventory checks.'}
                    if($entry.PSIsContainer) {$pending.Enqueue($entry.FullName)}
                    elseif($entry.Extension -in @('.uasset','.umap')) {
                        $relative=$entry.FullName.Substring($root.Length+1).Replace('\','/')
                        if(-not $inventory.Contains($relative)) {Issue $relative 'Binary is absent from inventory; regenerate the manifest in Unreal.'}
                    }
                }
            }
        }
        if($CheckGitIndex) {
            $staged=@(& git -C $root diff --cached --name-only --diff-filter=ACMR -- '*.uasset' '*.umap' '*.UASSET' '*.UMAP' 2>$null)
            if($LASTEXITCODE -ne 0) {throw 'Cannot inspect staged asset paths.'}
            foreach($relative in $staged) {if(-not $inventory.Contains($relative)) {Issue $relative 'Staged binary is absent from the refreshed asset inventory.'}}
        }
    }
    $seen=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach($relative in @($manifest.blueprints)+$maps) {
        try {
            $isMap=$relative -in $maps
            $extension=if($isMap){'.umap'}else{'.uasset'}
            if($relative -isnot [string] -or [IO.Path]::GetExtension($relative) -ne $extension) { throw 'Manifest entry must name the expected Blueprint/map package type.' }
            if($manifest.schema_version -eq 2 -and -not $inventory.Contains($relative)) {throw 'Required text pair is absent from the full asset inventory.'}
            if(-not $seen.Add($relative)) { throw 'Duplicate Blueprint manifest entry.' }
            $asset=Resolve-ProjectAsset $relative
            $sidecar=Resolve-ProjectAsset ($relative+'.json')
            if(-not (Test-Path -LiteralPath $asset -PathType Leaf)) { throw 'Binary asset is absent.' }
            if(-not (Test-Path -LiteralPath $sidecar -PathType Leaf)) { throw 'Readable Blueprint snapshot is absent.' }
            if((Get-Item -LiteralPath $sidecar).Length -gt 16MB) { throw 'Snapshot exceeds the 16 MiB checker limit.' }
            $text=[IO.File]::ReadAllText($sidecar)
            $snapshot=$text | ConvertFrom-Json
            $expectedSchema=if($isMap){'unrealclaude.level'}else{'unrealclaude.blueprint'}
            if($snapshot.schema -ne $expectedSchema -or $snapshot.schema_version -ne 1) { throw 'Unsupported readable snapshot.' }
            if($snapshot.snapshot_state -ne 'saved') { throw 'Snapshot represents unsaved in-memory edits.' }
            $portable=$relative.Replace('\','/')
            if($snapshot.asset.file -cne $portable) { throw 'Snapshot belongs to a different asset path.' }
            if($snapshot.asset.hash_algorithm -notin @('SHA1','SHA256')) { throw 'Unknown binary hash algorithm.' }
            $actual=(Get-FileHash -LiteralPath $asset -Algorithm $snapshot.asset.hash_algorithm).Hash.ToLowerInvariant()
            if($actual -cne $snapshot.asset.hash) { throw 'Snapshot is stale: binary content hash differs.' }
            if($CheckGitIndex) {
                $assetPath=$portable
                $jsonPath=$portable+'.json'
                $size=& git -C $root cat-file -s (':'+$assetPath) 2>$null
                if($LASTEXITCODE -ne 0 -or [long]$size -gt 256) { throw 'Staged asset is absent or is not a Git LFS pointer.' }
                $pointer=(& git -C $root show (':'+$assetPath) 2>$null) -join "`n"
                if($LASTEXITCODE -ne 0 -or $pointer -notmatch '(?m)^oid sha256:([a-f0-9]{64})$') { throw 'Staged asset lacks a valid LFS object ID.' }
                $pointerHash=$Matches[1]
                if($pointerHash -cne (Get-FileHash -LiteralPath $asset -Algorithm SHA256).Hash.ToLowerInvariant()) { throw 'Staged binary differs from the checked working copy.' }
                $staged=(& git -C $root show (':'+$jsonPath) 2>$null) -join "`n"
                if($LASTEXITCODE -ne 0 -or $staged.TrimEnd() -cne $text.Replace("`r`n","`n").TrimEnd()) { throw 'Staged snapshot is missing or differs from the checked working copy.' }
            }
            if($isMap){$checkedMaps++}else{$checked++}
        } catch { Issue ([string]$relative) $_.Exception.Message }
    }
} catch { Issue '' $_.Exception.Message; if(-not $exitCode) {$exitCode=2} }
if($issues.Count -gt 0 -and -not $exitCode) { $exitCode=1 }
$result=[ordered]@{
    schema_version=1; passed=($exitCode -eq 0); checked_blueprints=$checked; checked_maps=$checkedMaps
    coverage='Schema 2 checks the full inventoried content and staged new binaries; schema 1 checks known Blueprint paths only. Regenerate after adding assets or mounts.'
    git_index_checked=[bool]$CheckGitIndex; issues=@($issues.ToArray())
}
$json=$result | ConvertTo-Json -Depth 10
if($OutputPath) { [IO.File]::WriteAllText([IO.Path]::GetFullPath($OutputPath),$json,(New-Object Text.UTF8Encoding($false))) }
Write-Output $json
exit $exitCode
