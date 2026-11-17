# Copyright Natali Caggiano. MIT license; fork regression tests.
# Synthetic RunUAT batch files and crash XML; never a real game build/crash.
[CmdletBinding()]
param([string]$WorkRoot=[IO.Path]::GetTempPath())
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$scripts=Split-Path -Parent $PSScriptRoot
$root=Join-Path ([IO.Path]::GetFullPath($WorkRoot)) ('build-crash-offline-'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($root)|Out-Null
$utf8=New-Object Text.UTF8Encoding($false)
$shell=(Get-Process -Id $PID).Path
$results=New-Object 'System.Collections.Generic.List[object]'
function Assert([bool]$Condition,[string]$Message) {if(-not $Condition){throw $Message}}
function Check([string]$Name,[scriptblock]$Body) {
    try{&$Body;$results.Add([pscustomobject]@{name=$Name;passed=$true;message='OK'});Write-Output ('[test] '+$Name+' : true')}
    catch{$results.Add([pscustomobject]@{name=$Name;passed=$false;message=$_.Exception.Message});Write-Output ('[test] '+$Name+' : false - '+$_.Exception.Message)}
}
function Build([string]$Mode,[string]$Map='/Game/Maps/Reference',[int]$Timeout=10) {
    $r=Join-Path $root ([guid]::NewGuid().ToString('N')+' spaces [FR]')
    $engine=Join-Path $r 'Fake Engine';$project=Join-Path $r 'Source\Game.uproject';$archive=Join-Path $r 'Archive'
    [IO.Directory]::CreateDirectory((Join-Path $engine 'Engine\Build\BatchFiles'))|Out-Null
    [IO.Directory]::CreateDirectory((Split-Path -Parent $project))|Out-Null
    [IO.File]::WriteAllText($project,'{"FileVersion":3}',$utf8)
    [IO.File]::WriteAllText((Join-Path $engine 'Engine\Build\Build.version'),'{"MajorVersion":5,"MinorVersion":7,"PatchVersion":4}',$utf8)
    $body='@echo off'+"`r`necho FIXTURE_ONLY %*`r`n"
    if($Mode -eq 'timeout') {$body+="ping -n 15 127.0.0.1 >nul`r`n"}
    if($Mode -ne 'missing') {
        $paks=Join-Path $archive 'Windows\Game\Content\Paks'
        $body+='mkdir "'+$paks+'"'+"`r`necho fixture>"+'"'+(Join-Path $archive 'Windows\Game.exe')+'"'+"`r`n"
        $body+='echo fixture>"'+(Join-Path $paks 'Game.utoc')+'"'+"`r`n"
        if($Mode -ne 'incomplete') {$body+='echo fixture>"'+(Join-Path $paks 'Game.ucas')+'"'+"`r`n"}
    }
    if($Mode -eq 'diagnostic') {$body+='echo C:\Fixture\Actor.cpp(42): error C2065: undeclared identifier'+"`r`n"}
    $body+='exit /b '+$(if($Mode -eq 'exit7'){'7'}else{'0'})+"`r`n"
    [IO.File]::WriteAllText((Join-Path $engine 'Engine\Build\BatchFiles\RunUAT.bat'),$body,[Text.Encoding]::ASCII)
    if($Mode -eq 'existing'){[IO.Directory]::CreateDirectory($archive)|Out-Null;[IO.File]::WriteAllText((Join-Path $archive 'keep.txt'),'keep',$utf8)}
    $output=@(& $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'BuildGame.ps1') -EngineRoot $engine -ProjectPath $project -ArchivePath $archive -Maps $Map -ReportRoot (Join-Path $r 'Reports') -TimeoutSeconds $Timeout 2>&1)
    $code=$LASTEXITCODE
    $line=@($output|Where-Object {$_ -is [string] -and $_.StartsWith('BUILD_GAME_REPORT=')})
    if($line.Count -ne 1){throw ($output -join "`n")}
    [pscustomobject]@{code=$code;data=([IO.File]::ReadAllText($line[0].Substring(18))|ConvertFrom-Json);archive=$archive;output=($output -join "`n")}
}
Check 'Complete fresh package fixture is accepted with spaces and brackets' { $r=Build 'success';Assert ($r.code -eq 0 -and $r.data.artifacts.Count -eq 3) $r.output;Assert ($r.data.process.stdout -match 'BuildCookRun' -and $r.data.process.stdout -match '-map=/Game/Maps/Reference') 'Expected UAT arguments absent' }
Check 'Nonzero UAT exit fails despite output files' {$r=Build 'exit7';Assert ($r.code -eq 7) $r.output}
Check 'Missing launcher fails despite UAT exit zero' {$r=Build 'missing';Assert ($r.code -ne 0 -and $r.data.message -match 'launcher missing') $r.output}
Check 'Missing IoStore data fails' {$r=Build 'incomplete';Assert ($r.code -ne 0 -and $r.data.message -match 'IoStore') $r.output}
Check 'C++ diagnostic fails despite process exit zero' {$r=Build 'diagnostic';Assert ($r.code -ne 0 -and $r.data.diagnostics[0].line -eq 42) $r.output}
Check 'Existing output is preserved' {$r=Build 'existing';Assert ($r.code -eq 2 -and [IO.File]::ReadAllText((Join-Path $r.archive 'keep.txt')) -eq 'keep') $r.output}
Check 'Map console injection is refused' {$r=Build 'success' '/Game/Maps/Reference;Quit';Assert ($r.code -eq 2 -and $null -eq $r.data.process) $r.output}
Check 'Deadline stops only the owned fixture process tree' {$r=Build 'timeout' '/Game/Maps/Reference' 1;Assert ($r.code -eq 124 -and $r.data.process.timed_out -and $r.data.process.duration_seconds -lt 14) $r.output}
function Crash([string]$Xml,[bool]$Older=$false) {
    $crashes=Join-Path $root ('Crashes-'+[guid]::NewGuid().ToString('N'))
    [IO.Directory]::CreateDirectory($crashes)|Out-Null
    if($Xml){$dir=Join-Path $crashes 'Crash-New';[IO.Directory]::CreateDirectory($dir)|Out-Null;[IO.File]::WriteAllText((Join-Path $dir 'CrashContext.runtime-xml'),$Xml,$utf8)}
    if($Older){$dir=Join-Path $crashes 'Crash-Old';[IO.Directory]::CreateDirectory($dir)|Out-Null;$f=Join-Path $dir 'CrashContext.runtime-xml';[IO.File]::WriteAllText($f,'<FGenericCrashContext><RuntimeProperties><ErrorMessage>Old</ErrorMessage></RuntimeProperties></FGenericCrashContext>',$utf8);[IO.File]::SetLastWriteTimeUtc($f,[DateTime]::UtcNow.AddDays(-1))}
    $json=Join-Path $crashes 'result.json'
    $output=@(& $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts 'Get-LastCrash.ps1') -CrashRoot $crashes -OutputPath $json 2>&1)
    [pscustomobject]@{code=$LASTEXITCODE;data=([IO.File]::ReadAllText($json)|ConvertFrom-Json);output=($output -join "`n")}
}
Check 'Newest crash includes error and stack but omits private machine fields' {$r=Crash '<FGenericCrashContext><RuntimeProperties><ErrorMessage>Latest failure</ErrorMessage><CallStack>Game!Function&#10;Engine!Tick</CallStack><UserName>PRIVATE_FIXTURE</UserName></RuntimeProperties></FGenericCrashContext>' $true;Assert ($r.code -eq 0 -and $r.data.found -and $r.data.frames.Count -eq 2 -and $r.data.error_message -eq 'Latest failure' -and $r.output -notmatch 'PRIVATE_FIXTURE') $r.output}
Check 'Missing crash is explicit and not invented' {$r=Crash '';Assert ($r.code -eq 0 -and -not $r.data.found) $r.output}
Check 'Malformed crash XML fails' {$r=Crash '<broken';Assert ($r.code -eq 2) $r.output}
Check 'External entity DTD is refused without reading the target' {$r=Crash '<!DOCTYPE x [<!ENTITY e SYSTEM "file:///NONEXISTENT_FIXTURE">]><FGenericCrashContext><RuntimeProperties><ErrorMessage>&e;</ErrorMessage></RuntimeProperties></FGenericCrashContext>';Assert ($r.code -eq 2) $r.output}
Check 'Unknown crash schema is rejected' {$r=Crash '<Other><Message>unknown</Message></Other>';Assert ($r.code -eq 2) $r.output}
$failed=@($results|Where-Object passed -eq $false).Count
$summary=[ordered]@{scope='Synthetic UAT and crash XML only, no Unreal game built';powershell_version=$PSVersionTable.PSVersion.ToString();passed=$results.Count-$failed;failed=$failed;tests=@($results.ToArray())}
$path=Join-Path $root 'build-crash-offline-results.json'
[IO.File]::WriteAllText($path,($summary|ConvertTo-Json -Depth 10),$utf8)
Write-Output ('BUILD_CRASH_OFFLINE_REPORT='+$path)
Write-Output ('PASSED='+$summary.passed+'; FAILED='+$failed)
if($failed){exit 1};exit 0
