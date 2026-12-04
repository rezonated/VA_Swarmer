@echo off
rem Passes its arguments to Tools\Scripts\RunHost.ps1
PowerShell.exe -NoProfile -NoLogo -ExecutionPolicy Bypass -File "%~dp0Tools\Scripts\RunHost.ps1" %*
if %ERRORLEVEL% neq 0 (pause)
