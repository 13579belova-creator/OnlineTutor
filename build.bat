@echo off
setlocal
cd /d "%~dp0"
set "LOCATOR=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "DEV="
if not exist "%LOCATOR%" goto missing
for /f "usebackq tokens=*" %%I in (`call "%LOCATOR%" -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath -latest`) do set "DEV=%%I"
if not defined DEV goto missing
"%DEV%\MSBuild\Current\Bin\MSBuild.exe" School.sln /t:Build /p:Configuration=Release /p:Platform=x64 /m /nologo
if errorlevel 1 goto failed
echo Build complete. Run start.bat
exit /b 0
:missing
echo Visual Studio 2022 and Desktop development with C++ are required.
:failed
pause
exit /b 1
