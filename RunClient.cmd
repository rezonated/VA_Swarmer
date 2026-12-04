@echo off
rem Passes its arguments to Tools\Scripts\RunClient.ps1
PowerShell.exe -NoProfile -NoLogo -ExecutionPolicy Bypass -File "%~dp0Tools\Scripts\RunClient.ps1" %*
if %ERRORLEVEL% neq 0 (pause)
