# Copyright (c) 2026 Vanan Andreas.

# Starts the packaged Windows game as the listen server host on the arena (-SwarmHost). Other arguments pass through to the game,
# for example -SwarmScene=Fight5m, -SwarmRamp and -SwarmAutopilot=<seed>.
#   .\RunHost.ps1 -SwarmScene=Fight5m
param(
    [int]$Port = 7777,
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$GameArgs
)

. $PSScriptRoot/SetupEnv.ps1

$exe = Get-ChildItem (Join-Path $projectRoot "Packaged\Windows") -Filter "VA_Swarmer*.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $exe) { throw "No packaged Windows game in Packaged\Windows. Run PackageGame.ps1 first." }
& $exe.FullName -SwarmHost "-port=$Port" -log @GameArgs
