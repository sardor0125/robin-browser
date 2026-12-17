@echo off
rem ===========================================================================
rem  Robin Browser'ni ochish (Debug). Avval build.cmd bilan yig'ing.
rem  Qt DLL'lari Qt papkasidan olinadi, shuning uchun PATH ga Qt\bin qo'shiladi.
rem    run.cmd
rem    run.cmd /qt "C:\Qt\6.8.3\msvc2022_64"
rem ===========================================================================
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul

set "SELF=%~nx0"
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BUILD_DIR=%ROOT%\build-debug"
set "QT_DIR="
if /i "%~1"=="/qt" set "QT_DIR=%~2"

if not defined QT_DIR if defined ROBIN_QT_DIR set "QT_DIR=!ROBIN_QT_DIR!"
if not defined QT_DIR if exist "%BUILD_DIR%\robin-qt-dir.txt" (
    for /f "usebackq delims=" %%Q in ("%BUILD_DIR%\robin-qt-dir.txt") do if not defined QT_DIR set "QT_DIR=%%Q"
)
if not defined QT_DIR goto no_qt
if not exist "!QT_DIR!\bin" goto no_qt

set "EXE=%BUILD_DIR%\src\Robin.exe"
if not exist "!EXE!" set "EXE=%BUILD_DIR%\src\Debug\Robin.exe"
if not exist "!EXE!" (
    set "ERR=Robin.exe topilmadi. Avval: build.cmd"
    goto fail
)
for %%D in ("!EXE!") do set "EXE_DIR=%%~dpD"
set "EXE_DIR=!EXE_DIR:~0,-1!"
set "PATH=!QT_DIR!\bin;!PATH!"
echo Robin ishga tushyapti: !EXE!
start "" /d "!EXE_DIR!" "!EXE!"
endlocal
exit /b 0

:no_qt
set "ERR=Qt papkasi topilmadi. Avval build.cmd ni ishga tushiring yoki: run.cmd /qt "C:\Qt\6.8.3\msvc2022_64""
goto fail

:fail
echo.
echo XATO: !ERR!
echo %CMDCMDLINE% | find /i "%SELF%" >nul && pause
endlocal
exit /b 1
