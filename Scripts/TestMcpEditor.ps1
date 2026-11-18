# Copyright Natali Caggiano. MIT license; real editor integration launcher.
[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$EngineRoot,
 [Parameter(Mandatory=$true)][string]$ProjectPath,
 # Optional: by default the node found on the PATH (Node.js 18+), never a bundled runtime.
 [string]$NodeExecutable='',
 [Parameter(Mandatory=$true)][string]$BridgeDirectory,
 [Parameter(Mandatory=$true)][string]$ReportRoot,
 [ValidateSet('Play','Blueprint','Capture','Benchmark','Asset','Refusal','Diagnostics')][string]$Suite='Play',
 # Optional user-style HUD stats active before the suite (coexistence checks). Only
 # literal "stat <group>" commands are accepted; nothing else reaches -ExecCmds.
 [ValidatePattern('^stat [A-Za-z]+(, ?stat [A-Za-z]+){0,3}$')][string]$EditorStatCommands='',
 # Explicit, closed choice: the engine found under EngineRoot must match exactly.
 [ValidateSet('5.7.4','5.8.4')][string]$ExpectedEngineVersion='5.7.4',
 # Optional GPU index for -graphicsadapter (e.g. an integrated GPU).
 [ValidateRange(-1,7)][int]$GraphicsAdapter=-1
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'UnrealProcess.psm1') -Force
$run=Join-Path ([IO.Path]::GetFullPath($ReportRoot)) ('mcp-editor-'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($run)|Out-Null
$utf8=New-Object Text.UTF8Encoding($false)
$result=[ordered]@{schema_version=1;status='precondition_failed';exit_code=2;editor_process_id=$null;client=$null;message='';run_directory=$run}
$child=$null;$stdout=$null;$stderr=$null
try {
 if([IO.Path]::GetFileNameWithoutExtension($ProjectPath) -ne 'UCVerificationGame'){throw 'Use the disposable UCVerificationGame fixture.'}
 if(-not $NodeExecutable){Import-Module (Join-Path $PSScriptRoot 'Prerequisites.psm1') -Force;$NodeExecutable=Get-NodeExecutable}
 if(Get-NetTCPConnection -LocalPort 3000 -State Listen -ErrorAction SilentlyContinue){throw 'Port 3000 is already in use; no existing process will be stopped.'}
 $exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
 foreach($file in @($exe,$ProjectPath,$NodeExecutable,(Join-Path $BridgeDirectory 'index.js'))){if(-not (Test-Path -LiteralPath $file -PathType Leaf)){throw ('Missing file: '+$file)}}
 $version=Get-Content -LiteralPath (Join-Path $EngineRoot 'Engine\Build\Build.version') -Raw|ConvertFrom-Json
 if(('{0}.{1}.{2}' -f $version.MajorVersion,$version.MinorVersion,$version.PatchVersion) -ne $ExpectedEngineVersion){throw ('This integration launcher was asked for '+$ExpectedEngineVersion+'; the engine under EngineRoot differs.')}
 $result.status='failed';$result.exit_code=1
 $start=New-Object Diagnostics.ProcessStartInfo
 $start.FileName=$exe
 $args=@($ProjectPath,'/Game/Maps/Reference','-unattended','-RenderOffScreen','-nosplash','-nosound','-nop4','-NoLiveCoding','-stdout','-FullStdOutLogOutput',('-abslog='+(Join-Path $run 'engine.log')))
 if($EditorStatCommands){$args+=('-ExecCmds='+$EditorStatCommands);$result.editor_stat_commands=$EditorStatCommands}
 if($GraphicsAdapter -ge 0){$args+=('-graphicsadapter='+$GraphicsAdapter);$result.graphics_adapter=$GraphicsAdapter}
 $start.Arguments=(($args|ForEach-Object{ConvertTo-WindowsArgument $_}) -join ' ')
 $start.WorkingDirectory=Split-Path -Parent $ProjectPath
 $start.UseShellExecute=$false;$start.CreateNoWindow=$true;$start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true
 $child=New-Object Diagnostics.Process;$child.StartInfo=$start
 if(-not $child.Start()){throw 'Editor failed to start'}
 $result.editor_process_id=$child.Id
 $stdout=$child.StandardOutput.ReadToEndAsync();$stderr=$child.StandardError.ReadToEndAsync()
 $deadline=[DateTime]::UtcNow.AddSeconds(120);$ready=$false
 while([DateTime]::UtcNow -lt $deadline -and -not $child.HasExited){
  try {
   $null=Invoke-RestMethod -Uri 'http://127.0.0.1:3000/mcp/status' -TimeoutSec 2
   $listeners=@(Get-NetTCPConnection -LocalPort 3000 -State Listen -ErrorAction Stop)
   if(@($listeners|Where-Object OwningProcess -ne $child.Id).Count){throw 'MCP port is not owned by this editor process'}
   $ready=$true;break
  } catch {[Threading.Thread]::Sleep(250)}
 }
 if(-not $ready){throw 'Owned editor MCP server did not become ready within 120 seconds; see engine.log'}
 $clientResult=Join-Path $run 'mcp-tests.json'
 $client=Invoke-UnrealProcess -Executable $NodeExecutable -Arguments @((Join-Path $PSScriptRoot 'Tests\Test-McpEditor.mjs'),$BridgeDirectory,$clientResult,$Suite,$ProjectPath,$EngineRoot) -WorkingDirectory $run -TimeoutSeconds 420
 $result.client=$client
 [IO.File]::WriteAllText((Join-Path $run 'client.log'),($client.stdout+"`n"+$client.stderr),$utf8)
 if($client.timed_out){$result.exit_code=124;throw 'MCP integration client exceeded its deadline'}
 if($client.exit_code -ne 0 -or -not (Test-Path -LiteralPath $clientResult)){throw 'MCP integration failed; inspect mcp-tests.json and client.log'}
 $tests=Get-Content -LiteralPath $clientResult -Raw|ConvertFrom-Json
 $expectedCount=@{Play=13;Blueprint=8;Capture=5;Benchmark=7;Asset=10;Refusal=4;Diagnostics=6}[$Suite]
 if($tests.status -ne 'passed' -or $tests.tests.Count -ne $expectedCount){throw 'MCP integration report is incomplete or failed'}
 $result.status='passed';$result.exit_code=0;$result.message=('All '+$expectedCount+' real MCP/editor integration checks passed: '+$Suite)
} catch {$result.message=$_.Exception.Message}
finally {
 if($child){
  # A child of the editor may already be gone; under PowerShell 5.1 taskkill's stderr
  # then becomes a terminating error (observed) and result.json was never written.
  if(-not $child.HasExited){try{$null=& "$env:SystemRoot\System32\taskkill.exe" /PID $child.Id /T /F 2>&1}catch{$result.cleanup_warning=$_.Exception.Message};[void]$child.WaitForExit(5000)}
  if($stdout -and $stderr -and $stdout.Wait(5000) -and $stderr.Wait(5000)){[IO.File]::WriteAllText((Join-Path $run 'editor-stdout.log'),($stdout.Result+"`n"+$stderr.Result),$utf8)}
  $child.Dispose()
 }
}
$report=Join-Path $run 'result.json'
[IO.File]::WriteAllText($report,($result|ConvertTo-Json -Depth 12),$utf8)
Write-Output ('MCP_EDITOR_REPORT='+$report);Write-Output $result.message
exit $result.exit_code
