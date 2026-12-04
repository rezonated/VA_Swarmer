@echo off
rem Passes its arguments to Tools\Scripts\MakeLanCert.ps1
pwsh.exe -NoProfile -NoLogo -ExecutionPolicy Bypass -File "%~dp0Tools\Scripts\MakeLanCert.ps1" %*
if %ERRORLEVEL% neq 0 (pause)
