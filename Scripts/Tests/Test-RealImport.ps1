# Copyright Natali Caggiano. MIT license; real GLB/FBX import checks (fixture only).
# Explicit CI recipe run in a full off-screen editor. It does not validate the
# interactive MCP permission dialog (see the MCP Refusal suite for unattended refusal).
[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$EngineRoot,
 [Parameter(Mandatory=$true)][string]$ProjectPath,
 # Optional: by default the Python 3 shipped with the engine (no separate install).
 [string]$PythonExecutable='',
 [Parameter(Mandatory=$true)][string]$ReportRoot,
 [ValidateRange(60,3600)][int]$TimeoutSeconds=900
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot '..\UnrealProcess.psm1') -Force
if([IO.Path]::GetFileNameWithoutExtension($ProjectPath) -ne 'UCVerificationGame'){throw 'Use the disposable UCVerificationGame fixture.'}
if(-not $PythonExecutable){Import-Module (Join-Path $PSScriptRoot '..\Prerequisites.psm1') -Force;$PythonExecutable=Get-UnrealPython -EngineRoot $EngineRoot}
$run=Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('real-import-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
[IO.Directory]::CreateDirectory($run)|Out-Null
$fixtures=Join-Path $run 'fixtures'
$gen=Invoke-UnrealProcess -Executable $PythonExecutable -Arguments @('-I',(Join-Path $PSScriptRoot 'make_model_fixtures.py'),$fixtures) -WorkingDirectory $run -TimeoutSeconds 60
if($gen.exit_code -ne 0){throw ('Fixture generation failed: '+$gen.stderr)}
# The recipe under test is the copy installed in the fixture's plugin (what MCP runs).
$module=Join-Path (Split-Path -Parent $ProjectPath) 'Plugins\UnrealClaude\Resources\Python\import_model.py'
if(-not (Test-Path -LiteralPath $module -PathType Leaf)){throw 'Plugin import recipe missing in the fixture project.'}
$env:UC_IMPORT_MODULE=$module;$env:UC_IMPORT_FIXTURES=$fixtures;$env:UC_IMPORT_REPORT=(Join-Path $run 'import-checks.json');$env:UC_IMPORT_QUIT='1'
$exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$p=Invoke-UnrealProcess -Executable $exe -Arguments @($ProjectPath,('-ExecutePythonScript='+(Join-Path $PSScriptRoot 'real_import_checks.py')),'-unattended','-RenderOffScreen','-nosplash','-nosound','-nop4','-NoLiveCoding','-stdout','-FullStdOutLogOutput') -WorkingDirectory $run -TimeoutSeconds $TimeoutSeconds -Batch
[IO.File]::WriteAllText((Join-Path $run 'editor.log'),($p.stdout+"`n"+$p.stderr),(New-Object Text.UTF8Encoding($false)))
$code=1
if($p.timed_out){$code=124;$message='Editor exceeded its deadline'}
elseif($p.exit_code -ne 0){$message='Editor exited with '+$p.exit_code}
elseif(-not (Test-Path -LiteralPath $env:UC_IMPORT_REPORT)){$message='No import report written'}
else{
 $r=Get-Content -LiteralPath $env:UC_IMPORT_REPORT -Raw|ConvertFrom-Json
 if($r.status -eq 'passed' -and $r.failed -eq 0 -and $r.passed -eq 7){$code=0;$message='All 7 real import checks passed'}
 else{$message=('Import checks: passed='+$r.passed+' failed='+$r.failed)}
}
Write-Output ('REAL_IMPORT_REPORT='+$env:UC_IMPORT_REPORT);Write-Output $message
exit $code
