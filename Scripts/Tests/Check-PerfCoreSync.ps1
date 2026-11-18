# Copyright Natali Caggiano. MIT license; fork additions (lot 15).
# The performance core is shared by two separately shipped plugins; both copies must
# stay byte-identical. Exit 0 when identical, 1 otherwise.
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$a = Join-Path $root 'UnrealClaude\Source\UnrealClaude\Private\Verification\UCPerfCore.h'
$b = Join-Path $root 'Extras\UnrealClaudeTestRuntime\Source\UnrealClaudeTestRuntime\Private\UCPerfCore.h'
$ha = (Get-FileHash -LiteralPath $a -Algorithm SHA256).Hash
$hb = (Get-FileHash -LiteralPath $b -Algorithm SHA256).Hash
if ($ha -eq $hb) { Write-Output ('UCPerfCore.h identical in both plugins: ' + $ha); exit 0 }
Write-Output ('UCPerfCore.h differs: editor ' + $ha + ' / runtime ' + $hb + '. Copy the edited file over the other one.'); exit 1
