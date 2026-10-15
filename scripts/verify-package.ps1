[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Zip)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression.FileSystem
$repo=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$zipPath=(Resolve-Path -LiteralPath $Zip).Path
$expected=((Get-Content -LiteralPath ($zipPath+'.sha256') -Raw).Trim() -split '\s+')[0]
if((Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash -ne $expected){throw 'ZIP checksum mismatch.'}
$scratch=Join-Path $repo ('work\package checks '+[char]0xe7+' '+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $scratch | Out-Null
[IO.Compression.ZipFile]::ExtractToDirectory($zipPath,$scratch)
$folders=@(Get-ChildItem -LiteralPath $scratch -Directory)
if($folders.Count -ne 1){throw 'Expected one package root.'}
$package=$folders[0].FullName
$manifest=Get-Content -LiteralPath (Join-Path $package 'SHA256SUMS.txt')
function Verify-Hashes {
    foreach($line in $manifest){
        if($line -notmatch '^([0-9a-f]{64})  (.+)$'){throw 'Invalid checksum manifest.'}
        $hash=$Matches[1];$relative=$Matches[2]
        $file=[IO.Path]::GetFullPath((Join-Path $package $relative))
        if(!$file.StartsWith($package+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'Manifest path escapes package.'}
        if((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hash){throw "Hash mismatch: $relative"}
    }
}
function Probe([int]$Expected) {
    $info=[Diagnostics.ProcessStartInfo]::new()
    $info.FileName=Join-Path $package 'GCLean.exe'
    $info.Arguments='--check-package'
    $info.WorkingDirectory=$package
    $info.UseShellExecute=$false;$info.CreateNoWindow=$true;$info.WindowStyle='Hidden'
    # Normalize PATH casing and remove development runtime lookup paths.
    $info.EnvironmentVariables.Remove('PATH');$info.EnvironmentVariables.Remove('Path')
    $info.EnvironmentVariables['PATH']="$env:SystemRoot\System32;$env:SystemRoot"
    $process=[Diagnostics.Process]::Start($info)
    try {
        if(!$process.WaitForExit(30000)){throw 'Component probe timed out.'}
        if($process.ExitCode -ne $Expected){throw "Probe returned $($process.ExitCode), expected $Expected."}
    } finally {$process.Dispose()}
}
Verify-Hashes
Probe 0
$runtime=Join-Path $package 'vcruntime140.dll'
$held=Join-Path $package 'vcruntime140.dll.held-for-test'
# Mutate only this freshly extracted disposable package and restore in finally.
if(!(Test-Path -LiteralPath $runtime) -or (Test-Path -LiteralPath $held)){throw 'Unexpected test runtime state.'}
Move-Item -LiteralPath $runtime -Destination $held
try {Probe 2} finally {Move-Item -LiteralPath $held -Destination $runtime}
$original=[IO.File]::ReadAllBytes($runtime)
try {[IO.File]::WriteAllText($runtime,'Deliberately invalid DLL for packaging regression check.');Probe 5}
finally {[IO.File]::WriteAllBytes($runtime,$original)}
Verify-Hashes
$report=[ordered]@{
    zip=[IO.Path]::GetFileName($zipPath);sha256=$expected;checkedUtc=[DateTime]::UtcNow.ToString('o');
    archiveChecksum='pass';allPayloadHashes='pass';runtimeLoadWithRestrictedPath='pass';
    pathWithSpacesAndUnicode='pass';missingRuntimeExit2='pass';damagedRuntimeExit5='pass';
    restoredPayloadHashes='pass';cleanWindows='not tested';interactiveGui='not tested'
}
$report | ConvertTo-Json | Set-Content -LiteralPath ($zipPath+'.verification.json') -Encoding UTF8
$report | ConvertTo-Json
