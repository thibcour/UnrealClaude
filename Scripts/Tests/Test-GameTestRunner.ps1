# Copyright Natali Caggiano. MIT license; fork regression tests.
# C# executable fixture; no Unreal game is executed by this suite.
[CmdletBinding()]
param([string]$WorkRoot=[IO.Path]::GetTempPath())
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$scripts=Split-Path -Parent $PSScriptRoot
$root=Join-Path ([IO.Path]::GetFullPath($WorkRoot)) ('gametest-offline-'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($root)|Out-Null
$utf8=New-Object Text.UTF8Encoding($false)
$exe=Join-Path $root 'Fixture Game.exe';$source=Join-Path $root 'Fixture.cs';$compile=Join-Path $root 'Compile.ps1'
$code=@'
using System; using System.IO; using System.Text; using System.Threading;
public class GameFixture {
 public static int Main(string[] args) {
  string mode=Environment.GetEnvironmentVariable("UC_GAMETEST_FIXTURE_CASE")??"success";
  string report=null,scenario=null,seed=null; bool nullrhi=false;
  foreach(string a in args) {
   if(a.StartsWith("-GameTestReport="))report=a.Substring(16);
   if(a.StartsWith("-GameTest="))scenario=a.Substring(10);
   if(a.StartsWith("-Seed="))seed=a.Substring(6);
   if(a=="-nullrhi")nullrhi=true;
  }
  if(report==null||scenario==null||seed==null)return 19;
  Console.WriteLine("FIXTURE_ONLY; RHI="+(nullrhi?"null":"render"));
  if(mode=="timeout")Thread.Sleep(10000);
  if(mode=="missing")return 0;
  bool passed=mode!="failed";
  string json="{\"schema_version\":1,\"scenario\":\""+(mode=="wrong-name"?"Other":scenario)+"\",\"seed\":"+(mode=="wrong-seed"?"1":seed)+",\"passed\":"+(passed?"true":"false")+",\"exit_code\":"+(passed?"0":"1")+",\"detail\":\"Fixture result\"}";
  File.WriteAllText(report,mode=="malformed"?"{broken":json,new UTF8Encoding(false));
  return mode=="exit7"?7:mode=="failed"?1:0;
 }
}
'@
[IO.File]::WriteAllText($source,$code,$utf8)
[IO.File]::WriteAllText($compile,'param($Source,$Output);$ErrorActionPreference="Stop";Add-Type -TypeDefinition ([IO.File]::ReadAllText($Source)) -OutputAssembly $Output -OutputType ConsoleApplication',$utf8)
& "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File $compile -Source $source -Output $exe
if($LASTEXITCODE -ne 0){throw 'Fixture compilation failed'}
$shell=(Get-Process -Id $PID).Path
$results=New-Object 'System.Collections.Generic.List[object]'
function Assert([bool]$Condition,[string]$Message){if(-not $Condition){throw $Message}}
function Check([string]$Name,[scriptblock]$Body){try{&$Body;$results.Add([pscustomobject]@{name=$Name;passed=$true});Write-Output ('[test] '+$Name+' : true')}catch{$results.Add([pscustomobject]@{name=$Name;passed=$false;message=$_.Exception.Message});Write-Output ('[test] '+$Name+' : false - '+$_.Exception.Message)}}
function Run([string]$Mode,[bool]$Render=$false){
 $old=[Environment]::GetEnvironmentVariable('UC_GAMETEST_FIXTURE_CASE');[Environment]::SetEnvironmentVariable('UC_GAMETEST_FIXTURE_CASE',$Mode)
 try{
  $args=@('-NoProfile','-ExecutionPolicy','Bypass','-File',(Join-Path $scripts 'RunGameTest.ps1'),'-Executable',$exe,'-Scenario','Fixture.Scenario','-Map','/Game/Reference','-ReportRoot',(Join-Path $root 'Reports'),'-TimeoutSeconds','2')
  if($Render){$args+='-WithRendering'}
  $output=@(& $shell @args 2>&1);$exit=$LASTEXITCODE
 }finally{[Environment]::SetEnvironmentVariable('UC_GAMETEST_FIXTURE_CASE',$old)}
 $line=@($output|Where-Object {$_ -is [string] -and $_.StartsWith('GAME_TEST_REPORT=')})
 if($line.Count -ne 1){throw ($output -join "`n")}
 [pscustomobject]@{code=$exit;data=([IO.File]::ReadAllText($line[0].Substring(17))|ConvertFrom-Json);output=($output -join "`n")}
}
Check 'Consistent success passes with fixed seed' {$r=Run 'success';Assert ($r.code -eq 0 -and $r.data.runtime.seed -eq 7031) $r.output}
Check 'Rendering is an explicit option' {$r=Run 'success' $true;Assert ($r.code -eq 0 -and $r.data.process.stdout -match 'RHI=render') $r.output}
Check 'Failed scenario propagates failure' {$r=Run 'failed';Assert ($r.code -eq 1 -and -not $r.data.runtime.passed) $r.output}
Check 'Nonzero process fails despite report success' {$r=Run 'exit7';Assert ($r.code -eq 7) $r.output}
Check 'Missing report fails despite exit zero' {$r=Run 'missing';Assert ($r.code -eq 3) $r.output}
Check 'Wrong scenario report is rejected' {$r=Run 'wrong-name';Assert ($r.code -eq 3) $r.output}
Check 'Wrong seed report is rejected' {$r=Run 'wrong-seed';Assert ($r.code -eq 3) $r.output}
Check 'Malformed JSON report fails' {$r=Run 'malformed';Assert ($r.code -ne 0) $r.output}
Check 'Deadline stops the owned game fixture' {$r=Run 'timeout';Assert ($r.code -eq 124 -and $r.data.process.duration_seconds -lt 9) $r.output}
$failed=@($results|Where-Object passed -eq $false).Count
$summary=[ordered]@{scope='C# executable fixture only, no Unreal runtime test';powershell_version=$PSVersionTable.PSVersion.ToString();passed=$results.Count-$failed;failed=$failed;tests=@($results.ToArray())}
$path=Join-Path $root 'gametest-offline-results.json';[IO.File]::WriteAllText($path,($summary|ConvertTo-Json -Depth 8),$utf8)
Write-Output ('GAMETEST_OFFLINE_REPORT='+$path);Write-Output ('PASSED='+$summary.passed+'; FAILED='+$failed)
if($failed){exit 1};exit 0
