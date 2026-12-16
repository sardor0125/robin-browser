<#
.SYNOPSIS
    Robin Browser - Debug (ishlab chiqish) yig'ish skripti. Windows 11, MSVC 2022 x64, Qt 6.8+.

.DESCRIPTION
    1. Qt papkasini topadi: -QtDir parametri, ROBIN_QT_DIR yoki Qt6_DIR muhit o'zgaruvchisi,
       oxirida C:\Qt\6.*\msvc2022_64 ichidan eng yangisini.
    2. Visual Studio 2022 C++ (MSVC x64) muhitini vswhere orqali yoqadi.
    3. CMake + Ninja bilan build-debug papkasiga yig'adi.
    Release paket, windeployqt va installer bu skriptda YO'Q - ular faqat egasining ruxsati bilan.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\build.ps1
    powershell -ExecutionPolicy Bypass -File .\build.ps1 -QtDir "C:\Qt\6.8.3\msvc2022_64" -Run
    powershell -ExecutionPolicy Bypass -File .\build.ps1 -Clean
#>
[CmdletBinding()]
param(
    # Qt to'plami papkasi, masalan C:\Qt\6.8.3\msvc2022_64
    [string]$QtDir = "",
    # Faqat Debug. Release - keyingi bosqichda, ruxsat bilan.
    [ValidateSet("Debug")]
    [string]$Config = "Debug",
    # Yig'ish papkasi (standart: loyiha ichidagi build-debug)
    [string]$BuildDir = "",
    # Yig'ish papkasini o'chirib, noldan boshlash
    [switch]$Clean,
    # Yig'ilgandan keyin Robin.exe ni ishga tushirish
    [switch]$Run,
    # Sinovlarsiz yig'ish (tezroq)
    [switch]$NoTests,
    # GUI sinovlari platformasi: offscreen (oyna ko'rinmaydi) yoki windows (oddiy oynalar)
    [ValidateSet("offscreen", "windows")]
    [string]$GuiTestPlatform = "offscreen"
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
if ([string]::IsNullOrEmpty($BuildDir)) { $BuildDir = Join-Path $Root "build-debug" }

function Write-Step([string]$text) { Write-Host ""; Write-Host "==> $text" -ForegroundColor Cyan }
function Fail([string]$text) {
    Write-Host ""
    Write-Host "XATO: $text" -ForegroundColor Red
    exit 1
}

# ---------------------------------------------------------------------------
# 1. Qt papkasi
# ---------------------------------------------------------------------------
Write-Step "Qt papkasini qidiryapman"
$qtSource = "-QtDir parametri"
if ([string]::IsNullOrEmpty($QtDir) -and $env:ROBIN_QT_DIR) { $QtDir = $env:ROBIN_QT_DIR; $qtSource = "ROBIN_QT_DIR" }
if ([string]::IsNullOrEmpty($QtDir) -and $env:Qt6_DIR) {
    # Qt6_DIR odatda ...\msvc2022_64\lib\cmake\Qt6 ni ko'rsatadi - uch pog'ona yuqoriga chiqamiz.
    $candidate = $env:Qt6_DIR
    if (Test-Path (Join-Path $candidate "lib\cmake\Qt6")) { $QtDir = $candidate }
    else { $QtDir = (Resolve-Path (Join-Path $candidate "..\..\..") -ErrorAction SilentlyContinue).Path }
    $qtSource = "Qt6_DIR"
}
if ([string]::IsNullOrEmpty($QtDir) -and (Test-Path "C:\Qt")) {
    $found = Get-ChildItem "C:\Qt" -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^6\.\d+(\.\d+)?$' } |
        Sort-Object { [version]$_.Name } -Descending |
        ForEach-Object { Join-Path $_.FullName "msvc2022_64" } |
        Where-Object { Test-Path (Join-Path $_ "lib\cmake\Qt6\Qt6Config.cmake") } |
        Select-Object -First 1
    if ($found) { $QtDir = $found; $qtSource = "C:\Qt ichidan avtomatik" }
}
if ([string]::IsNullOrEmpty($QtDir)) {
    Fail ("Qt topilmadi. Qt 6.8+ (MSVC 2022 64-bit + Qt WebEngine) o'rnating va yo'lini bering:`n" +
          "  .\build.ps1 -QtDir `"C:\Qt\6.8.3\msvc2022_64`"`n" +
          "yoki muhit o'zgaruvchisi: `$env:ROBIN_QT_DIR = `"C:\Qt\6.8.3\msvc2022_64`"")
}
$QtDir = $QtDir.TrimEnd('\', '/')
if (-not (Test-Path (Join-Path $QtDir "lib\cmake\Qt6\Qt6Config.cmake"))) {
    Fail ("'$QtDir' Qt to'plami emas (lib\cmake\Qt6\Qt6Config.cmake yo'q).`n" +
          "To'g'ri papka misoli: C:\Qt\6.8.3\msvc2022_64 (mingw_64 emas, msvc2022_64 bo'lishi kerak).")
}
if ($QtDir -notmatch 'msvc') {
    Write-Host "Ogohlantirish: '$QtDir' nomida msvc yo'q. Robin MSVC 2022 x64 to'plami bilan yig'iladi." -ForegroundColor Yellow
}
$missing = @()
foreach ($m in @("Qt6WebEngineWidgets", "Qt6WebEngineCore", "Qt6Sql", "Qt6Svg", "Qt6Network")) {
    if (-not (Test-Path (Join-Path $QtDir "lib\cmake\$m"))) { $missing += $m }
}
if ($missing.Count -gt 0) {
    Fail ("Qt modullari topilmadi: " + ($missing -join ", ") + "`n" +
          "Qt Maintenance Tool -> Add or remove components -> Qt 6.8.x -> 'Qt WebEngine' (Additional Libraries)" +
          " va 'MSVC 2022 64-bit' belgilangan bo'lsin.")
}
$qtVersion = "?"
$qtConfigVersion = Join-Path $QtDir "lib\cmake\Qt6\Qt6ConfigVersion.cmake"
if (Test-Path $qtConfigVersion) {
    $line = Select-String -Path $qtConfigVersion -Pattern 'set\(PACKAGE_VERSION "([0-9.]+)"\)' | Select-Object -First 1
    if ($line) { $qtVersion = $line.Matches[0].Groups[1].Value }
}
Write-Host "Qt: $QtDir  (versiya $qtVersion, manba: $qtSource)"
if ($qtVersion -ne "?" -and [version]$qtVersion -lt [version]"6.8") {
    Write-Host "Ogohlantirish: Qt $qtVersion. Tavsiya - 6.8 yoki yangiroq (ruxsatlar oynasi va mavzu 6.8 API'sidan foydalanadi)." -ForegroundColor Yellow
}

# ---------------------------------------------------------------------------
# 2. MSVC muhiti (cl.exe, link.exe, Windows SDK)
# ---------------------------------------------------------------------------
Write-Step "Visual Studio 2022 C++ muhitini tayyorlayapman"
$vsPath = $null
$vsMajor = 17
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    # Avval VS 2022 (17.x), bo'lmasa C++ komponenti bor eng yangi Visual Studio.
    foreach ($range in @("[17.0,18.0)", "")) {
        $vsArgs = @("-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                    "-format", "value", "-property", "installationPath")
        if ($range) { $vsArgs += @("-version", $range) }
        $vsPath = & $vswhere @vsArgs | Select-Object -First 1
        if ($vsPath) { break }
    }
    if ($vsPath) {
        $ver = & $vswhere -path $vsPath -format value -property installationVersion | Select-Object -First 1
        if ($ver -match '^(\d+)\.') { $vsMajor = [int]$Matches[1] }
    }
}
if ($env:VSCMD_ARG_TGT_ARCH -eq "x64" -and (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    Write-Host "MSVC x64 muhiti allaqachon yoqilgan (Developer PowerShell)."
} else {
    if ([string]::IsNullOrEmpty($vsPath)) {
        Fail ("Visual Studio 2022 (yoki Build Tools 2022) C++ komponenti topilmadi.`n" +
              "Visual Studio Installer -> 'Desktop development with C++' ish yukini va Windows 11 SDK ni o'rnating.")
    }
    $vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) { Fail "vcvars64.bat topilmadi: $vcvars" }
    Write-Host "Visual Studio: $vsPath"
    # vcvars64.bat o'rnatgan o'zgaruvchilarni joriy PowerShell jarayoniga ko'chiramiz.
    $envDump = & cmd.exe /s /c "`"$vcvars`" >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) { Fail "vcvars64.bat ishlamadi ($vcvars)." }
    foreach ($l in $envDump) {
        $i = $l.IndexOf('=')
        if ($i -gt 0) { [Environment]::SetEnvironmentVariable($l.Substring(0, $i), $l.Substring($i + 1), "Process") }
    }
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        Fail "cl.exe topilmadi. Visual Studio Installer'da 'MSVC v143 - VS 2022 C++ x64/x86 build tools' belgilanganini tekshiring."
    }
}
if ([string]::IsNullOrEmpty($env:WindowsSdkDir)) {
    Fail "Windows SDK topilmadi. Visual Studio Installer'da 'Windows 11 SDK' ni belgilang."
}

# ---------------------------------------------------------------------------
# 3. CMake va Ninja
# ---------------------------------------------------------------------------
Write-Step "CMake va Ninja'ni qidiryapman"
$qtTools = $null
$qtRootGuess = Resolve-Path (Join-Path $QtDir "..\..") -ErrorAction SilentlyContinue
if ($qtRootGuess) { $qtTools = Join-Path $qtRootGuess.Path "Tools" }

function Find-Tool([string]$exe, [string[]]$extra) {
    $cmd = Get-Command $exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in $extra) { if ($p -and (Test-Path $p)) { return $p } }
    return $null
}
$vsCMakeDir = $null
if ($vsPath) { $vsCMakeDir = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake" }
$cmakeExtra = @()
$ninjaExtra = @()
if ($qtTools) { $cmakeExtra += (Join-Path $qtTools "CMake_64\bin\cmake.exe"); $ninjaExtra += (Join-Path $qtTools "Ninja\ninja.exe") }
if ($vsCMakeDir) { $cmakeExtra += (Join-Path $vsCMakeDir "CMake\bin\cmake.exe"); $ninjaExtra += (Join-Path $vsCMakeDir "Ninja\ninja.exe") }

$cmake = Find-Tool "cmake.exe" $cmakeExtra
if (-not $cmake) {
    Fail "CMake topilmadi. Qt Maintenance Tool -> Developer and Designer Tools -> CMake ni o'rnating (yoki cmake.org dan 3.21+)."
}
$ninja = Find-Tool "ninja.exe" $ninjaExtra
Write-Host "CMake: $cmake"
if ($ninja) { Write-Host "Ninja: $ninja" } else { Write-Host "Ninja topilmadi - Visual Studio generatoridan foydalanaman." -ForegroundColor Yellow }

# ---------------------------------------------------------------------------
# 4. Sozlash (configure)
# ---------------------------------------------------------------------------
if ($Clean -and (Test-Path $BuildDir)) {
    Write-Step "Eski yig'ish papkasini o'chiryapman: $BuildDir"
    Remove-Item -Recurse -Force -LiteralPath $BuildDir
}

$cache = Join-Path $BuildDir "CMakeCache.txt"
if (Test-Path $cache) {
    $gen = Select-String -Path $cache -Pattern '^CMAKE_GENERATOR:INTERNAL=(.*)$' | Select-Object -First 1
    $wantNinja = [bool]$ninja
    if ($gen) {
        $isNinja = $gen.Matches[0].Groups[1].Value -eq "Ninja"
        if ($isNinja -ne $wantNinja) {
            Fail "'$BuildDir' boshqa generator bilan yaratilgan. Qayta yig'ish uchun: .\build.ps1 -Clean"
        }
    }
}

Write-Step "CMake sozlamoqda ($Config)"
$testsFlag = "ON"
if ($NoTests) { $testsFlag = "OFF" }
$cfgArgs = @("-S", $Root, "-B", $BuildDir,
             "-DCMAKE_PREFIX_PATH=$($QtDir.Replace('\', '/'))",
             "-DROBIN_BUILD_GUI=ON",
             "-DROBIN_BUILD_TESTS=$testsFlag",
             "-DROBIN_GUI_TEST_PLATFORM=$GuiTestPlatform")
if ($ninja) {
    $cfgArgs += @("-G", "Ninja", "-DCMAKE_MAKE_PROGRAM=$($ninja.Replace('\', '/'))", "-DCMAKE_BUILD_TYPE=$Config")
} else {
    $vsGenerator = "Visual Studio 17 2022"
    if ($vsMajor -eq 18) { $vsGenerator = "Visual Studio 18 2026" }
    $cfgArgs += @("-G", $vsGenerator, "-A", "x64")
}
& $cmake @cfgArgs
if ($LASTEXITCODE -ne 0) {
    Fail ("CMake sozlash xatosi (yuqoridagi qizil qatorlarni o'qing).`n" +
          "Ko'p uchraydigan sabablar: Qt WebEngine o'rnatilmagan, noto'g'ri Qt papkasi, eski build papkasi (-Clean).")
}

