# Ultrawide HUD Fix (32x9) for Barony

**Source for release 1.0.0** · Windows x64 · Barony 5.0.2 on Steam · [Nexus Mods page](https://www.nexusmods.com/barony/mods/3)

This repository contains the four source and build files shipped in the release ZIP. It includes no binaries or game files. The instructions below let a reviewer compile both binaries without installing or launching Barony.

## What the mod does

The mod centers the HUD, inventory, menus and horizontal cursor mapping inside a 16:9 region. The game keeps its full-width 3D view.

- [Launcher.cpp](Source/Launcher.cpp) reads the game's installation path from Windows or accepts an explicit path to barony.exe. It checks the game, SDL2, GLEW and the local HUD DLL against their expected SHA-256 hashes before starting the game.
- The launcher sets `SDL_DYNAMIC_API` in its own environment so the new game process inherits the path to the local DLL. It restores the launcher's environment immediately after the launch request. It leaves system settings and installed game files unchanged.
- [UltrawideHUD.cpp](Source/UltrawideHUD.cpp) delegates SDL initialization to the existing SDL2 library. On a matching game and library build, it adjusts the in-memory UI dimensions, wraps selected SDL calls and changes the OpenGL viewport for the UI pass. It also remaps horizontal pointer coordinates. These changes last for that game process only.
- [version.hpp](Source/version.hpp) contains the game and library fingerprints and uses the Windows BCrypt API for SHA-256. [Build.ps1](Source/Build.ps1) builds the DLL and embeds its digest in the launcher.
- The launcher and HUD module contain no network client, downloader or updater. Barony and Steam retain their own normal functionality.

## Reproduce the two published binaries

Use a fresh checkout and a new PowerShell session. The reference build used Windows x64, PowerShell 7.7.0 and the MSYS2 **MINGW64** toolchain. PowerShell 7.3 or newer is required by the script. The MSYS2 packages used for verification are listed below.

| Component | Package | Version |
| --- | --- | --- |
| C++ compiler | `mingw-w64-x86_64-gcc` | 16.1.0-5 |
| Linker | `mingw-w64-x86_64-binutils` | 2.46-3 |
| SDL2 headers | `mingw-w64-x86_64-SDL2` | 2.32.10-1 |

The English release reused the tested DLL from the first build. Its original source and output names were `Centre.cpp` and `Centre.dll`. The file was renamed to `UltrawideHUD.dll` for distribution. Its internal export name still reflects the original name. The commands below reproduce those names and the original linker timestamp using `SOURCE_DATE_EPOCH`. They build the DLL from source before invoking `-LauncherOnly`.

From the directory containing this README, run the following in PowerShell. Adjust the MSYS2 installation path if needed. Keep the relative compiler paths as shown.

```powershell
$ErrorActionPreference = 'Stop'
$env:Path = "C:\msys64\mingw64\bin;$env:Path"
$env:SOURCE_DATE_EPOCH = '1798646593'
Push-Location -LiteralPath .\Source
try {
    Copy-Item -LiteralPath .\UltrawideHUD.cpp -Destination .\Centre.cpp
    g++.exe -std=c++17 -O2 -Wall -static -s -shared .\Centre.cpp -o ..\Centre.dll -lbcrypt -lopengl32
    if ($LASTEXITCODE -ne 0) { throw 'HUD compilation failed.' }
    Rename-Item -LiteralPath ..\Centre.dll -NewName UltrawideHUD.dll
    .\Build.ps1 -LauncherOnly
} finally {
    Pop-Location
}
Get-FileHash -Algorithm SHA256 -LiteralPath .\UltrawideHUD.dll, .\Play-Barony.exe | Format-List Path, Hash
```

### SHA-256 reference values

A clean build from these source files matched both distributed binaries byte for byte with the toolchain above. Other toolchain versions may produce different output.

| Release file | SHA-256 |
| --- | --- |
| `UltrawideHUD.dll` | `021C699C5DC6F497AAF9D0FDF08CFA4891B47D1EEC08C1A1D74A2D44F01D6942` |
| `Play-Barony.exe` | `8E1DD767816755BCCED57E77916E432FCDBE2F874F88E8868A70ABCED4AA033A` |
| Original distribution ZIP, `Barony-Ultrawide-HUD-1.0.0-Steam-5.0.2.zip` | `711EBF31AECD2DBBE03DD048BF8E61E652A0D81E0398D92A4FD62D333AA16C41` |

The ZIP digest identifies the original local distribution archive. A GitHub source download will have a different digest.

## Routine developer build

For a regular rebuild, run `.\Source\Build.ps1` in a separate clean checkout. This builds both files using the current English names and omits the linker timestamp. This changes the DLL digest and therefore the launcher that embeds it. Use the release procedure above when comparing the original files.

## Credits and disclosure

OpenAI's ChatGPT and Codex generated the launcher, HUD code, build script and documentation. The mod author defined the layout, tested iterations in game and reported issues. Thanks to Turning Wheel for [Barony's public source code](https://github.com/TurningWheel/Barony).
