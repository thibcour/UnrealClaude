# Copyright Natali Caggiano. MIT license; fork additions.
Set-StrictMode -Version Latest

function Get-ReportProperty {
    param($Object,[string]$Name,$Default=$null)
    if ($null -eq $Object) { return $Default }
    $property = $Object.PSObject.Properties[$Name]
    if ($null -eq $property) { return $Default }
    $property.Value
}

function ConvertFrom-UnrealAutomationReport {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory=$true)][string]$JsonText,
        [Parameter(Mandatory=$true)][string]$FilterPrefix,
        [string[]]$ExpectedTests = @()
    )
    $document = $JsonText | ConvertFrom-Json
    if ($null -eq $document.PSObject.Properties['tests']) { throw 'Automation report has no tests array.' }
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    $tests = New-Object 'System.Collections.Generic.List[object]'
    foreach ($test in @(Get-ReportProperty $document 'tests' @())) {
        $name = [string](Get-ReportProperty $test 'fullTestPath' '')
        if (-not $name) { throw 'Automation entry has no fullTestPath.' }
        if (-not $name.StartsWith($FilterPrefix,[StringComparison]::Ordinal)) { continue }
        if (-not $seen.Add($name)) { throw ('Duplicate Automation result: ' + $name) }
        $state = [string](Get-ReportProperty $test 'state' '')
        $errors = New-Object 'System.Collections.Generic.List[string]'
        $warnings = New-Object 'System.Collections.Generic.List[string]'
        foreach ($entry in @(Get-ReportProperty $test 'entries' @())) {
            $event = Get-ReportProperty $entry 'event' $entry
            $kind = [string](Get-ReportProperty $event 'type' '')
            $message = [string](Get-ReportProperty $event 'message' '')
            if ($kind -eq 'Error') { $errors.Add($message) }
            elseif ($kind -eq 'Warning') { $warnings.Add($message) }
        }
        $passed = $state -in @('Success','SuccessWithWarnings') -and $errors.Count -eq 0
        $tests.Add([pscustomobject][ordered]@{
            name=$name; state=$state; passed=$passed
            duration_seconds=(Get-ReportProperty $test 'duration' $null)
            errors=@($errors.ToArray()); warnings=@($warnings.ToArray())
        })
    }
    $missing = @($ExpectedTests | Where-Object {-not $seen.Contains($_)})
    $failed = @($tests | Where-Object passed -eq $false)
    [pscustomobject][ordered]@{
        passed=($tests.Count -gt 0 -and $failed.Count -eq 0 -and $missing.Count -eq 0)
        discovered_count=$tests.Count
        passed_count=@($tests | Where-Object passed -eq $true).Count
        failed_count=$failed.Count
        missing_expected=$missing
        tests=@($tests.ToArray())
    }
}
Export-ModuleMember -Function ConvertFrom-UnrealAutomationReport
