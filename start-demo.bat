@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
set "ONLINETUTOR_DEMO=1"
echo Учебный режим: используйте только вымышленные данные.
call start.bat
