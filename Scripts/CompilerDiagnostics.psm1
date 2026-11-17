# Copyright Natali Caggiano. MIT license; fork additions.
Set-StrictMode -Version Latest

function Get-CompilerDiagnostics {
    [CmdletBinding()]
    param([Parameter(Mandatory=$true)][AllowEmptyString()][string]$Text)

    $severity = '(?<severity>fatal error|error|warning|erreur fatale|erreur|avertissement)'
    $tail = '\s*(?<code>[A-Z][A-Z0-9]+)?\s*:\s*(?<message>.*)$'
    $patterns = @(
        ('^(?<file>.+)\((?<line>\d+)(?:,\s*(?<column>\d+))?\)\s*:\s*' + $severity + $tail),
        ('^(?<file>.+?):(?<line>\d+):(?:(?<column>\d+):)?\s*' + $severity + $tail),
        ('^(?:(?<file>.*?)\s*:\s*)?' + $severity + $tail),
        '^(?<message>Platform [A-Za-z0-9_]+ is not a valid platform to build\..*|Unable to find a valid installation of Visual Studio.*|No Windows SDK installation found.*|Unable to instantiate module .*Could not find NetFxSDK install dir.*)$'
    )
    $seen = New-Object 'System.Collections.Generic.HashSet[string]'
    $logLine = 0
    foreach ($raw in ($Text -split '\r?\n')) {
        $logLine++
        $clean = [regex]::Replace($raw, '\x1B\[[0-9;]*m', '').Trim()
        $clean = [regex]::Replace($clean, '^\[\d+/\d+\]\s*', '')
        foreach ($pattern in $patterns) {
            $match = [regex]::Match($clean, $pattern, 'IgnoreCase')
            if (-not $match.Success) { continue }
            $kind = $match.Groups['severity'].Value.ToLowerInvariant()
            $file = $match.Groups['file'].Value.Trim()
            $line = $match.Groups['line'].Value
            $column = $match.Groups['column'].Value
            $code = $match.Groups['code'].Value
            $message = $match.Groups['message'].Value
            $key = @($file,$line,$column,$kind,$code,$message) -join '|'
            if ($seen.Add($key)) {
                [pscustomobject][ordered]@{
                    file = $(if ($file) { $file } else { $null })
                    line = $(if ($line) { [int]$line } else { $null })
                    column = $(if ($column) { [int]$column } else { $null })
                    severity = $(if ($kind -in @('warning','avertissement')) { 'warning' } else { 'error' })
                    code = $code
                    message = $message
                    raw = $raw
                    log_line = $logLine
                }
            }
            break
        }
    }
}
Export-ModuleMember -Function Get-CompilerDiagnostics
