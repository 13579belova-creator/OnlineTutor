@echo off
setlocal
chcp 65001 >nul
title onlineTutor
cd /d "%~dp0" || goto incomplete
if not exist "data\demo.sql" goto incomplete
if not exist "web\style.css" goto incomplete
if not exist "web\study.svg" goto incomplete
if not exist "web\assets\tutors.png" goto incomplete
if exist "bin\Release\School.exe" goto compiled
if exist "School.exe" goto bundled
if not exist "build.bat" goto incomplete
echo В папке нет School.exe. Собираю проект в Visual Studio 2022.
call build.bat
if not exist "bin\Release\School.exe" goto failed

:compiled
set "APP=bin\Release\School.exe"
goto run

:bundled
set "APP=School.exe"

:run
echo onlineTutor. Оставьте это окно открытым.
echo Если вкладка не появилась, вставьте в браузер полный адрес, который появится ниже.
"%APP%"
if not "%errorlevel%"=="0" goto failed
exit /b 0

:incomplete
echo.
echo Для запуска нужны все файлы проекта. Возможно, открыт сам ZIP.
echo Перейдите в Загрузки. Нажмите правой кнопкой на ZIP и выберите «Извлечь всё...».
echo Откройте извлечённую папку onlineTutor и запустите в ней start.bat.
echo Рядом должны находиться папки data и web.
goto stop

:failed
echo.
echo Не удалось запустить сайт. Проверьте сообщение выше.
echo Если установлена Visual Studio 2022, откройте School.sln и нажмите Ctrl+F5.
:stop
echo Текущая папка
cd
pause
exit /b 1
