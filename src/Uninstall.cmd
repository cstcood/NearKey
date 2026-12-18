@echo off
setlocal
cd /d "%~dp0"
echo This removes NearKey PC, the sign-in option, and saved settings.
choice /M "Uninstall NearKey PC"
if errorlevel 2 exit /b
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -File "%~dp0manage.ps1" -Mode Remove
pause
