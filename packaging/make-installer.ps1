<#
.SYNOPSIS
    Builds the ShutterSight Windows installer (ShutterSight-Setup-<version>-x64.exe).

.DESCRIPTION
    1. Builds Release (skipped with -NoBuild)
    2. Copies the exe into dist\stage and runs windeployqt so every Qt DLL,
       plugin and the Visual C++ runtime DLLs travel with it
    3. Compiles packaging\ShutterSight.iss with Inno Setup

    The result starts on a machine that has neither Qt nor Visual Studio
    installed - no more "Qt6Network.dll was not found" / missing platform
    plugin dialogs.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File packaging\make-installer.ps1
#>
[CmdletBinding()]
param(
    # Defaults to $env:QTDIR, then whatever windeployqt is on PATH, then the
    # usual aqtinstall location - so it works locally and on CI alike.
    [string]$QtDir = "",
    [switch]$NoBuild
)

$ErrorActionPreference = "Stop"

if (-not $QtDir) {
    # Prefer whatever windeployqt is on PATH (install-qt-action puts it
    # there on CI); it lives in <Qt root>\bin, so strip two levels.
    $wd = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($wd) {
        $QtDir = Split-Path -Parent (Split-Path -Parent $wd.Source)
    } elseif ($env:QTDIR) {
        $QtDir = $env:QTDIR
    } else {
        $QtDir = "C:\Qt\6.8.3\msvc2022_64"
    }
}
if (-not (Test-Path (Join-Path $QtDir "bin\windeployqt.exe"))) {
    throw "windeployqt.exe not found under '$QtDir\bin'. Pass -QtDir <path to the Qt msvc2022_64 folder>."
}

$root    = Split-Path -Parent $PSScriptRoot
$stage   = Join-Path $root "dist\stage"
$iss     = Join-Path $PSScriptRoot "ShutterSight.iss"
$cmake   = "cmake"
# Inno Setup installs per-user (%LOCALAPPDATA%\Programs) or machine-wide.
$iscc = @(
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
    (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe")
) | Where-Object { Test-Path $_ } | Select-Object -First 1

function Find-VcVars64 {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
                              -property installationPath
        if ($install) {
            $candidate = Join-Path $install "VC\Auxiliary\Build\vcvars64.bat"
            if (Test-Path $candidate) { return $candidate }
        }
    }
    # Fall back to the usual Build Tools / Community locations.
    foreach ($edition in "BuildTools", "Community", "Professional", "Enterprise") {
        $candidate = Join-Path ${env:ProgramFiles(x86)} `
            "Microsoft Visual Studio\2022\$edition\VC\Auxiliary\Build\vcvars64.bat"
        if (Test-Path $candidate) { return $candidate }
    }
    throw "Could not find vcvars64.bat - install the Visual C++ build tools."
}

if (-not $NoBuild) {
    Write-Host "==> Building Release" -ForegroundColor Cyan
    & $cmake --build (Join-Path $root "build") --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw "Build failed." }
}

$exe = Join-Path $root "build\Release\ShutterSight.exe"
if (-not (Test-Path $exe)) { throw "Missing $exe - build first." }

Write-Host "==> Staging the app (windeployqt)" -ForegroundColor Cyan
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item $exe $stage

$vcVars = Find-VcVars64
$windeployqt = Join-Path $QtDir "bin\windeployqt.exe"
if (-not (Test-Path $windeployqt)) { throw "windeployqt not found in $QtDir" }

# vcvars sets VCINSTALLDIR, which is what windeployqt needs to ship the
# MSVC runtime DLLs alongside the app.
cmd /c "`"$vcVars`" >nul 2>&1 && `"$windeployqt`" --release --no-translations `"$stage\ShutterSight.exe`""
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed." }

# Belt and braces: copy the redistributable CRT DLLs next to the exe so the
# app runs even where windeployqt could not locate them.
# .../VC/Auxiliary/Build/vcvars64.bat -> <VS root> (four levels up).
$vsRoot = $vcVars
for ($i = 0; $i -lt 4; $i++) { $vsRoot = Split-Path -Parent $vsRoot }
$crtDirs = Get-ChildItem (Join-Path $vsRoot "VC\Redist\MSVC") -Directory -ErrorAction SilentlyContinue |
           ForEach-Object { Join-Path $_.FullName "x64\Microsoft.VC143.CRT" } |
           Where-Object { Test-Path $_ }
if ($crtDirs) {
    $crt = @($crtDirs)[-1]
    Copy-Item (Join-Path $crt "*.dll") $stage -Force
}

# windeployqt may drop its own vc_redist.x64.exe in the staging folder; the
# runtime DLLs are already bundled, so the installer does not need it.
Remove-Item (Join-Path $stage "vc_redist.x64.exe") -Force -ErrorAction SilentlyContinue

if (-not $iscc) { throw "Inno Setup 6 (ISCC.exe) not found - install it from https://jrsoftware.org/" }

Write-Host "==> Compiling the installer" -ForegroundColor Cyan
$version = (Select-String -Path (Join-Path $root "CMakeLists.txt") `
            -Pattern '^\s*VERSION\s+([0-9.]+)' | Select-Object -First 1).Matches[0].Groups[1].Value
& $iscc $iss "/DStagingDir=$stage" "/DMyAppVersion=$version" "/O$root\dist"
if ($LASTEXITCODE -ne 0) { throw "ISCC failed." }

$out = Join-Path $root "dist\ShutterSight-Setup-$version-x64.exe"
Write-Host "`nInstaller: $out" -ForegroundColor Green
Get-Item $out | Select-Object FullName, @{n = "MB"; e = { [math]::Round($_.Length / 1MB, 1) } }
