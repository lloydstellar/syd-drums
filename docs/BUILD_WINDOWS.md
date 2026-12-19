# Building on Windows

Windows builds happen on Erik's own PC. The Claude Code on that PC pulls the repository, runs the script below and installs the result. The release zip can also come from the GitHub workflow `Windows build` (`.github/workflows/windows.yml`), which runs the same script and pluginval; it only starts by hand (decision 16).

## Once

- Visual Studio 2022 or newer with the workload "Desktop development with C++"
- CMake 3.25 or newer (Visual Studio includes one)
- Git
- Optional: pluginval (https://github.com/Tracktion/pluginval/releases) on the PATH, for `-Validate`

## Build

In PowerShell, from the repository root:

```powershell
.\scripts\build-windows.ps1              # build and run the tests
.\scripts\build-windows.ps1 -Validate    # also run pluginval at strictness 10 on both VST3 plugins
.\scripts\build-windows.ps1 -Install     # also copy both VST3 plugins to %LOCALAPPDATA%\Programs\Common\VST3
```

The first run downloads JUCE 9.0.6 and the update check through CMake's FetchContent; that takes a few minutes. The build directory is `out\windows` (ignored by git).

Results:

- `out\windows\SydDrums_artefacts\Release\VST3\Syd Drums.vst3`
- `out\windows\SydDrums_artefacts\Release\Standalone\Syd Drums.exe`
- `out\windows\SydDrumsSingle_artefacts\Release\VST3\Syd Drums Single.vst3`
- `out\windows\SydDrumsSingle_artefacts\Release\Standalone\Syd Drums Single.exe`

The tests (`ctest`) cover the core, the resampler (`syd-resampler-check`) and a processor self test of each plugin (`syd-ui-snapshot --selftest`, `syd-ui-snapshot-single --selftest`).

## Check

Run pluginval with the update check switched off:

```powershell
$env:LLOYDSTELLAR_NO_UPDATE_CHECK = "1"
pluginval.exe --strictness-level 10 --validate-in-process "out\windows\SydDrums_artefacts\Release\VST3\Syd Drums.vst3"
```

`-Validate` does this for both plugins. Then load the VST3 in Ableton Live: Syd Drums on a MIDI track, play notes 36 to 41 (C1 to F1), and check that the six extra outputs show up in Live's output routing.

Then check that unloading is clean, since a crash there only shows on Windows (Direct2D and DirectWrite): open the plugin window, close it, remove the plugin from the track and close the Live set. Live must not crash or hang. Also run pluginval once without `--validate-in-process`, so the plugin is unloaded in a separate process, and check that it exits with code 0.

## Release package

```powershell
.\scripts\build-windows.ps1 -Package
```

This makes `dist\Syd-Drums-<version>-Windows.zip` with a folder `Syd Drums <version>`: both VST3 plugins, both standalone apps, `INSTALL.txt` (from `packaging\`), `LICENSE.txt`, `THIRD-PARTY-NOTICES.txt` and the manual `Syd-Drums-Manual.pdf` (from `docs\manual\`). The script stops before building when the manual is missing; `-Package -AllowMissingManual` makes a test package without it. The version comes from `CMakeLists.txt`. The C++ runtime is linked statically, so users need no Visual C++ Redistributable.

Before handing the zip to Erik:

- pluginval at strictness 10 on the VST3 plugins in `dist\`
- start each standalone app once and play a few notes
- unpack the zip with Explorer ("Extract All") and check that the folder is complete

## Git identity

Commits in this repository use the author `Lloyd Stellar <342993767+lloydstellar@users.noreply.github.com>`:

```powershell
git config user.name "Lloyd Stellar"
git config user.email "342993767+lloydstellar@users.noreply.github.com"
```
