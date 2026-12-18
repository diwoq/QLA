@echo off
setlocal
python.exe -I -B "%~dp0..\launcher\signing.py" sign
set "rc=%errorlevel%"
pause
exit /b %rc%
