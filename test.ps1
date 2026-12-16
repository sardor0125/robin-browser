<#
.SYNOPSIS
    Robin Browser sinovlari (CTest). Avval .\build.ps1 bilan yig'ing.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\test.ps1              # hammasi (29 ta)
    powershell -ExecutionPolicy Bypass -File .\test.ps1 -Label core  # faqat tarix yadrosi (Qt'siz, 25 ta)
    powershell -ExecutionPolicy Bypass -File .\test.ps1 -Label gui   # WebEngine sinovlari (4 ta)
#>
[CmdletBinding()]
param(
    [ValidateSet("all", "core", "gui")]
    [string]$Label = "all",
    [string]$QtDir = "",
    [string]$BuildDir = "",
    [ValidateSet("Debug")]
    [string]$Config = "Debug",
    # Faqat nomida shu matn bor sinovlar (masalan: tarix_json)
    [string]$Filter = ""
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
if ([string]::IsNullOrEmpty($BuildDir)) { $BuildDir = Join-Path $Root "build-debug" }

function Fail([string]$text) {
    Write-Host ""
    Write-Host "XATO: $text" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path (Join-Path $BuildDir "CTestTestfile.cmake"))) {
    Fail "Yig'ilgan loyiha topilmadi ($BuildDir). Avval: .\build.ps1"
}

# Qt yo'li: parametr -> ROBIN_QT_DIR -> build.ps1 eslab qolgan yo'l
if ([string]::IsNullOrEmpty($QtDir) -and $env:ROBIN_QT_DIR) { $QtDir = $env:ROBIN_QT_DIR }
$remembered = Join-Path $BuildDir "robin-qt-dir.txt"
if ([string]::IsNullOrEmpty($QtDir) -and (Test-Path $remembered)) {
    $QtDir = (Get-Content -LiteralPath $remembered -Raw).Trim()
}
if ([string]::IsNullOrEmpty($QtDir) -or -not (Test-Path (Join-Path $QtDir "bin"))) {
    Fail "Qt papkasi topilmadi. Bering: .\test.ps1 -QtDir `"C:\Qt\6.8.3\msvc2022_64`""
}
# Sinov dasturlari Qt DLL'larini shu yerdan topadi (windeployqt ishlatilmaydi).
$env:PATH = "$QtDir\bin;$env:PATH"

# ctest: PATH'da bo'lmasa, CMake keshidagi cmake.exe yonidan olinadi.
$ctest = (Get-Command ctest.exe -ErrorAction SilentlyContinue).Source
if (-not $ctest) {
    $line = Select-String -Path (Join-Path $BuildDir "CMakeCache.txt") -Pattern '^CMAKE_COMMAND:INTERNAL=(.*)$' |
        Select-Object -First 1
    if ($line) {
        $candidate = Join-Path (Split-Path $line.Matches[0].Groups[1].Value) "ctest.exe"
        if (Test-Path $candidate) { $ctest = $candidate }
    }
}
if (-not $ctest) { Fail "ctest.exe topilmadi. CMake o'rnatilganini tekshiring." }

$ctestArgs = @("--test-dir", $BuildDir, "-C", $Config, "--output-on-failure")
if ($Label -ne "all") { $ctestArgs += @("-L", $Label) }
if ($Filter) { $ctestArgs += @("-R", $Filter) }

Write-Host "==> Sinovlar: $Label  (Qt: $QtDir)" -ForegroundColor Cyan
& $ctest @ctestArgs
$code = $LASTEXITCODE
if ($code -ne 0) {
    Fail ("Ba'zi sinovlar o'tmadi. Batafsil: $BuildDir\Testing\Temporary\LastTest.log`n" +
          "Bitta sinovni qayta ishga tushirish: .\test.ps1 -Filter <nomi>")
}
Write-Host ""
Write-Host "Barcha tanlangan sinovlar o'tdi." -ForegroundColor Green
