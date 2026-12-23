param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [string]$Notes = "",
    [switch]$SkipPush
)

$ErrorActionPreference = "Stop"
$AppRoot = $PSScriptRoot

function Find-GhCli {
    $pluginGh = "$env:USERPROFILE\.gemini\config\plugins\github\skills\github\scripts\gh.cmd"
    if (Test-Path $pluginGh) { return $pluginGh }
    $cmd = Get-Command gh -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    throw "GitHub CLI (gh) not found."
}

if ([string]::IsNullOrWhiteSpace($Notes)) {
    $Notes = "Lumen Sequence v$Version"
}

Write-Host "Updating version to $Version..." -ForegroundColor Cyan

# CMakeLists.txt
$cmakePath = Join-Path $AppRoot "CMakeLists.txt"
$cmakeTxt = Get-Content $cmakePath -Raw
$cmakeTxt = [regex]::Replace($cmakeTxt, 'project\(SequencePlayer VERSION [0-9.]+\)', "project(SequencePlayer VERSION $Version)", 1)
[IO.File]::WriteAllText($cmakePath, $cmakeTxt, (New-Object Text.UTF8Encoding($false)))

# res/app.rc
$parts = $Version.Split('.')
while ($parts.Count -lt 4) { $parts += "0" }
$verComma = ($parts[0..3] -join ",")
$rcPath = Join-Path $AppRoot "res\app.rc"
$rcTxt = Get-Content $rcPath -Raw
$rcTxt = [regex]::Replace($rcTxt, 'FILEVERSION [0-9,]+', "FILEVERSION $verComma")
$rcTxt = [regex]::Replace($rcTxt, 'PRODUCTVERSION [0-9,]+', "PRODUCTVERSION $verComma")
$rcTxt = [regex]::Replace($rcTxt, '"FileVersion", "[^"]+"', "`"FileVersion`", `"$Version`"")
$rcTxt = [regex]::Replace($rcTxt, '"ProductVersion", "[^"]+"', "`"ProductVersion`", `"$Version`"")
[IO.File]::WriteAllText($rcPath, $rcTxt, (New-Object Text.UTF8Encoding($false)))

# installer/LumenSequence.nsi & SequencePlayer.iss
$nsiPath = Join-Path $AppRoot "installer\LumenSequence.nsi"
$nsiTxt = Get-Content $nsiPath -Raw
$nsiTxt = [regex]::Replace($nsiTxt, '!define APP_VERSION "[^"]+"', "!define APP_VERSION `"$Version`"")
$nsiTxt = [regex]::Replace($nsiTxt, 'VIProductVersion "[^"]+"', "VIProductVersion `"$($parts[0..3] -join '.')`"")
[IO.File]::WriteAllText($nsiPath, $nsiTxt, (New-Object Text.UTF8Encoding($false)))

$issPath = Join-Path $AppRoot "installer\SequencePlayer.iss"
if (Test-Path $issPath) {
    $issTxt = Get-Content $issPath -Raw
    $issTxt = [regex]::Replace($issTxt, '#define AppVersion "[^"]+"', "#define AppVersion `"$Version`"")
    [IO.File]::WriteAllText($issPath, $issTxt, (New-Object Text.UTF8Encoding($false)))
}

# installer/version.json
$verJsonPath = Join-Path $AppRoot "installer\version.json"
$setupName = "LumenSequence-$Version-Setup.exe"
$portableName = "LumenSequence-$Version-Portable.zip"
$manifest = [ordered]@{
    version      = $Version
    url          = "https://github.com/mouant8/lumen-sequence/releases/latest"
    download_url = "https://github.com/mouant8/lumen-sequence/releases/download/v$Version/$setupName"
    notes_en     = $Notes
    notes_it     = $Notes
}
[IO.File]::WriteAllText($verJsonPath, (($manifest | ConvertTo-Json -Depth 10) + "`n"), (New-Object Text.UTF8Encoding($false)))

# app.json
$appJsonPath = Join-Path $AppRoot "app.json"
if (Test-Path $appJsonPath) {
    $aj = Get-Content $appJsonPath -Raw | ConvertFrom-Json
    $aj.version = $Version
    $aj.entryPoints.installer = "dist/$setupName"
    $aj.entryPoints.portableZip = "dist/$portableName"
    [IO.File]::WriteAllText($appJsonPath, (($aj | ConvertTo-Json -Depth 10) + "`n"), (New-Object Text.UTF8Encoding($false)))
}

Write-Host "Building Lumen Sequence Release & Installers..." -ForegroundColor Cyan
& (Join-Path $AppRoot "setup.ps1") -WithInstaller
if ($LASTEXITCODE -ne 0) { throw "setup.ps1 failed" }

$distDir = Join-Path $AppRoot "dist"
$setupFile = Join-Path $distDir $setupName
$portableFile = Join-Path $distDir $portableName
if (-not (Test-Path $setupFile)) { throw "Setup exe missing: $setupFile" }

if ($SkipPush) {
    Write-Host "[SKIP] -SkipPush set. Release artifacts are ready in $distDir" -ForegroundColor Yellow
    exit 0
}

$gh = Find-GhCli
Push-Location $AppRoot
try {
    & git add -A
    & git diff --cached --quiet
    if ($LASTEXITCODE -ne 0) {
        & git commit -m "chore: release v$Version"
    }
    & git push origin main
    & git tag -f "v$Version"
    & git push -f origin "v$Version"

    $assets = @($setupFile, $verJsonPath)
    if (Test-Path $portableFile) { $assets += $portableFile }

    & $gh release create "v$Version" @assets --title "Lumen Sequence v$Version" --notes $Notes --repo mouant8/lumen-sequence
    if ($LASTEXITCODE -ne 0) { throw "gh release create failed" }
} finally {
    Pop-Location
}

Write-Host "[DONE] Published https://github.com/mouant8/lumen-sequence/releases/tag/v$Version" -ForegroundColor Green
