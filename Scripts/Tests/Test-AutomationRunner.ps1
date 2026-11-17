# Copyright Natali Caggiano. MIT license; fork regression tests.
# Tests a C# editor fixture, never a real Unreal Engine installation.
[CmdletBinding()]
param([string]$WorkRoot=[IO.Path]::GetTempPath())
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$scripts=Split-Path -Parent $PSScriptRoot
$root=Join-Path ([IO.Path]::GetFullPath($WorkRoot)) ('automation-offline-'+[guid]::NewGuid().ToString('N'))
$engine=Join-Path $root 'Fake Engine'
$exe=Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project=Join-Path $root 'Game with spaces [FR]\Fixture.uproject'
$reports=Join-Path $root 'Reports'
$utf8=New-Object Text.UTF8Encoding($false)
[IO.Directory]::CreateDirectory((Split-Path -Parent $exe)) | Out-Null
[IO.Directory]::CreateDirectory((Join-Path $engine 'Engine\Build')) | Out-Null
[IO.Directory]::CreateDirectory((Split-Path -Parent $project)) | Out-Null
[IO.File]::WriteAllText((Join-Path $engine 'Engine\Build\Build.version'),'{"MajorVersion":5,"MinorVersion":7,"PatchVersion":4}',$utf8)
[IO.File]::WriteAllText($project,'{"FileVersion":3}',$utf8)
$code=@'
using System;
using System.IO;
using System.Text;
using System.Threading;
public class FakeEditor {
  public static int Main(string[] args) {
    string mode=Environment.GetEnvironmentVariable("UC_AUTOMATION_FIXTURE_CASE") ?? "success";
    if(args.Length==0 || !File.Exists(args[0])) return 13;
    string export=null; bool exitFlag=false, nullrhi=false;
    foreach(string arg in args) {
      if(arg.StartsWith("-ReportExportPath=")) export=arg.Substring(18);
      if(arg=="-TestExit=Automation Test Queue Empty") exitFlag=true;
      if(arg=="-nullrhi") nullrhi=true;
    }
    if(export==null || !exitFlag) return 14;
    Console.WriteLine("FIXTURE_ONLY; RHI="+(nullrhi ? "null" : "render"));
    if(mode=="timeout") Thread.Sleep(10000);
    if(mode=="no-report") return 0;
    Directory.CreateDirectory(export);
    string state=mode=="failure" ? "Fail" : mode=="unknown" ? "UnexpectedState" : "Success";
    string entries=mode=="contradictory" ? "[{\"event\":{\"type\":\"Error\",\"message\":\"fixture error\"}}]" : "[]";
    string row="{\"fullTestPath\":\"UnrealClaude.Fixture.Pass\",\"state\":\""+state+"\",\"duration\":0.1,\"entries\":"+entries+"}";
    string tests=mode=="empty" ? "[]" : mode=="duplicate" ? "["+row+","+row+"]" : "["+row+"]";
    string json=mode=="malformed" ? "{invalid" : "{\"tests\":"+tests+"}";
    string index=Path.Combine(export,"index.json");
    File.WriteAllText(index,json,new UTF8Encoding(false));
    if(mode=="stale") File.SetLastWriteTimeUtc(index,DateTime.UtcNow.AddDays(-1));
    return mode=="process-failure" ? 7 : 0;
  }
}
'@
$source=Join-Path $root 'FakeEditor.cs'
$compile=Join-Path $root 'CompileFixture.ps1'
[IO.File]::WriteAllText($source,$code,$utf8)
[IO.File]::WriteAllText($compile,'param([string]$Source,[string]$Output); $ErrorActionPreference="Stop"; Add-Type -TypeDefinition ([IO.File]::ReadAllText($Source)) -OutputAssembly $Output -OutputType ConsoleApplication',$utf8)
# Only Windows PowerShell emits this .NET Framework console fixture; the runner
# itself is tested using whichever PowerShell launched the present suite.
& "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File $compile -Source $source -Output $exe
if($LASTEXITCODE -ne 0) { throw 'Could not compile the C# editor fixture.' }
$shell=(Get-Process -Id $PID).Path
$results=New-Object 'System.Collections.Generic.List[object]'
function Assert([bool]$Condition,[string]$Message) { if(-not $Condition) { throw $Message } }
function Check([string]$Name,[scriptblock]$Body) {
    try { & $Body; $results.Add([pscustomobject]@{name=$Name;passed=$true;message='OK'}); Write-Output ('[test] '+$Name+' : true') }
    catch { $results.Add([pscustomobject]@{name=$Name;passed=$false;message=$_.Exception.Message}); Write-Output ('[test] '+$Name+' : false - '+$_.Exception.Message) }
}
function Run([string]$Mode,[string]$Expected='UnrealClaude.Fixture.Pass',[string]$Prefix='UnrealClaude',[int]$Timeout=10,[bool]$Render=$false) {
    $old=[Environment]::GetEnvironmentVariable('UC_AUTOMATION_FIXTURE_CASE')
    [Environment]::SetEnvironmentVariable('UC_AUTOMATION_FIXTURE_CASE',$Mode)
    try {
        $args=@('-NoProfile','-ExecutionPolicy','Bypass','-File',(Join-Path $scripts 'RunAutomation.ps1'),'-EngineRoot',$engine,'-ProjectPath',$project,'-TestPrefix',$Prefix,'-ExpectedTests',$Expected,'-ReportRoot',$reports,'-TimeoutSeconds',$Timeout)
        if($Render) { $args+='-WithRendering' }
        $output=@(& $shell @args 2>&1)
        $exit=$LASTEXITCODE
    } finally { [Environment]::SetEnvironmentVariable('UC_AUTOMATION_FIXTURE_CASE',$old) }
    $line=@($output | Where-Object {$_ -is [string] -and $_.StartsWith('AUTOMATION_REPORT=')})
    if($line.Count -ne 1) { throw ('No unique result path: '+($output -join "`n")) }
    $path=$line[0].Substring('AUTOMATION_REPORT='.Length)
    [pscustomobject]@{code=$exit;data=([IO.File]::ReadAllText($path) | ConvertFrom-Json);report_path=$path;output=($output -join "`n")}
}

