# Copyright Natali Caggiano. MIT license; fork additions.
# Shared discovery of the tools the fork needs. Nothing is downloaded or installed:
# a missing tool stops with a French message saying what to install.
Set-StrictMode -Version Latest

$script:MinimumNodeMajor = 18
$script:NodeHelp = 'Installer Node.js LTS (version 18 minimum, LTS conseillée) depuis https://nodejs.org, puis rouvrir le terminal.'

function Update-SessionPath {
    # A freshly installed tool is only on the machine/user PATH until the shell restarts.
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = (@($env:Path, $machine, $user) | Where-Object { $_ }) -join ';'
}

function Get-NodeInfo {
    <# Returns @{Path; Version; Major; NpmPath} for the node found on the PATH, or $null. #>
    Update-SessionPath
    $node = Get-Command node -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $node) { return $null }
    $text = (& $node.Source --version 2>$null | Select-Object -First 1)
    $major = 0
    if ($text -match '^v(\d+)\.') { $major = [int]$Matches[1] }
    # npm.cmd first: npm.ps1 can be blocked by the PowerShell execution policy.
    $npm = Get-Command npm.cmd -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $npm) { $npm = Get-Command npm -ErrorAction SilentlyContinue | Select-Object -First 1 }
    [pscustomobject]@{ Path = $node.Source; Version = $text; Major = $major; NpmPath = $(if ($npm) { $npm.Source } else { $null }) }
}

function Get-NodeExecutable {
    <# Node from the PATH only. Throws a clear French message if absent or too old. #>
    $info = Get-NodeInfo
    if (-not $info) { throw ('Node.js est introuvable dans le PATH. ' + $script:NodeHelp) }
    if ($info.Major -lt $script:MinimumNodeMajor) { throw ('Node.js ' + $info.Version + ' est trop ancien. ' + $script:NodeHelp) }
    return $info.Path
}

function Get-NpmCommand {
    $info = Get-NodeInfo
    if (-not $info -or -not $info.NpmPath) { throw ('npm est introuvable dans le PATH (il est installé avec Node.js). ' + $script:NodeHelp) }
    return $info.NpmPath
}

function Get-UnrealPython {
    <# The Python 3 shipped with the engine; no separate Python installation is needed. #>
    param([Parameter(Mandatory = $true)][string]$EngineRoot)
    $python = Join-Path $EngineRoot 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe'
    if (-not (Test-Path -LiteralPath $python -PathType Leaf)) { throw ('Python d''Unreal introuvable : ' + $python) }
    return $python
}

function Get-EngineVersion {
    param([Parameter(Mandatory = $true)][string]$EngineRoot)
    $file = Join-Path $EngineRoot 'Engine\Build\Build.version'
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { return $null }
    $v = Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
    return ('{0}.{1}.{2}' -f $v.MajorVersion, $v.MinorVersion, $v.PatchVersion)
}

function Find-UnrealEngine {
    <# Engine root for '5.7' or '5.8': explicit root, then Epic Launcher list, then
       the default install folder. Returns $null when not found. #>
    param([Parameter(Mandatory = $true)][ValidateSet('5.7', '5.8')][string]$Version, [string]$EngineRoot = '')
    $candidates = @()
    if ($EngineRoot) { $candidates += $EngineRoot }
    $launcher = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $launcher -PathType Leaf) {
        try {
            $list = (Get-Content -LiteralPath $launcher -Raw | ConvertFrom-Json).InstallationList
            $candidates += @($list | Where-Object { $_.AppName -eq ('UE_' + $Version) } | ForEach-Object { $_.InstallLocation })
        } catch { }
    }
    $candidates += (Join-Path $env:ProgramFiles ('Epic Games\UE_' + $Version))
    foreach ($root in $candidates) {
        $found = Get-EngineVersion -EngineRoot $root
        if ($found -and $found.StartsWith($Version + '.')) { return [pscustomobject]@{ Root = (Resolve-Path -LiteralPath $root).Path; Version = $found } }
    }
    return $null
}

Export-ModuleMember -Function Update-SessionPath, Get-NodeInfo, Get-NodeExecutable, Get-NpmCommand, Get-UnrealPython, Get-EngineVersion, Find-UnrealEngine
