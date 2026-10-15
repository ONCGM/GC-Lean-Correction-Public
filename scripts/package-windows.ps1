[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$WxSourceArchive,
    [string]$VisualStudioRoot = "$env:ProgramFiles\Microsoft Visual Studio\18\Community",
    [string]$OutputDirectory = ""
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (!$OutputDirectory) { $OutputDirectory = Join-Path $repo 'out\packages' }
$OutputDirectory = [IO.Path]::GetFullPath($OutputDirectory)
$cmakeBin = Join-Path $VisualStudioRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
$cmake = Join-Path $cmakeBin 'cmake.exe'
$ctest = Join-Path $cmakeBin 'ctest.exe'
$toolVersion = (Get-Content -LiteralPath (Join-Path $VisualStudioRoot 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -Raw).Trim()
$redistVersion = (Get-Content -LiteralPath (Join-Path $VisualStudioRoot 'VC\Auxiliary\Build\Microsoft.VCRedistVersion.default.txt') -Raw).Trim()
$dumpbin = Join-Path $VisualStudioRoot "VC\Tools\MSVC\$toolVersion\bin\Hostx64\x64\dumpbin.exe"
$crtRoot = Join-Path $VisualStudioRoot "VC\Redist\MSVC\$redistVersion\x64\Microsoft.VC145.CRT"
foreach ($required in @($cmake,$ctest,$dumpbin,$crtRoot,$WxSourceArchive)) {
    if (!(Test-Path -LiteralPath $required)) { throw "Required packaging input missing: $required" }
}
function Run-CMake([string[]]$Arguments) {
    & $cmake -E env --unset=PATH --unset=Path "PATH=$env:PATH" $cmake @Arguments
    if ($LASTEXITCODE -ne 0) { throw "CMake failed ($LASTEXITCODE)." }
}
function Assert-X64([string]$File) {
    $stream=[IO.File]::OpenRead($File)
    $reader=[IO.BinaryReader]::new($stream)
    try {
        if($reader.ReadUInt16() -ne 0x5a4d){throw "Not a PE file: $File"}
        $stream.Position=0x3c; $offset=$reader.ReadUInt32(); $stream.Position=$offset
        if($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x8664){throw "Not Windows x64: $File"}
    } finally { $reader.Dispose() }
}
Push-Location $repo
try {
    Run-CMake @('--preset','windows-wx')
    Run-CMake @('--build','--preset','windows-wx-release')
    & $ctest --preset windows-wx-release
    if ($LASTEXITCODE -ne 0) { throw 'Release tests failed; package not created.' }
    $versionMatch=[regex]::Match((Get-Content CMakeLists.txt -Raw),'project\(GCLeanCorrection VERSION ([0-9.]+)')
    if(!$versionMatch.Success){throw 'Cannot read application version.'}
    $version=$versionMatch.Groups[1].Value
    $name="GC-Lean-Correction-$version-windows-x64-candidate-"+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')
    $stage=Join-Path $OutputDirectory $name
    if(Test-Path -LiteralPath $stage){throw "Package destination already exists: $stage"}
    New-Item -ItemType Directory -Path $stage | Out-Null
    $build=Join-Path $repo 'out\build\windows-wx\Release'
    foreach($exe in @('GCLean.exe','gc_lean_desktop.exe')) {
        Copy-Item -LiteralPath (Join-Path $build $exe) -Destination $stage
    }
    # Follow normal and delay-load imports, copying only wx and release CRT DLLs.
    # Windows components are explicitly allowlisted, never copied from System32.
    $systemNames=@('kernel32.dll','user32.dll','gdi32.dll','gdiplus.dll','msimg32.dll',
        'comdlg32.dll','winmm.dll','shell32.dll','shlwapi.dll','comctl32.dll','ole32.dll',
        'oleaut32.dll','rpcrt4.dll','oleacc.dll','uxtheme.dll','advapi32.dll','version.dll',
        'imm32.dll','ntdll.dll','msvcrt.dll','ucrtbase.dll','bcrypt.dll')
    $queue=[Collections.Generic.Queue[string]]::new()
    $queue.Enqueue('GCLean.exe');$queue.Enqueue('gc_lean_desktop.exe')
    $visited=@{};$audit=[Collections.Generic.List[object]]::new()
    while($queue.Count) {
        $importer=$queue.Dequeue()
        if($visited.ContainsKey($importer)){continue};$visited[$importer]=$true
        $binary=Join-Path $stage $importer;Assert-X64 $binary
        $dump=& $dumpbin /DEPENDENTS $binary
        if($LASTEXITCODE -ne 0){throw "Cannot inspect $importer"}
        $imports=@($dump | ForEach-Object {if($_ -match '^\s+([^\s]+\.dll)\s*$'){$Matches[1]}} | Sort-Object -Unique)
        if(!$imports.Count){throw "No dependency data found for $importer"}
        foreach($dll in $imports){
            $provider='Windows'
            if($dll -match '^(api-ms-|ext-ms-)' -or $systemNames -contains $dll.ToLowerInvariant()) {
                # API-set DLLs are virtual OS contracts; a physical file is not required.
            } else {
                $provider='package'
                $destination=Join-Path $stage $dll
                if(!(Test-Path -LiteralPath $destination)){
                    if($dll -match '^wx' -and $dll -notmatch '333ud_'){$source=Join-Path $build $dll}
                    elseif($dll -match '^(msvcp140|vcruntime140|concrt140|vccorlib140).*\.dll$'){$source=Join-Path $crtRoot $dll}
                    else{throw "Unexpected non-system dependency: $importer -> $dll"}
                    if(!(Test-Path -LiteralPath $source)){throw "Unresolved dependency: $importer -> $dll"}
                    Copy-Item -LiteralPath $source -Destination $destination
                }
                $queue.Enqueue($dll)
            }
            $audit.Add([pscustomobject]@{importer=$importer;dependency=$dll;providedBy=$provider})
        }
    }
    if(@($audit | Where-Object {$_.importer -eq 'GCLean.exe' -and $_.providedBy -ne 'Windows'}).Count){throw 'Launcher must not depend on packaged runtimes.'}
    $audit | Export-Csv -LiteralPath (Join-Path $stage 'dependency-audit.csv') -NoTypeInformation -Encoding UTF8
    $licenses=Join-Path $stage 'licenses';New-Item -ItemType Directory -Path $licenses | Out-Null
    # These are verbatim notices from the matching official wx source archive,
    # including embedded libraries which do not appear as DLL imports.
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive=[IO.Compression.ZipFile]::OpenRead([IO.Path]::GetFullPath($WxSourceArchive))
    try {
        $versionEntry=$archive.GetEntry('include/wx/version.h')
        if(!$versionEntry){throw 'Expected the official wxWidgets source ZIP layout.'}
        $reader=[IO.StreamReader]::new($versionEntry.Open())
        try {$wxHeader=$reader.ReadToEnd()} finally {$reader.Dispose()}
        if($wxHeader -notmatch 'wxMAJOR_VERSION\s+3\b' -or $wxHeader -notmatch 'wxMINOR_VERSION\s+3\b' -or $wxHeader -notmatch 'wxRELEASE_NUMBER\s+3\b'){throw 'This package recipe requires wxWidgets 3.3.3 notices.'}
        $noticePaths=@('docs/licence.txt','docs/preamble.txt','docs/lgpl.txt','docs/gpl.txt','docs/licendoc.txt',
            'docs/doxygen/mainpages/copyright.h','src/zlib/LICENSE','src/png/LICENSE','src/jpeg/README',
            'src/tiff/LICENSE.md','src/expat/COPYING','src/stc/scintilla/License.txt','src/stc/lexilla/License.txt',
            '3rdparty/pcre/LICENCE.md','3rdparty/nanosvg/LICENSE.txt','3rdparty/libwebp/COPYING',
            '3rdparty/lunasvg/LICENSE','3rdparty/lunasvg/plutovg/LICENSE','misc/languages/data/unicode/unicode-license.txt')
        foreach($notice in $noticePaths){
            $entry=$archive.GetEntry($notice);if(!$entry){throw "Missing upstream notice: $notice"}
            $destination=Join-Path $licenses ('wxWidgets-3.3.3/'+$notice)
            New-Item -ItemType Directory -Path ([IO.Path]::GetDirectoryName($destination)) -Force | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$destination,$false)
        }
    } finally {$archive.Dispose()}
    Copy-Item -LiteralPath (Join-Path $VisualStudioRoot 'Licenses\1033\Redist.txt') -Destination (Join-Path $licenses 'Microsoft-Redist.txt')
    foreach($doc in @('QUICK-START.txt','RELEASE-NOTES.md','CLEAN-WINDOWS-CHECKLIST.md','THIRD-PARTY-NOTICES.txt')) {
        Copy-Item -LiteralPath (Join-Path $repo "packaging\$doc") -Destination $stage
    }
    Copy-Item -LiteralPath (Join-Path $repo 'docs\USAGE.md') -Destination (Join-Path $stage 'USAGE.md')
    $commit=(& git rev-parse HEAD).Trim();$dirty=[bool](& git status --porcelain)
    $buildInfo=[ordered]@{version=$version;status='candidate';architecture='x64';configuration='Release';
        createdUtc=[DateTime]::UtcNow.ToString('o');gitCommit=$commit;workingTreeModified=$dirty;
        wxWidgets='3.3.3';msvcTools=$toolVersion;msvcRedistributables=$redistVersion;
        wxSourceArchiveSha256=(Get-FileHash -LiteralPath $WxSourceArchive -Algorithm SHA256).Hash;
        cleanWindowsVerified=$false}
    $buildInfo | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'build-info.json') -Encoding UTF8
    # Exercise the actual static launcher and isolated DLL loading without a GUI.
    $probe=Start-Process -FilePath (Join-Path $stage 'GCLean.exe') -ArgumentList '--check-package' -WindowStyle Hidden -PassThru
    if(!$probe.WaitForExit(30000)){throw 'Package component probe timed out.'}
    if($probe.ExitCode -ne 0){throw "Packaged runtime probe failed: $($probe.ExitCode)"}
    $hashes=@(Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName | ForEach-Object {
        $relative=$_.FullName.Substring($stage.Length+1).Replace('\','/')
        (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()+"  $relative"
    })
    $hashes | Set-Content -LiteralPath (Join-Path $stage 'SHA256SUMS.txt') -Encoding ASCII
    $zip=Join-Path $OutputDirectory ($name+'.zip')
    [IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip,[IO.Compression.CompressionLevel]::Optimal,$true)
    $zipHash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
    "$zipHash  $name.zip" | Set-Content -LiteralPath ($zip+'.sha256') -Encoding ASCII
    Write-Output "Package: $zip"
    Write-Output "SHA256: $zipHash"
    Write-Output 'Dependency audit and runtime load probe passed. Clean-Windows/manual checks remain pending.'
} finally {Pop-Location}
