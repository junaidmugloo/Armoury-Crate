param([switch]$Check,[switch]$Fetch,[switch]$FetchOnly,[switch]$Stage)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$llvm = "llvm-mingw-20261215-ucrt-x86_64"
function Get-BuildArchive($url,$filename,$sha) {
    $path = Join-Path '.tools' $filename
    if (!(Test-Path -LiteralPath $path)) {
        curl.exe -fLsS --retry 2 $url -o $path
        if ($LASTEXITCODE) { throw "Download failed for $filename" }
    }
    if ((Get-FileHash -LiteralPath $path).Hash -ne $sha) { throw "Checksum mismatch for $filename" }
    tar.exe -xf $path -C .tools
    if ($LASTEXITCODE) { throw "Could not unpack $filename" }
}
if ($Fetch -or $FetchOnly) {
    New-Item -ItemType Directory -Force .tools | Out-Null
    Get-BuildArchive 'https://github.com/anomalyco/blood/releases/download/v0.0.30/blood-0.0.30-windows-x86_64.zip' blood.zip 'cd2afe5aeeb4a63d72cf7800b27bb349a99b069ddbae7592852778dbf9fddbec'
    Get-BuildArchive "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$llvm.zip" llvm.zip '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'
}
if ($FetchOnly) { return }
$env:BLOOD_PKG_CACHE = "$env:TEMP\armory-blood-cache"
$env:LOCALAPPDATA = $env:BLOOD_PKG_CACHE
$env:PATH = "$PWD\.tools\$llvm\bin;$env:PATH"
$b = ".\.tools\bin\blood.exe"
if (!(Test-Path $b) -or !(Test-Path ".tools\$llvm\bin\clang.exe")) { throw 'Use build.ps1 -Fetch to get the pinned toolchain.' }
& $b check
if ($LASTEXITCODE) { throw 'Blood check failed' }
& $b build --emit ir -o .build
if ($LASTEXITCODE) { throw 'Blood build failed' }
$ir = Get-Content .build/MANIFEST.txt | ForEach-Object {
    if ($_ -match '^(\d+-.+?\.ll) ') {".build/"+$Matches[1]}
}
windres.exe app.rc -O coff -o .build/app.o
if ($LASTEXITCODE) { throw 'Resource build failed' }
clang.exe -Os -Wall -Wno-override-module -D_WIN32_WINNT=0x0a00 -DNTDDI_VERSION=0x0A00000C @ir native.c .build/app.o -mwindows -s -o .build/ArmoryLite.exe -ldwmapi -luser32 -lgdi32 -lshell32 -lntdll -lsynchronization -lcomdlg32 -ladvapi32 -lole32 -loleaut32 -lwbemuuid
if ($LASTEXITCODE) { throw 'Link failed. Close any running copy of Armory Lite.' }
if ($Check) {
    $before = [DateTime]::UtcNow
    $p = Start-Process -FilePath "$PWD\.build\ArmoryLite.exe" -ArgumentList '--check' -WindowStyle Hidden -Wait -PassThru
    if ($p.ExitCode -ne 0 -or (Get-Item .build/preview.bmp).LastWriteTimeUtc -lt $before) { throw 'Dashboard check failed' }
    Write-Output 'Read-only check passed. See .build/preview.bmp.'
}
if ($Stage) { Get-Item .build\ArmoryLite.exe | Select-Object FullName,Length; return }
Copy-Item -LiteralPath .build\ArmoryLite.exe -Destination .\ArmoryLite.exe -Force
Get-Item ArmoryLite.exe | Select-Object FullName, Length
