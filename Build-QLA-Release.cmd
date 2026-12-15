@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0code\tools\Build-QLA-Release.ps1" %*
set "RESULT=%ERRORLEVEL%"
if /i not "%QLA_NO_PAUSE%"=="1" pause
exit /b %RESULT%
