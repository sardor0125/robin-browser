@echo off
rem ===========================================================================
rem  Robin Browser - Debug (ishlab chiqish) yig'ish skripti, cmd uchun.
rem  Windows 11, MSVC 2022 x64, Qt 6.8+.
rem
rem  Ishlatish (loyiha papkasida, oddiy cmd oynasida):
rem    build.cmd                                     yig'ish
rem    build.cmd /qt "C:\Qt\6.8.3\msvc2022_64"       Qt papkasini ko'rsatib yig'ish
rem    build.cmd /run                                yig'ib, Robin.exe ni ochish
rem    build.cmd /clean                              build-debug ni o'chirib, noldan
rem    build.cmd /notests                            sinovlarsiz, tezroq
rem    build.cmd /guiwin                             GUI sinovlari oddiy oynalarda
rem
rem  Qt papkasi tartib bo'yicha qidiriladi: /qt -> ROBIN_QT_DIR -> Qt6_DIR ->
rem  C:\Qt\6.*\msvc2022_64 ichidan eng yangisi.
rem  Release paket, windeployqt va installer bu skriptda YO'Q - faqat ruxsat bilan.
rem ===========================================================================
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul

set "SELF=%~nx0"
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BUILD_DIR=%ROOT%\build-debug"
set "CONFIG=Debug"
set "QT_DIR="
set "QT_SOURCE=/qt parametri"
set "DO_CLEAN=0"
set "DO_RUN=0"
set "TESTS_FLAG=ON"
set "GUI_PLATFORM=offscreen"

rem ---------------------------------------------------------------- parametrlar
:args
if "%~1"=="" goto args_done
if /i "%~1"=="/clean"   ( set "DO_CLEAN=1" & shift & goto args )
if /i "%~1"=="/run"     ( set "DO_RUN=1" & shift & goto args )
if /i "%~1"=="/notests" ( set "TESTS_FLAG=OFF" & shift & goto args )
if /i "%~1"=="/guiwin"  ( set "GUI_PLATFORM=windows" & shift & goto args )
if /i "%~1"=="/qt" (
    if "%~2"=="" ( set "ERR=/qt dan keyin Qt papkasini yozing." & goto fail )
    set "QT_DIR=%~2"
    shift & shift & goto args
)
if /i "%~1"=="/?" goto usage
if /i "%~1"=="/help" goto usage
set "ERR=Noma'lum parametr: %~1   (yordam: build.cmd /?)"
goto fail
:args_done

rem ---------------------------------------------------------------- 1. Qt papkasi
echo.
echo ==^> Qt papkasini qidiryapman
if not defined QT_DIR if defined ROBIN_QT_DIR (
    set "QT_DIR=!ROBIN_QT_DIR!"
    set "QT_SOURCE=ROBIN_QT_DIR"
)
if not defined QT_DIR if defined Qt6_DIR call :from_qt6dir
if not defined QT_DIR call :scan_c_qt
if not defined QT_DIR (
    set "ERR=Qt topilmadi. Qt 6.8+ (MSVC 2022 64-bit + Qt WebEngine) o'rnating va yo'lini bering:  build.cmd /qt "C:\Qt\6.8.3\msvc2022_64""
    goto fail
)
if "!QT_DIR:~-1!"=="\" set "QT_DIR=!QT_DIR:~0,-1!"
if "!QT_DIR:~-1!"=="/" set "QT_DIR=!QT_DIR:~0,-1!"
if not exist "!QT_DIR!\lib\cmake\Qt6\Qt6Config.cmake" (
    set "ERR='!QT_DIR!' Qt to'plami emas (lib\cmake\Qt6\Qt6Config.cmake yo'q). To'g'ri misol: C:\Qt\6.8.3\msvc2022_64 (mingw_64 emas)."
    goto fail
)
echo "%QT_DIR%" | find /i "msvc" >nul || echo Ogohlantirish: papka nomida msvc yo'q. Robin MSVC 2022 x64 to'plami bilan yig'iladi.

