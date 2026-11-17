# Copyright Natali Caggiano. MIT license; fork additions.
# Reads only the newest Unreal CrashContext XML beneath an explicitly supplied
# project Saved/Crashes directory. Does not collect dumps, credentials or emails.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$CrashRoot,[string]$OutputPath='')
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$result=[ordered]@{schema_version=1;found=$false;report=$null;error_message=$null;frames=@();omitted='Minidumps, usernames, machine IDs, command line and environment are not returned.'}
$code=0
try {
    $root=(Resolve-Path -LiteralPath $CrashRoot).Path
    $rootItem=Get-Item -LiteralPath $root -Force
    if($rootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) {throw 'Reparse-point crash directories are refused.'}
    # No recursive traversal through junctions. UE stores one folder per crash.
    $files=@(Get-ChildItem -LiteralPath $root -File -Filter 'CrashContext.runtime-xml')
    foreach($dir in Get-ChildItem -LiteralPath $root -Directory) {
        if(-not ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) { $files+=@(Get-ChildItem -LiteralPath $dir.FullName -File -Filter 'CrashContext.runtime-xml') }
    }
    $file=$files|Sort-Object LastWriteTimeUtc -Descending|Select-Object -First 1
    if($file) {
        if($file.Attributes -band [IO.FileAttributes]::ReparsePoint -or $file.Length -gt 4MB) {throw 'Unsafe or oversized crash context.'}
        $settings=New-Object Xml.XmlReaderSettings
        $settings.DtdProcessing=[Xml.DtdProcessing]::Prohibit
        $settings.XmlResolver=$null
        $reader=[Xml.XmlReader]::Create($file.FullName,$settings)
        try { $xml=New-Object Xml.XmlDocument; $xml.XmlResolver=$null; $xml.Load($reader) } finally {$reader.Dispose()}
        $message=$xml.SelectSingleNode('/FGenericCrashContext/RuntimeProperties/ErrorMessage')
        $stack=$xml.SelectSingleNode('/FGenericCrashContext/RuntimeProperties/CallStack')
        $portable=$xml.SelectSingleNode('/FGenericCrashContext/RuntimeProperties/PCallStack')
        if(-not $message -and -not $stack -and -not $portable) {throw 'Unrecognized Unreal crash context.'}
        $result.found=$true;$result.report=$file.FullName
        if($message) {$result.error_message=$message.InnerText.Substring(0,[Math]::Min(8192,$message.InnerText.Length))}
        $raw=if($stack -and $stack.InnerText.Trim()) {$stack.InnerText} elseif($portable) {$portable.InnerText} else {''}
        $result.frames=@($raw -split '\r?\n' | Where-Object {$_.Trim()} | Select-Object -First 40 | ForEach-Object {$_.Trim().Substring(0,[Math]::Min(1024,$_.Trim().Length))})
    }
} catch {$code=2;$result.error_message=$_.Exception.Message}
$json=$result|ConvertTo-Json -Depth 8
if($OutputPath) {[IO.File]::WriteAllText([IO.Path]::GetFullPath($OutputPath),$json,(New-Object Text.UTF8Encoding($false)))}
Write-Output $json
exit $code
