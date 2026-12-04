@echo off
rem Passes its arguments to Tools\Scripts\PackageGame.ps1, for example: PackageGame.cmd -Platform Wasm -Config Shipping
PowerShell.exe -NoProfile -NonInteractive -NoLogo -ExecutionPolicy Bypass -File "%~dp0Tools\Scripts\PackageGame.ps1" %*
if %ERRORLEVEL% neq 0 (pause)
