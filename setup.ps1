param(
    [switch]$VerifyOnly,
    [string]$FFmpegPath = "",
    [switch]$WithInstaller,
    [switch]$CreateShortcut
)

$ErrorActionPreference = "Stop"
$AppRoot = $PSScriptRoot

if (-not [Environment]::Is64BitOperatingSystem) {
    throw "Windows x64 is required."
}

Write-Host "==========================================" -ForegroundColor Cyan
Write-Host " Setup: Lumen Sequence" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan

function Test-SafePath([string]$p) {
    if ([string]::IsNullOrWhiteSpace($p)) { return $false }
    try { return (Test-Path -LiteralPath $p) } catch { return $false }
}

function Find-VSInstall {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-SafePath $vswhere) {
        $p = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($p -and (Test-SafePath $p)) {
            $major = & $vswhere -latest -products * -property catalog_productLineVersion 2>$null
            return @{ Path = $p; Major = $major }
        }
    }
    return $null
}

function Find-CMakeExe($vsInfo) {
    if ($vsInfo -and $vsInfo.Path) {
        $bundled = Join-Path $vsInfo.Path "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
        if (Test-SafePath $bundled) { return $bundled }
    }
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    return $null
}

function Find-ExistingFFmpeg([string]$explicitPath) {
    if ($explicitPath -and (Test-SafePath $explicitPath)) { return $explicitPath }
    $localBundled = Join-Path $AppRoot "third_party\ffmpeg\ffmpeg.exe"
    if (Test-SafePath $localBundled) { return $localBundled }
    $inPath = Get-Command ffmpeg.exe -ErrorAction SilentlyContinue
    if ($inPath) { return $inPath.Source }

    $candidates = @(
        "$env:LOCALAPPDATA\Microsoft\WinGet\Links\ffmpeg.exe",
        "C:\ffmpeg\bin\ffmpeg.exe",
        "C:\FFMPEG\bin\ffmpeg.exe",
        "C:\Program Files\ffmpeg\bin\ffmpeg.exe",
        "C:\ProgramData\chocolatey\bin\ffmpeg.exe"
    )
    foreach ($c in $candidates) {
        if (Test-SafePath $c) { return $c }
    }
    $wingetPkgs = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
    if (Test-SafePath $wingetPkgs) {
        $found = Get-ChildItem -Path $wingetPkgs -Filter "ffmpeg.exe" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { return $found.FullName }
    }
    return $null
}

function Ensure-FFmpeg([string]$explicitPath) {
    $ff = Find-ExistingFFmpeg $explicitPath
    $target = Join-Path $AppRoot "third_party\ffmpeg\ffmpeg.exe"
    New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null

    if (-not $ff) {
        $winget = Get-Command winget -ErrorAction SilentlyContinue
        if ($winget) {
            Write-Host "Installing FFmpeg via WinGet (Gyan.FFmpeg)..." -ForegroundColor Yellow
            & $winget.Source install -e --id Gyan.FFmpeg --accept-package-agreements --accept-source-agreements
            $ff = Find-ExistingFFmpeg ""
        }
    }

    if (-not $ff) {
        Write-Host "Downloading FFmpeg static build from BtbN/FFmpeg-Builds (latest)..." -ForegroundColor Yellow
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $rel = Invoke-RestMethod "https://api.github.com/repos/BtbN/FFmpeg-Builds/releases/tags/latest" -Headers @{ "User-Agent" = "LumenSequence-Setup" }
        $asset = $rel.assets | Where-Object { $_.name -match "^ffmpeg-master-latest-win64-gpl\.zip$" } | Select-Object -First 1
        if (-not $asset) {
            $asset = $rel.assets | Where-Object { $_.name -match "win64-gpl\.zip$" -and $_.name -notmatch "shared" } | Select-Object -First 1
        }
        if (-not $asset) { throw "Could not find a Windows x64 FFmpeg release asset." }
        $tmpZip = Join-Path $env:TEMP "lumen_ffmpeg_setup.zip"
        $tmpDir = Join-Path $env:TEMP "lumen_ffmpeg_extract"
        if (Test-Path $tmpDir) { Remove-Item $tmpDir -Recurse -Force }
        Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $tmpZip -UseBasicParsing
        Expand-Archive -Path $tmpZip -DestinationPath $tmpDir -Force
        $ffItem = Get-ChildItem -Path $tmpDir -Filter "ffmpeg.exe" -Recurse | Select-Object -First 1
        if ($ffItem) {
            Copy-Item $ffItem.FullName $target -Force
            $ff = $target
        }
        Remove-Item $tmpZip -Force -ErrorAction SilentlyContinue
        Remove-Item $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
    }

    if ($ff -and ($ff -ne $target)) {
        Copy-Item $ff $target -Force
    }
    if (-not (Test-Path $target)) {
        throw "ffmpeg.exe could not be located or downloaded. Pass -FFmpegPath <path_to_ffmpeg.exe>."
    }
    return $target
}

