# Builds UEVR_GTAVCDE.dll with MinGW-w64 g++ (Strawberry Perl ships one) and copies it into the UEVR profile.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force build | Out-Null
g++ -std=c++20 -O2 -shared -Iinclude -DNDEBUG -D_WINDOWS -D_USRDLL -Wno-conversion-null `
    -o build\UEVR_GTAVCDE.dll `
    CameraController.cpp GTAVCDE_Plugin.cpp MemoryManager.cpp PlayerManager.cpp SettingsManager.cpp Utilities.cpp WeaponManager.cpp `
    -static -static-libgcc -static-libstdc++ -s
if ($LASTEXITCODE -ne 0) { throw "build failed" }
foreach ($game in 'ViceCity', 'LibertyCity') {
    $profile = Join-Path $env:APPDATA "UnrealVRMod\$game\plugins"
    New-Item -ItemType Directory -Force $profile | Out-Null
    Copy-Item build\UEVR_GTAVCDE.dll $profile -Force
    Write-Host "Built and installed to $profile"
}

