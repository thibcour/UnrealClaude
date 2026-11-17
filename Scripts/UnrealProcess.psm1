# Copyright Natali Caggiano. MIT license; fork additions.
Set-StrictMode -Version Latest

function ConvertTo-WindowsArgument {
    param([AllowEmptyString()][string]$Value)
    if ($Value -match '[\x00\r\n]') { throw 'A process argument contains a forbidden control character.' }
    $escaped = [regex]::Replace($Value, '(\\*)"', '$1$1\"')
    $escaped = [regex]::Replace($escaped, '(\\+)$', '$1$1')
    '"' + $escaped + '"'
}

function Invoke-UnrealProcess {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory=$true)][string]$Executable,
        [Parameter(Mandatory=$true)][string[]]$Arguments,
        [Parameter(Mandatory=$true)][string]$WorkingDirectory,
        [ValidateRange(1,86400)][int]$TimeoutSeconds = 1800,
        [switch]$Batch
    )
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = [IO.Path]::GetFullPath($Executable)
    $start.Arguments = (($Arguments | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ')
    if ($Batch) {
        # cmd.exe has additional expansion rules. Accept only literal arguments
        # and refuse metacharacters instead of attempting shell escaping.
        foreach ($literal in @($Executable)+$Arguments) {
            if ($literal -match '[\x00-\x1f"&|<>^%!()]') { throw 'Batch paths/arguments contain a forbidden shell character.' }
        }
        $start.FileName = $env:ComSpec
        $start.Arguments = '/d /s /c "' + '"' + [IO.Path]::GetFullPath($Executable) + '" ' + (($Arguments | ForEach-Object {'"'+$_+'"'}) -join ' ') + '"'
    }
    $start.WorkingDirectory = [IO.Path]::GetFullPath($WorkingDirectory)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $process = New-Object Diagnostics.Process
    $process.StartInfo = $start
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $started = $false
    $stdout = $null; $stderr = $null
    $result = [ordered]@{exit_code=$null; timed_out=$false; stdout=''; stderr=''; capture_complete=$false; duration_seconds=0; process_id=$null; termination_exit_code=$null}
    try {
        $started = $process.Start()
        if (-not $started) { throw 'Process did not start.' }
        $result.process_id = $process.Id
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
            $result.timed_out = $true
            # No process discovery or broad name-based termination: only our PID tree.
            $null = & "$env:SystemRoot\System32\taskkill.exe" /PID $process.Id /T /F 2>&1
            $result.termination_exit_code = $LASTEXITCODE
            if (-not $process.WaitForExit(5000)) { $process.Kill(); [void]$process.WaitForExit(5000) }
        }
        if ($process.HasExited) { $result.exit_code = $process.ExitCode }
    } finally {
        if ($started -and -not $process.HasExited) {
            $null = & "$env:SystemRoot\System32\taskkill.exe" /PID $process.Id /T /F 2>&1
            if (-not $process.WaitForExit(5000)) { $process.Kill(); [void]$process.WaitForExit(5000) }
        }
        if ($stdout -and $stderr -and $stdout.Wait(5000) -and $stderr.Wait(5000)) {
            $result.stdout = $stdout.Result
            $result.stderr = $stderr.Result
            $result.capture_complete = $true
        }
        $result.duration_seconds = $watch.Elapsed.TotalSeconds
        $process.Dispose()
    }
    [pscustomobject]$result
}
Export-ModuleMember -Function Invoke-UnrealProcess,ConvertTo-WindowsArgument
