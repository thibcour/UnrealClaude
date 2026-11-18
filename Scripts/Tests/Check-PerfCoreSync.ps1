# Copyright Natali Caggiano. MIT license; fork additions (lots 15-16).
# Shared cores used by two separately shipped plugins (UCPerfCore.h, UCInputCore.h);
# every copy must stay byte-identical. Exit 0 when identical, 1 otherwise.
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$bad = 0
foreach ($name in 'UCPerfCore.h', 'UCInputCore.h') {
    $a = Join-Path $root ('UnrealClaude\Source\UnrealClaude\Private\Verification\' + $name)
    $b = Join-Path $root ('Extras\UnrealClaudeTestRuntime\Source\UnrealClaudeTestRuntime\Private\' + $name)
    $ha = (Get-FileHash -LiteralPath $a -Algorithm SHA256).Hash
    $hb = (Get-FileHash -LiteralPath $b -Algorithm SHA256).Hash
    if ($ha -eq $hb) { Write-Output ($name + ' identical in both plugins: ' + $ha) }
    else { Write-Output ($name + ' differs: editor ' + $ha + ' / runtime ' + $hb + '. Copy the edited file over the other one.'); $bad = 1 }
}
exit $bad