Check 'Fresh complete report passes with paths containing spaces and brackets' {
    $r=Run 'success'
    Assert ($r.code -eq 0 -and $r.data.status -eq 'passed' -and $r.data.results.discovered_count -eq 1) $r.output
    Assert ($r.data.process.stdout -match 'RHI=null') 'Default nullrhi missing'
}
Check 'Rendering can be enabled explicitly' {
    $r=Run 'success' 'UnrealClaude.Fixture.Pass' 'UnrealClaude' 10 $true
    Assert ($r.code -eq 0 -and $r.data.process.stdout -match 'RHI=render') $r.output
}
Check 'Failed test fails the runner despite editor exit zero' {
    $r=Run 'failure'
    Assert ($r.code -eq 1 -and $r.data.results.failed_count -eq 1) $r.output
}
Check 'Zero selected tests fails' {
    $r=Run 'empty'
    Assert ($r.code -ne 0 -and $r.data.results.discovered_count -eq 0) $r.output
}
Check 'Missing expected test fails' {
    $r=Run 'success' 'UnrealClaude.Fixture.Absent'
    Assert ($r.code -ne 0 -and $r.data.results.missing_expected.Count -eq 1) $r.output
}
Check 'Unknown final test state fails' {
    $r=Run 'unknown'
    Assert ($r.code -ne 0 -and $r.data.results.tests[0].state -eq 'UnexpectedState') $r.output
}
Check 'Error entry overrides a contradictory Success state' {
    $r=Run 'contradictory'
    Assert ($r.code -ne 0 -and $r.data.results.tests[0].errors[0] -eq 'fixture error') $r.output
}
Check 'Duplicate result fails' {
    $r=Run 'duplicate'
    Assert ($r.code -eq 3 -and $r.data.message -match 'Duplicate') $r.output
}
Check 'Missing report fails and does not reuse an earlier report' {
    $first=Run 'success'
    $second=Run 'no-report'
    Assert ($first.code -eq 0 -and $second.code -eq 3 -and $first.report_path -ne $second.report_path) $second.output
}
Check 'Stale report fails' {
    $r=Run 'stale'
    Assert ($r.code -eq 3 -and $r.data.message -match 'stale') $r.output
}
Check 'Malformed report fails' {
    $r=Run 'malformed'
    Assert ($r.code -eq 3) $r.output
}
Check 'Process failure is preserved despite successful JSON' {
    $r=Run 'process-failure'
    Assert ($r.code -eq 7 -and $r.data.process_exit_code -eq 7) $r.output
}
Check 'Console command injection is refused before starting the editor' {
    $r=Run 'success' 'UnrealClaude.Fixture.Pass' 'UnrealClaude;Quit'
    Assert ($r.code -eq 2 -and $null -eq $r.data.process_exit_code) $r.output
}
Check 'Deadline stops only the fixture process tree' {
    $timer=[Diagnostics.Stopwatch]::StartNew()
    $r=Run 'timeout' 'UnrealClaude.Fixture.Pass' 'UnrealClaude' 1
    Assert ($r.code -eq 124 -and $r.data.process.timed_out -and $timer.Elapsed.TotalSeconds -lt 6) $r.output
}
$failed=@($results | Where-Object passed -eq $false).Count
$summary=[ordered]@{scope='Offline C# editor fixture, not Unreal Engine';powershell_version=$PSVersionTable.PSVersion.ToString();passed=$results.Count-$failed;failed=$failed;tests=@($results.ToArray())}
$path=Join-Path $root 'automation-offline-results.json'
[IO.File]::WriteAllText($path,($summary | ConvertTo-Json -Depth 10),$utf8)
Write-Output ('AUTOMATION_OFFLINE_REPORT='+$path)
Write-Output ('PASSED='+$summary.passed+'; FAILED='+$failed)
if($failed) { exit 1 }
exit 0