$vsInfo = Find-VSInstall
$cmakeExe = Find-CMakeExe $vsInfo
$gitCmd = Get-Command git -ErrorAction SilentlyContinue
$vcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { Join-Path $env:USERPROFILE "vcpkg" }
$vcpkgExe = Join-Path $vcpkgRoot "vcpkg.exe"
$optixH = Join-Path $AppRoot "third_party\optix\include\optix.h"
$ffmpegFound = Find-ExistingFFmpeg $FFmpegPath
$exePath = Join-Path $AppRoot "build\Release\LumenSequence.exe"

if ($VerifyOnly) {
    $okAll = $true
    if (Test-SafePath (Join-Path $AppRoot "CMakeLists.txt")) { Write-Host "[OK]   CMakeLists.txt" -ForegroundColor Green } else { Write-Host "[MISS] CMakeLists.txt" -ForegroundColor Red; $okAll = $false }
    if ($vsInfo) { Write-Host ("[OK]   MSVC Build Tools -> " + $vsInfo.Path) -ForegroundColor Green } else { Write-Host "[MISS] Visual Studio C++ x64 Build Tools (install VS 2022 Build Tools)" -ForegroundColor Yellow; $okAll = $false }
    if ($cmakeExe) { Write-Host ("[OK]   CMake            -> " + $cmakeExe) -ForegroundColor Green } else { Write-Host "[MISS] CMake" -ForegroundColor Yellow; $okAll = $false }
    if ($gitCmd) { Write-Host ("[OK]   Git              -> " + $gitCmd.Source) -ForegroundColor Green } else { Write-Host "[MISS] Git" -ForegroundColor Yellow; $okAll = $false }
    if (Test-SafePath $vcpkgExe) { Write-Host ("[OK]   vcpkg            -> " + $vcpkgRoot) -ForegroundColor Green } else { Write-Host ("[INFO] vcpkg will be cloned to " + $vcpkgRoot + " during setup.ps1") -ForegroundColor DarkGray }
    if (Test-SafePath $optixH) { Write-Host "[OK]   OptiX headers    -> present" -ForegroundColor Green } else { Write-Host "[INFO] OptiX headers will be downloaded during setup.ps1" -ForegroundColor DarkGray }
    if ($ffmpegFound) { Write-Host ("[OK]   FFmpeg           -> " + $ffmpegFound) -ForegroundColor Green } else { Write-Host "[INFO] FFmpeg will be installed/downloaded during setup.ps1" -ForegroundColor DarkGray }
    if (Test-SafePath $exePath) { Write-Host ("[OK]   Binary           -> " + $exePath) -ForegroundColor Green } else { Write-Host "[INFO] Binary not yet built. Run .\setup.ps1 to compile LumenSequence.exe." -ForegroundColor Cyan }
    if (-not $okAll) {
        Write-Host "[WARN] Required build tools missing. Install Visual Studio 2022 C++ Build Tools + Git + CMake first." -ForegroundColor Yellow
        exit 1
    }
    Write-Host "[DONE] VerifyOnly complete." -ForegroundColor Green
    exit 0
}

if (-not $vsInfo) {
    throw "Visual Studio 2022 C++ x64 Build Tools not found. Install via: winget install Microsoft.VisualStudio.2022.BuildTools (with C++ desktop workload)."
}
if (-not $cmakeExe) {
    throw "CMake not found. Enable CMake component in Visual Studio Installer or install CMake."
}
if (-not $gitCmd) {
    throw "Git not found. Install Git via: winget install Git.Git"
}

