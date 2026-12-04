# Copyright (c) 2026 Vanan Andreas.

# Packages the game for Win64 or Wasm into Packaged\<platform folder>.
#   .\PackageGame.ps1 -Platform Wasm -Config Shipping
param(
    [ValidateSet("DebugGame", "Development", "Shipping")][string]$Config = "Development",
    [ValidateSet("Win64", "Wasm")][string]$Platform = "Win64",
    # UE 5.9 packages Wasm with emscripten 6.0.10 only
    [string]$EmsdkRoot = "C:\emsdk-6.0.10"
)

. $PSScriptRoot/SetupEnv.ps1

$archiveDir = Join-Path $projectRoot "Packaged"
if ($Platform -eq "Wasm") {
    if (-not (Test-Path $EmsdkRoot)) { throw "emscripten not found at $EmsdkRoot. Pass -EmsdkRoot." }
    $env:WASM_EMSDK_ROOT = $EmsdkRoot
    $env:EMSDK = $EmsdkRoot
}

Write-Host "============================================="
Write-Host " PACKAGE GAME - $Platform $Config"
Write-Host " Project : $projectName"
Write-Host " Archive : $archiveDir"
Write-Host "============================================="

& $uat BuildCookRun `
    -project="$uprojectPath" `
    "-platform=$Platform" `
    "-clientconfig=$Config" `
    -build `
    -cook `
    -stage `
    -package `
    -pak `
    -iostore `
    -nop4 `
    -archive `
    -archivedirectory="$archiveDir" `
    -unattended `
    -utf8output `
    "-AdditionalCookerOptions=-unattended -nopause -nosplash -nullrhi"
exit $LASTEXITCODE
