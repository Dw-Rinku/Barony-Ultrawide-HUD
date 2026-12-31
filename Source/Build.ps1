#requires -Version 7.3
# Run in a copy of the mod folder. The default build replaces both binaries.
param([switch]$LauncherOnly)
$ErrorActionPreference = 'Stop'
$PSNativeCommandArgumentPassing = 'Standard'
Push-Location -LiteralPath $PSScriptRoot
try {
    $compiler = (Get-Command g++.exe -CommandType Application -ErrorAction Stop).Source
    $flags = @('-std=c++17', '-O2', '-Wall', '-Wextra', '-static', '-s', '-Wl,--no-insert-timestamp')
    if (!$LauncherOnly) {
        & $compiler @flags -shared .\UltrawideHUD.cpp -o ..\UltrawideHUD.dll -lbcrypt -lopengl32
        if ($LASTEXITCODE -ne 0) { throw 'Could not build UltrawideHUD.dll.' }
    }
    $sha = (Get-FileHash -Algorithm SHA256 -LiteralPath ..\UltrawideHUD.dll).Hash
    $digest = '-DHUD_DIGEST="' + $sha + '"'
    & $compiler @flags -mwindows -municode $digest .\Launcher.cpp -lbcrypt -ladvapi32 -lshell32 -o ..\Play-Barony.exe
    if ($LASTEXITCODE -ne 0) { throw 'Could not build Play-Barony.exe.' }
    Write-Host 'Built Play-Barony.exe for UltrawideHUD.dll' $sha
} finally {
    Pop-Location
}
