@echo off
rem ===========================================================================
rem  Robin Browser sinovlari (CTest). Avval: ishga_tushir.cmd /tests
rem
rem    test.cmd                     hammasi (29 ta)
rem    test.cmd /label core         faqat tarix yadrosi (Qt'siz, 25 ta)
rem    test.cmd /label gui          WebEngine sinovlari (4 ta)
rem    test.cmd /filter tarix_json  nomida shu matn bor sinovlar
rem    test.cmd /qt "C:\Qt\6.8.3\msvc2022_64"
rem ===========================================================================
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul

set "SELF=%~nx0"
for %%R in ("%~dp0..") do set "ROOT=%%~fR"
set "BUILD_DIR=%ROOT%\build-debug"
set "CONFIG=Debug"
set "LABEL=all"
set "FILTER="
set "QT_DIR="

:args
if "%~1"=="" goto args_done
if /i "%~1"=="/label" (
    set "LABEL=%~2"
    shift & shift & goto args
)
if /i "%~1"=="/filter" (
    set "FILTER=%~2"
    shift & shift & goto args
)
if /i "%~1"=="/qt" (
    set "QT_DIR=%~2"
    shift & shift & goto args
)
set "ERR=Noma'lum parametr: %~1   (ruxsat etilgan: /label all yoki core yoki gui, /filter MATN, /qt PAPKA)"
goto fail
:args_done

if /i not "!LABEL!"=="all" if /i not "!LABEL!"=="core" if /i not "!LABEL!"=="gui" (
    set "ERR=/label faqat all, core yoki gui bo'lishi mumkin."
    goto fail
)

if not exist "%BUILD_DIR%\CTestTestfile.cmake" (
    set "ERR=Yig'ilgan loyiha topilmadi (!BUILD_DIR!). Avval: ishga_tushir.cmd /tests"
    goto fail
)

rem Qt yo'li: /qt -> ROBIN_QT_DIR -> ishga_tushir.cmd eslab qolgan yo'l
if not defined QT_DIR if defined ROBIN_QT_DIR set "QT_DIR=!ROBIN_QT_DIR!"
if not defined QT_DIR if exist "%BUILD_DIR%\robin-qt-dir.txt" (
    for /f "usebackq delims=" %%Q in ("%BUILD_DIR%\robin-qt-dir.txt") do if not defined QT_DIR set "QT_DIR=%%Q"
)
if not defined QT_DIR goto no_qt
if not exist "!QT_DIR!\bin" goto no_qt
rem Sinov dasturlari Qt DLL'larini shu yerdan topadi (windeployqt ishlatilmaydi).
set "PATH=!QT_DIR!\bin;!PATH!"

rem ctest: PATH'da bo'lmasa, CMake keshidagi cmake.exe yonidan olinadi.
set "CTEST="
for /f "delims=" %%C in ('where ctest.exe 2^>nul') do if not defined CTEST set "CTEST=%%C"
if not defined CTEST (
    for /f "tokens=1,* delims==" %%A in ('findstr /b /c:"CMAKE_COMMAND:INTERNAL=" "%BUILD_DIR%\CMakeCache.txt"') do (
        for %%D in ("%%B") do if exist "%%~dpDctest.exe" set "CTEST=%%~dpDctest.exe"
    )
)
if not defined CTEST ( set "ERR=ctest.exe topilmadi. CMake o'rnatilganini tekshiring." & goto fail )

set "CTEST_ARGS=--test-dir "%BUILD_DIR%" -C %CONFIG% --output-on-failure --no-tests=error"
if /i not "!LABEL!"=="all" set "CTEST_ARGS=!CTEST_ARGS! -L !LABEL!"
if defined FILTER set "CTEST_ARGS=!CTEST_ARGS! -R "!FILTER!""

echo ==^> Sinovlar: !LABEL!  (Qt: !QT_DIR!)
"!CTEST!" !CTEST_ARGS!
if errorlevel 1 (
    set "ERR=Sinovlar o'tmadi yoki yig'ilmagan (sinovlar uchun: ishga_tushir.cmd /tests). Batafsil: !BUILD_DIR!\Testing\Temporary\LastTest.log . Bitta sinovni qayta: test.cmd /filter NOMI"
    goto fail
)
echo.
echo Barcha tanlangan sinovlar o'tdi.
call :maybe_pause
endlocal
exit /b 0

:no_qt
set "ERR=Qt papkasi topilmadi. Bering: test.cmd /qt "C:\Qt\6.8.3\msvc2022_64""
goto fail

:fail
echo.
echo XATO: !ERR!
call :maybe_pause
endlocal
exit /b 1

:maybe_pause
echo %CMDCMDLINE% | find /i "%SELF%" >nul && pause
exit /b 0