# ---------------------------------------------------------------------------
# 5. Yig'ish (build)
# ---------------------------------------------------------------------------
Write-Step "Yig'yapman ($Config). Birinchi marta bir necha daqiqa olishi mumkin"
& $cmake --build $BuildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) {
    Fail "Yig'ish xatosi. Birinchi 'error' qatorini toping (fayl nomi va qator raqami bilan) - shu sabab."
}

# Keyingi skriptlar (test.ps1) uchun Qt yo'lini eslab qolamiz.
Set-Content -LiteralPath (Join-Path $BuildDir "robin-qt-dir.txt") -Value $QtDir -Encoding UTF8

$exe = Join-Path $BuildDir "src\Robin.exe"
if (-not (Test-Path $exe)) { $exe = Join-Path $BuildDir "src\$Config\Robin.exe" }
if (-not (Test-Path $exe)) { Fail "Robin.exe topilmadi ($BuildDir ichida)." }

Write-Host ""
Write-Host "Tayyor: $exe" -ForegroundColor Green
Write-Host "Ishga tushirish:  .\build.ps1 -Run   (yoki pastdagi ikki qator)"
Write-Host "  `$env:PATH = `"$QtDir\bin;`$env:PATH`""
Write-Host "  & `"$exe`""
Write-Host "Sinovlar:         .\test.ps1"

if ($Run) {
    Write-Step "Robin ishga tushyapti"
    $env:PATH = "$QtDir\bin;$env:PATH"
    Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe)
}
