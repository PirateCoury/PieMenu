#Requires -Version 5.1
<#
.SYNOPSIS
    ONE-CLICK packaging: Release build -> windeployqt dependency collection -> portable zip.

.DESCRIPTION
    Pipeline:
      1. build.ps1 -Config Release      (always recompile: the package IS what you just built)
      2. copy PieMenu.exe into staging  (windeployqt analyzes this exe's import table)
      3. windeployqt                    (collect exactly-needed Qt DLLs + platform plugins
                                         + MSVC runtime installer)
      4. Compress-Archive               -> dist\PieMenu-<version>-win64.zip

    Why windeployqt is mandatory: Qt on Windows is dynamically linked. A bare exe
    fails with "could not find Qt platform plugin windows" / missing Qt6*.dll,
    because Qt needs e.g. platforms\qwindows.dll next to the exe.

.PARAMETER QtRoot
    Qt kit directory containing bin\windeployqt.exe.

.PARAMETER SkipZip
    Only produce the staging folder (build\package\...), skip zip compression.

.EXAMPLE
    .\scripts\package.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64
    .\scripts\package.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64 -SkipZip
#>
[CmdletBinding()]
param(
    [string]$QtRoot = $env:QT_ROOT_DIR,
    [switch]$SkipZip
)

$ErrorActionPreference = "Stop"
$RootDir = Split-Path -Parent $PSScriptRoot

if (-not $QtRoot) {
    throw "Qt root not set. Use: -QtRoot C:\Qt\6.5.3\msvc2019_64  (or set env QT_ROOT_DIR)"
}
$wdq = Join-Path $QtRoot "bin\windeployqt.exe"
if (-not (Test-Path $wdq)) {
    throw "windeployqt not found at '$wdq'. Point -QtRoot at the MSVC kit dir."
}

# ---------- 1) Release build ----------
& (Join-Path $PSScriptRoot "build.ps1") -QtRoot $QtRoot -Config "Release"

$exe = Get-ChildItem -Path (Join-Path $RootDir "build\release\bin") -Recurse -Filter "PieMenu.exe" |
       Select-Object -First 1
if (-not $exe) { throw "PieMenu.exe not found under build\release\bin" }

# ---------- 2) staging directory ----------
$cmakeLists = Get-Content (Join-Path $RootDir "CMakeLists.txt") -Raw
$version    = if ($cmakeLists -match 'VERSION\s+(\d+\.\d+\.\d+)') { $Matches[1] } else { "0.0.0" }

$staging = Join-Path $RootDir ("build\package\PieMenu-$version-win64")
if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
New-Item -ItemType Directory -Force -Path $staging | Out-Null

Copy-Item $exe.FullName $staging
Write-Host "== Staging: $staging ==" -ForegroundColor Cyan

# ---------- 3) windeployqt ----------
& $wdq `
    --release `
    --no-translations `
    --no-system-d3d-compiler `
    --no-opengl-sw `
    --compiler-runtime `
    --dir $staging `
    $exe.FullName
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed. Check that -QtRoot points at an MSVC kit matching the compiler."
}

# ---------- 3.5) MSVC 运行库兜底（app-local 部署） ----------
# windeployqt 的 --compiler-runtime 依赖 VCINSTALLDIR 环境变量（只在 VS
# 开发者命令行里有）。普通终端运行时它会打印
# "Cannot find Visual Studio installation directory" 并跳过运行库 ——
# 裸机（未装 VC++ 2015-2022 运行库）双击 exe 会报缺 VCRUNTIME140.dll。
# 这里用 vswhere（VS 自带，路径固定）主动定位 VS 的 Redist 目录，把 CRT
# DLL 复制到 exe 同目录（微软文档支持的 app-local 部署），保证包解压即可
# 在裸机运行；找不到时只警告不中断。
$crtCopied = $false
$vswhere = Join-Path (${env:ProgramFiles(x86)}) "Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsRoot = & $vswhere -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
    if ($vsRoot) {
        $crtSrc = Get-Item (Join-Path $vsRoot "VC\Redist\MSVC\*\x64\Microsoft.VC14?.CRT") `
                    -ErrorAction SilentlyContinue |
                  Sort-Object FullName -Descending |
                  Select-Object -First 1
        if ($crtSrc) {
            Copy-Item (Join-Path $crtSrc.FullName "*.dll") $staging -Force
            $crtCopied = $true
            Write-Host "== App-local CRT from: $($crtSrc.FullName) ==" -ForegroundColor Cyan
        }
    }
}
if (-not $crtCopied) {
    Write-Warning "MSVC runtime NOT bundled (vswhere / VC Redist not found)."
    Write-Warning "Target machines without VC++ 2015-2022 runtime will fail to start:"
    Write-Warning "  install https://aka.ms/vs/17/release/vc_redist.x64.exe there,"
    Write-Warning "  or run package.ps1 from a VS Developer Prompt (enables windeployqt --compiler-runtime)."
}

# ---------- 4) zip ----------
if ($SkipZip) {
    Write-Host "== Package folder ready (zip skipped): $staging ==" -ForegroundColor Green
    return
}

$distDir = Join-Path $RootDir "dist"
New-Item -ItemType Directory -Force -Path $distDir | Out-Null
$zip = Join-Path $distDir ("PieMenu-$version-win64.zip")
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $staging "*") -DestinationPath $zip

$size = "{0:N1} MB" -f ((Get-Item $zip).Length / 1MB)
Write-Host "== Package OK: $zip ($size) ==" -ForegroundColor Green
Write-Host "   Distribute the zip; users just unzip and run PieMenu.exe."
