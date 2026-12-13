# Build the Syd Drums plugins on Windows (see docs/BUILD_WINDOWS.md).
# Requires: Visual Studio 2022 or newer with "Desktop development with C++",
# CMake 3.25+, Git. Run from the repository root in PowerShell:
#
#   .\scripts\build-windows.ps1              # build and run the tests
#   .\scripts\build-windows.ps1 -Install     # also copy the VST3 plugins to the user's VST3 folder
#   .\scripts\build-windows.ps1 -Validate    # also run pluginval on the VST3 plugins
#   .\scripts\build-windows.ps1 -Package     # also make dist\Syd-Drums-<version>-Windows.zip
#   .\scripts\build-windows.ps1 -Package -AllowMissingManual   # test package without the manual PDF

param(
    [switch]$Install,
    [switch]$Validate,
    [switch]$Package,
    [switch]$AllowMissingManual,
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "out\windows"   # out\ is ignored by git
$manual = Join-Path $root "docs\manual\Syd-Drums-Manual.pdf"

# check the files that go into the package before the long build
if ($Package) {
    foreach ($f in @("packaging\INSTALL.txt", "THIRD-PARTY-NOTICES.txt", "LICENSE")) {
        if (-not (Test-Path (Join-Path $root $f))) { throw "$f is missing" }
    }
    if (-not (Test-Path $manual)) {
        if ($AllowMissingManual) { Write-Warning "The manual PDF does not exist; this package is for testing only" }
        else { throw "docs\manual\Syd-Drums-Manual.pdf does not exist. Build the manual first, or pass -AllowMissingManual for a test package without it." }
    }
}

cmake -S $root -B $build -A x64 -DSYD_BUILD_PLUGIN=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

cmake --build $build --config $Config --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

$env:LLOYDSTELLAR_NO_UPDATE_CHECK = "1"   # no update check from the tests
ctest --test-dir $build -C $Config --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Tests failed" }

$plugins = @(
    @{ Target = "SydDrums"; Name = "Syd Drums" },
    @{ Target = "SydDrumsSingle"; Name = "Syd Drums Single" }
)
$vst3s = @()
foreach ($p in $plugins) {
    $vst3 = Join-Path $build "$($p.Target)_artefacts\$Config\VST3\$($p.Name).vst3"
    if (-not (Test-Path $vst3)) { throw "Missing $vst3" }
    $vst3s += $vst3
    Write-Host "VST3: $vst3"
}

if ($Validate) {
    $pluginval = Get-Command pluginval.exe -ErrorAction SilentlyContinue
    if (-not $pluginval) { throw "pluginval.exe is not on the PATH" }
    foreach ($vst3 in $vst3s) {
        # pluginval is a GUI program: wait for it and check its exit code
        $proc = Start-Process -FilePath $pluginval.Source -ArgumentList @("--strictness-level", "10", "--validate-in-process", "`"$vst3`"") -NoNewWindow -Wait -PassThru
        if ($proc.ExitCode -ne 0) { throw "pluginval failed on $vst3" }
    }
}

if ($Install) {
    $dest = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    foreach ($vst3 in $vst3s) { Copy-Item -Recurse -Force $vst3 $dest }
    Write-Host "Installed to $dest"
}

if ($Package) {
    $cmake = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
    if ($cmake -notmatch 'project\(SydDrums VERSION ([0-9.]+)') { throw "No version in CMakeLists.txt" }
    $version = $Matches[1]
    $dist = Join-Path $root "dist"
    $name = "Syd Drums $version"
    $dir = Join-Path $dist $name
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    New-Item -ItemType Directory -Force -Path $dir | Out-Null

    foreach ($vst3 in $vst3s) { Copy-Item -Recurse $vst3 $dir }
    foreach ($p in $plugins) {
        Copy-Item (Join-Path $build "$($p.Target)_artefacts\$Config\Standalone\$($p.Name).exe") $dir
    }
    # text files with Windows line endings, so every editor shows them right
    $texts = @{ "packaging\INSTALL.txt" = "INSTALL.txt"; "THIRD-PARTY-NOTICES.txt" = "THIRD-PARTY-NOTICES.txt"; "LICENSE" = "LICENSE.txt" }
    foreach ($src in $texts.Keys) {
        $text = [IO.File]::ReadAllText((Join-Path $root $src)) -replace "`r?`n", "`r`n"
        [IO.File]::WriteAllText((Join-Path $dir $texts[$src]), $text, (New-Object Text.UTF8Encoding $false))
    }
    if (Test-Path $manual) { Copy-Item $manual (Join-Path $dir "Syd Drums Manual.pdf") }

    $zip = Join-Path $dist "Syd-Drums-$version-Windows.zip"
    if (Test-Path $zip) { Remove-Item -Force $zip }
    # tar.exe (Windows 10 and later) writes zip files with "/" in the paths,
    # which macOS and Linux unpack correctly too
    Push-Location $dist
    tar.exe -a -c -f $zip $name
    $code = $LASTEXITCODE
    Pop-Location
    if ($code -ne 0) { throw "Zip failed" }
    Write-Host "Package: $zip"
}