set "MISSING="
for %%M in (Qt6WebEngineWidgets Qt6WebEngineCore Qt6Sql Qt6Svg Qt6Network) do (
    if not exist "!QT_DIR!\lib\cmake\%%M" set "MISSING=!MISSING! %%M"
)
if defined MISSING (
    set "ERR=Qt modullari topilmadi:!MISSING!. Qt Maintenance Tool -> Add or remove components -> Qt 6.8.x -> Qt WebEngine va MSVC 2022 64-bit ni belgilang."
    goto fail
)

set "QT_VERSION=?"
if exist "!QT_DIR!\lib\cmake\Qt6\Qt6ConfigVersion.cmake" (
    for /f tokens^=2^ delims^=^" %%V in ('findstr /c:"set(PACKAGE_VERSION " "!QT_DIR!\lib\cmake\Qt6\Qt6ConfigVersion.cmake"') do (
        if "!QT_VERSION!"=="?" set "QT_VERSION=%%V"
    )
)
echo Qt: !QT_DIR!  (versiya !QT_VERSION!, manba: !QT_SOURCE!)
if not "!QT_VERSION!"=="?" (
    for /f "tokens=1,2 delims=." %%A in ("!QT_VERSION!") do (
        set /a "QT_KEY=%%A*100+%%B" 2>nul
    )
    if !QT_KEY! LSS 608 echo Ogohlantirish: Qt !QT_VERSION!. Tavsiya - 6.8 yoki yangiroq.
)