if (-not (Test-Path $vcpkgExe)) {
    Write-Host "Cloning vcpkg into $vcpkgRoot ..." -ForegroundColor Cyan
    & $gitCmd.Source clone --depth 1 https://github.com/microsoft/vcpkg.git $vcpkgRoot
    if ($LASTEXITCODE -ne 0) { throw "Failed to clone vcpkg." }
    & "$vcpkgRoot\bootstrap-vcpkg.bat" -disableMetrics
    if ($LASTEXITCODE -ne 0) { throw "vcpkg bootstrap failed." }
}

Write-Host "Installing static C++ libraries via vcpkg (x64-windows-static)..." -ForegroundColor Cyan
& $vcpkgExe install "imgui[win32-binding,opengl3-binding]" openexr opencolorio tiff glew stb --triplet x64-windows-static --disable-metrics
if ($LASTEXITCODE -ne 0) { throw "vcpkg install failed." }

Write-Host "Ensuring NVIDIA OptiX 8.0 headers..." -ForegroundColor Cyan
& (Join-Path $AppRoot "tools\get_optix.ps1") -Root $AppRoot

$gen = switch ($vsInfo.Major) {
    { $_ -in "2026", "18" } { "Visual Studio 18 2026" }
    { $_ -in "2022", "17" } { "Visual Studio 17 2022" }
    default { "Visual Studio 17 2022" }
}

Write-Host "Configuring CMake ($gen, x64-windows-static)..." -ForegroundColor Cyan
& $cmakeExe -S $AppRoot -B (Join-Path $AppRoot "build") -G $gen -A x64 "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot\scripts\buildsystems\vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

Write-Host "Building LumenSequence (Release)..." -ForegroundColor Cyan
& $cmakeExe --build (Join-Path $AppRoot "build") --config Release
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

if (-not (Test-Path $exePath)) {
    throw "Expected output binary missing: $exePath"
}

$bundledFFmpeg = Ensure-FFmpeg $FFmpegPath
Copy-Item $bundledFFmpeg (Join-Path $AppRoot "build\Release\ffmpeg.exe") -Force

if ($WithInstaller) {
    & (Join-Path $AppRoot "tools\make_portable.ps1") -Root $AppRoot
    $makensis = Get-Command makensis.exe -ErrorAction SilentlyContinue
    $nsisExe = if ($makensis) { $makensis.Source } else { $null }
    if (-not $nsisExe) {
        $nsisCandidates = @()
        $tauriDir = Join-Path $env:LOCALAPPDATA "tauri"
        if (Test-SafePath $tauriDir) {
            $nsisCandidates += Get-ChildItem -Path $tauriDir -Directory -Filter "NSIS*" -ErrorAction SilentlyContinue | ForEach-Object { Join-Path $_.FullName "makensis.exe" }
        }
        $nsisCandidates += @(
            "${env:ProgramFiles(x86)}\NSIS\makensis.exe",
            "$env:ProgramFiles\NSIS\makensis.exe"
        )
        $nsisExe = $nsisCandidates | Where-Object { Test-SafePath $_ } | Select-Object -First 1
    }
    $nsiScript = Join-Path $AppRoot "installer\LumenSequence.nsi"
    if ($nsisExe -and (Test-SafePath $nsiScript)) {
        Write-Host "Building NSIS Windows Setup installer..." -ForegroundColor Cyan
        & $nsisExe $nsiScript
        if ($LASTEXITCODE -ne 0) { throw "NSIS installer build failed." }
    } else {
        Write-Host "[WARN] NSIS (makensis.exe) not found - skipped Setup.exe (Portable.zip still built)." -ForegroundColor Yellow
    }
}

if ($CreateShortcut) {
    $desktop = [Environment]::GetFolderPath("Desktop")
    $lnkPath = Join-Path $desktop "Lumen Sequence.lnk"
    $ws = New-Object -ComObject WScript.Shell
    $sc = $ws.CreateShortcut($lnkPath)
    $sc.TargetPath = $exePath
    $sc.WorkingDirectory = Split-Path -Parent $exePath
    $sc.IconLocation = "$exePath,0"
    $sc.Description = "Lumen Sequence - Image Sequence Player"
    $sc.Save()
    Write-Host "[OK] Desktop shortcut created: $lnkPath" -ForegroundColor Green
}

Write-Host ""
Write-Host "[DONE] Lumen Sequence is built and ready:" -ForegroundColor Green
Write-Host "       $exePath" -ForegroundColor White
