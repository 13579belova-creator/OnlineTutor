@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
if not exist "bin\Release\School.exe" call build.bat
if not exist "bin\Release\School.exe" exit /b 1
"bin\Release\School.exe" --create-login 200
pause