rem ---------------------------------------------------------------- 2. MSVC muhiti
echo.
echo ==^> Visual Studio 2022 C++ muhitini tayyorlayapman
set "VS_PATH="
set "VS_MAJOR=17"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "!VSWHERE!" (
    for /f "usebackq delims=" %%P in (`""!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -version [17.0,18.0) -property installationPath"`) do (
        if not defined VS_PATH set "VS_PATH=%%P"
    )
    if not defined VS_PATH (
        for /f "usebackq delims=" %%P in (`""!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do (
            if not defined VS_PATH set "VS_PATH=%%P"
        )
    )
)
if defined VS_PATH (
    for /f "usebackq tokens=1 delims=." %%V in (`""!VSWHERE!" -path "!VS_PATH!" -property installationVersion"`) do set "VS_MAJOR=%%V"
)

set "HAVE_CL=0"
where cl.exe >nul 2>&1 && set "HAVE_CL=1"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" if "!HAVE_CL!"=="1" (
    echo MSVC x64 muhiti allaqachon yoqilgan ^(Developer Command Prompt^).
    goto msvc_ready
)
if not defined VS_PATH (
    set "ERR=Visual Studio 2022 (yoki Build Tools 2022) C++ komponenti topilmadi. Visual Studio Installer -> Desktop development with C++ va Windows 11 SDK ni o'rnating."
    goto fail
)
set "VCVARS=!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat"
if not exist "!VCVARS!" ( set "ERR=vcvars64.bat topilmadi: !VCVARS!" & goto fail )
echo Visual Studio: !VS_PATH!
call "!VCVARS!" >nul 2>&1
where cl.exe >nul 2>&1 || (
    set "ERR=cl.exe topilmadi. Visual Studio Installer'da MSVC v143 - VS 2022 C++ x64/x86 build tools belgilanganini tekshiring."
    goto fail
)
:msvc_ready
if not defined WindowsSdkDir (
    set "ERR=Windows SDK topilmadi. Visual Studio Installer'da Windows 11 SDK ni belgilang."
    goto fail
)

rem ---------------------------------------------------------------- 3. CMake va Ninja
echo.
echo ==^> CMake va Ninja'ni qidiryapman
set "QT_TOOLS="
for %%R in ("!QT_DIR!\..\..") do set "QT_TOOLS=%%~fR\Tools"
set "VS_CMAKE="
if defined VS_PATH set "VS_CMAKE=!VS_PATH!\Common7\IDE\CommonExtensions\Microsoft\CMake"

set "CMAKE="
for /f "delims=" %%C in ('where cmake.exe 2^>nul') do if not defined CMAKE set "CMAKE=%%C"
if not defined CMAKE if exist "!QT_TOOLS!\CMake_64\bin\cmake.exe" set "CMAKE=!QT_TOOLS!\CMake_64\bin\cmake.exe"
if not defined CMAKE if defined VS_CMAKE if exist "!VS_CMAKE!\CMake\bin\cmake.exe" set "CMAKE=!VS_CMAKE!\CMake\bin\cmake.exe"
if not defined CMAKE (
    set "ERR=CMake topilmadi. Qt Maintenance Tool -> Developer and Designer Tools -> CMake ni o'rnating (yoki cmake.org dan 3.21+)."
    goto fail
)
set "NINJA="
for /f "delims=" %%N in ('where ninja.exe 2^>nul') do if not defined NINJA set "NINJA=%%N"
if not defined NINJA if exist "!QT_TOOLS!\Ninja\ninja.exe" set "NINJA=!QT_TOOLS!\Ninja\ninja.exe"
if not defined NINJA if defined VS_CMAKE if exist "!VS_CMAKE!\Ninja\ninja.exe" set "NINJA=!VS_CMAKE!\Ninja\ninja.exe"
echo CMake: !CMAKE!
if defined NINJA ( echo Ninja: !NINJA! ) else ( echo Ninja topilmadi - Visual Studio generatoridan foydalanaman. )

rem ---------------------------------------------------------------- 4. Sozlash
if "!DO_CLEAN!"=="1" if exist "!BUILD_DIR!" (
    echo.
    echo ==^> Eski yig'ish papkasini o'chiryapman: !BUILD_DIR!
    rmdir /s /q "!BUILD_DIR!"
)

if exist "!BUILD_DIR!\CMakeCache.txt" (
    set "OLD_GEN="
    for /f "tokens=2 delims==" %%G in ('findstr /b /c:"CMAKE_GENERATOR:INTERNAL=" "!BUILD_DIR!\CMakeCache.txt"') do set "OLD_GEN=%%G"
    set "OLD_IS_NINJA=0"
    if "!OLD_GEN!"=="Ninja" set "OLD_IS_NINJA=1"
    set "WANT_NINJA=0"
    if defined NINJA set "WANT_NINJA=1"
    if defined OLD_GEN if not "!OLD_IS_NINJA!"=="!WANT_NINJA!" (
        set "ERR='!BUILD_DIR!' boshqa generator bilan yaratilgan. Qayta yig'ish uchun: build.cmd /clean"
        goto fail
    )
)

echo.
echo ==^> CMake sozlamoqda (!CONFIG!)
set "QT_FWD=!QT_DIR:\=/!"
if defined NINJA (
    set "NINJA_FWD=!NINJA:\=/!"
    "!CMAKE!" -S "!ROOT!" -B "!BUILD_DIR!" -G Ninja "-DCMAKE_MAKE_PROGRAM=!NINJA_FWD!" -DCMAKE_BUILD_TYPE=!CONFIG! "-DCMAKE_PREFIX_PATH=!QT_FWD!" -DROBIN_BUILD_GUI=ON -DROBIN_BUILD_TESTS=!TESTS_FLAG! -DROBIN_GUI_TEST_PLATFORM=!GUI_PLATFORM!
) else (
    set "VS_GEN=Visual Studio 17 2022"
    if "!VS_MAJOR!"=="18" set "VS_GEN=Visual Studio 18 2026"
    "!CMAKE!" -S "!ROOT!" -B "!BUILD_DIR!" -G "!VS_GEN!" -A x64 "-DCMAKE_PREFIX_PATH=!QT_FWD!" -DROBIN_BUILD_GUI=ON -DROBIN_BUILD_TESTS=!TESTS_FLAG! -DROBIN_GUI_TEST_PLATFORM=!GUI_PLATFORM!
)
if errorlevel 1 (
    set "ERR=CMake sozlash xatosi (yuqoridagi xato qatorlarini o'qing). Ko'p uchraydigan sabablar: Qt WebEngine o'rnatilmagan, noto'g'ri Qt papkasi, eski build papkasi (build.cmd /clean)."
    goto fail
)

rem ---------------------------------------------------------------- 5. Yig'ish
echo.
echo ==^> Yig'yapman (!CONFIG!). Birinchi marta bir necha daqiqa olishi mumkin
"!CMAKE!" --build "!BUILD_DIR!" --config !CONFIG! --parallel
if errorlevel 1 (
    set "ERR=Yig'ish xatosi. Birinchi 'error' qatorini toping (fayl nomi va qator raqami bilan) - shu sabab."
    goto fail
)

rem test.cmd uchun Qt yo'lini eslab qolamiz.
> "%BUILD_DIR%\robin-qt-dir.txt" echo(!QT_DIR!

set "EXE=!BUILD_DIR!\src\Robin.exe"
if not exist "!EXE!" set "EXE=!BUILD_DIR!\src\!CONFIG!\Robin.exe"
if not exist "!EXE!" ( set "ERR=Robin.exe topilmadi (!BUILD_DIR! ichida)." & goto fail )

echo.
echo Tayyor: !EXE!
echo Ishga tushirish:  build.cmd /run    yoki  run.cmd
echo Sinovlar:         test.cmd

if "!DO_RUN!"=="1" (
    echo.
    echo ==^> Robin ishga tushyapti
    set "PATH=!QT_DIR!\bin;!PATH!"
    for %%D in ("!EXE!") do set "EXE_DIR=%%~dpD"
    set "EXE_DIR=!EXE_DIR:~0,-1!"
    start "" /d "!EXE_DIR!" "!EXE!"
)
call :maybe_pause
endlocal
exit /b 0

rem ===========================================================================
:from_qt6dir
rem Qt6_DIR odatda ...\msvc2022_64\lib\cmake\Qt6 ni ko'rsatadi - uch pog'ona yuqoriga.
if exist "%Qt6_DIR%\lib\cmake\Qt6" (
    set "QT_DIR=%Qt6_DIR%"
) else (
    for %%R in ("%Qt6_DIR%\..\..\..") do set "QT_DIR=%%~fR"
)
set "QT_SOURCE=Qt6_DIR"
exit /b 0

:scan_c_qt
if not exist "C:\Qt" exit /b 0
set "BEST_KEY=-1"
for /d %%D in ("C:\Qt\6.*") do (
    if exist "%%~fD\msvc2022_64\lib\cmake\Qt6\Qt6Config.cmake" (
        set "MAJ=0" & set "MIN=0" & set "PAT=0"
        for /f "tokens=1-3 delims=." %%A in ("%%~nxD") do (
            set "MAJ=%%A" & set "MIN=%%B" & set "PAT=%%C"
        )
        if not defined MIN set "MIN=0"
        if not defined PAT set "PAT=0"
        set /a "KEY=MAJ*1000000+MIN*1000+PAT" 2>nul
        if !KEY! GTR !BEST_KEY! (
            set "BEST_KEY=!KEY!"
            set "QT_DIR=%%~fD\msvc2022_64"
            set "QT_SOURCE=C:\Qt ichidan avtomatik"
        )
    )
)
exit /b 0

:usage
echo.
echo Robin Browser - Debug yig'ish (cmd)
echo.
echo   build.cmd [/qt "C:\Qt\6.8.3\msvc2022_64"] [/run] [/clean] [/notests] [/guiwin]
echo.
echo   /qt PAPKA   Qt to'plami papkasi (msvc2022_64)
echo   /run        yig'ilgandan keyin Robin.exe ni ochish
echo   /clean      build-debug ni o'chirib, noldan yig'ish
echo   /notests    sinovlarsiz, tezroq yig'ish
echo   /guiwin     GUI sinovlari oddiy oynalarda (offscreen o'rniga)
endlocal
exit /b 0

:fail
echo.
echo XATO: !ERR!
call :maybe_pause
endlocal
exit /b 1

:maybe_pause
rem Explorer'da ikki marta bosib ochilgan bo'lsa, oyna darhol yopilib qolmasin.
echo %CMDCMDLINE% | find /i "%SELF%" >nul && pause
exit /b 0
