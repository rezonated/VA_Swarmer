# Copyright (c) 2026 Vanan Andreas.

# Starts the packaged Windows game and joins a host. Other arguments pass through to the game.
#   .\RunClient.ps1 -HostAddress 192.168.1.20
param(
    [Parameter(Mandatory = $true)][string]$HostAddress,
    [int]$Port = 7777,
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$GameArgs
)

. $PSScriptRoot/SetupEnv.ps1

$exe = Get-ChildItem (Join-Path $projectRoot "Packaged\Windows") -Filter "VA_Swarmer*.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $exe) { throw "No packaged Windows game in Packaged\Windows. Run PackageGame.ps1 first." }
& $exe.FullName "-SwarmJoin=$($HostAddress):$Port" -log @GameArgs
