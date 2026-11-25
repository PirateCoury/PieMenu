#Requires -Version 5.1
<#
.SYNOPSIS
    Configure and build PieMenu (development entry point).

.DESCRIPTION
    Step 1 (configure): CMake reads CMakeLists.txt, checks Qt/compiler,
                        and generates a real build system into build\<config>\
    Step 2 (build):     drives that build system -> compiles with MSVC.

    CMake itself never compiles: configure = generate, build = compile.

.PARAMETER QtRoot
    Qt kit directory containing bin\qmake.exe, e.g. C:\Qt\6.5.3\msvc2019_64
    Falls back to environment variable QT_ROOT_DIR.

.PARAMETER Config
    Debug (default) / Release / RelWithDebInfo.

.PARAMETER Generator
    CMake generator. Default "Visual Studio 17 2022" - works from any shell
    because CMake locates the MSVC toolchain by itself. Ninja also works but
    must run inside a VS developer prompt (cl.exe on PATH).

.PARAMETER Clean
    Remove the build directory before configuring (full rebuild).

.EXAMPLE
    .\scripts\build.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64
    .\scripts\build.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64 -Config Release -Clean
#>
[CmdletBinding()]
param(
    [string]$QtRoot = $env:QT_ROOT_DIR,
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Config = "Debug",
    [string]$Generator = "Visual Studio 17 2022",
    [switch]$Clean
)

$ErrorActionPreference = "Stop"

$RootDir  = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RootDir ("build\" + $Config.ToLower())

# ---------- precondition checks ----------
if (-not $QtRoot) {
    throw "Qt root not set. Use: -QtRoot C:\Qt\6.5.3\msvc2019_64  (or set env QT_ROOT_DIR)"
}
$qmakePath = Join-Path $QtRoot "bin\qmake.exe"
if (-not (Test-Path $qmakePath)) {
    throw "QtRoot looks wrong: '$QtRoot' (bin\qmake.exe not found). Point it at the MSVC kit dir, e.g. C:\Qt\6.5.3\msvc2019_64"
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw "cmake not found in PATH. Install CMake >= 3.21 (see docs/01)."
}

Write-Host "== PieMenu build | Config=$Config | Generator=$Generator ==" -ForegroundColor Cyan
Write-Host "   QtRoot  : $QtRoot"
Write-Host "   BuildDir: $BuildDir"

# ---------- configure ----------
if ($Clean -and (Test-Path $BuildDir)) {
    Remove-Item -Recurse -Force $BuildDir
}

$configureArgs = @("-S", $RootDir, "-B", $BuildDir, "-G", $Generator)
if ($Generator -like "Visual Studio*") {
    $configureArgs += @("-A", "x64")   # 64-bit, must match Qt msvc*_64 kits
} else {
    # single-config generators (Ninja...) fix the build type at configure time
    $configureArgs += "-DCMAKE_BUILD_TYPE=$Config"
}
$configureArgs += "-DCMAKE_PREFIX_PATH=$QtRoot"

cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    throw "CMake configure failed. Common causes: wrong -QtRoot, VS C++ workload missing. See docs/01 troubleshooting table."
}

# ---------- build ----------
cmake --build $BuildDir --config $Config
if ($LASTEXITCODE -ne 0) {
    throw "Build failed. Scroll up to the FIRST error line."
}

$exe = Get-ChildItem -Path (Join-Path $BuildDir "bin") -Recurse -Filter "PieMenu.exe" |
       Select-Object -First 1
if ($exe) {
    Write-Host "== Build OK: $($exe.FullName) ==" -ForegroundColor Green
} else {
    throw "Build reported success but PieMenu.exe was not found under $BuildDir\bin"
}
