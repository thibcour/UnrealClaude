# Copyright Natali Caggiano. MIT license; fork additions.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$LogPath,
    [string]$OutputPath
)
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'CompilerDiagnostics.psm1') -Force
try {
    $items = @(Get-CompilerDiagnostics -Text ([IO.File]::ReadAllText((Resolve-Path -LiteralPath $LogPath).Path)))
    $result = [ordered]@{
        schema_version = 1
        diagnostics = $items
        error_count = @($items | Where-Object severity -eq 'error').Count
        warning_count = @($items | Where-Object severity -eq 'warning').Count
        scope = 'Recognized compiler diagnostics only; check the build process exit code and complete log.'
    }
    $json = $result | ConvertTo-Json -Depth 8
    if ($OutputPath) {
        [IO.File]::WriteAllText([IO.Path]::GetFullPath($OutputPath), $json, (New-Object Text.UTF8Encoding($false)))
    }
    Write-Output $json
    exit 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 2
}
