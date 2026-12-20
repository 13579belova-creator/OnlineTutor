@echo off
setlocal
cd /d "%~dp0"
set "APP=School.exe"
if exist "bin\Release\School.exe" set "APP=bin\Release\School.exe"
if not exist "%APP%" call build.bat
if exist "bin\Release\School.exe" set "APP=bin\Release\School.exe"
if not exist "%APP%" exit /b 1
"%APP%" --test
pause
