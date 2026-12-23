# Lumen Sequence

[![Latest Release](https://img.shields.io/github/v/release/mouant8/lumen-sequence?label=Release&color=38bdf8)](https://github.com/mouant8/lumen-sequence/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE.txt)
[![Support on Ko-fi](https://img.shields.io/badge/Ko--fi-Support%20mouant8-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/mouant8)

A high-performance Windows **Image Sequence Player & VFX Review Tool** built upon the MIT-licensed *Layerbase Sequence Player*, featuring **C++20, OpenGL 4.1, Dear ImGui, OpenEXR, OpenColorIO (ACES 2.0), NVIDIA OptiX / Open Image Denoise, and FFmpeg**.

---

## Features

- **Dual-Mode Workspace (`Tab` to switch live without interrupting playback):**
  - **Clean Mode (Default):** 100% viewport with rounded, translucent floating glassmorphic top & bottom bars that auto-hide after 2 seconds of inactivity.
  - **Studio Mode:** Sharp `#141416` docked inspector layout (Left: OCIO color management, EXR layers & Cryptomatte; Right: One-Click Export Presets, Frame Annotations, A/B Compare & Metadata/QC; Bottom: Full-width Timeline & RAM cache bar).
- **A/B Split-Screen Wipe Comparison:** Load any sequence or reference still into **Slot B** with real-time draggable Vertical/Horizontal wipe divider and quick `A only` / `B only` / `Wipe` / `Diff` / `Side` modes.
- **Non-Destructive Frame Annotations:** Freehand Pen, Arrow, Rect, and Circle callouts, color swatches, brush sizes, per-frame notes, timeline tick markers, annotation jump hotkeys (`,` / `.`), and automatic JSON sidecar storage (`.lumen_<name>_annotations.json`).
- **One-Click Video Export Presets:** Export via FFmpeg with OCIO color baking and optional annotation burn-in:
  - **Client Review:** MP4 H.264 (CRF 18, `yuv420p`)
  - **High-Efficiency Archive:** MP4 H.265 10-bit
  - **Editorial Master:** Apple ProRes 422 HQ / 4444 (`.mov`)
  - **Social / Web Loop:** WebM VP9 (`.webm`)
- **Built-in Auto-Updater & Tip Support:** Checks GitHub Releases for new versions (`Menu → Check for Updates...` or `Settings`), downloads the installer in-app with a progress bar, and updates seamlessly.

---

## Download & Install (Windows x64)

- **Installer (recommended, supports in-app updates):** Download `LumenSequence-<version>-Setup.exe` from [Releases](https://github.com/mouant8/lumen-sequence/releases/latest).
- **Portable:** Download `LumenSequence-<version>-Portable.zip`, extract, and run `LumenSequence.exe`.

---

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `Space` | Play / Pause |
| `Left` / `Right` | Step -1 / +1 frame (`Shift` = 10 frames) |
| `Tab` | Switch **Clean** / **Studio** mode |
| `F` | Toggle Fullscreen |
| `Shift+F` / `0` | Fit image to viewport |
| `,` / `.` | Jump to previous / next annotated frame |
| `Ctrl+Z` | Undo last annotation stroke |
| `I` / `O` / `U` | Set In / Out / Clear range |
| `Ctrl+E` | Open Video Export dialog |

---

## Build from Source

### Prerequisites
- Windows 10 / 11 (x64)
- Visual Studio 2022 Build Tools (*Desktop development with C++* + CMake)
- Git for Windows

```powershell
# Verify tools
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 -VerifyOnly

# Install static vcpkg packages, OptiX headers, FFmpeg, compile Release & build installers
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 -WithInstaller -CreateShortcut
```

---

## License & Credits

- Licensed under the **MIT License** ([LICENSE.txt](LICENSE.txt)).
- Based on [Layerbase Sequence Player](https://github.com/polloviz/Layerbase-Sequence-Player) © 2026 Layerbase Luxury Vision.
- FFmpeg licensing notices: [third_party/ffmpeg/FFMPEG_README.txt](third_party/ffmpeg/FFMPEG_README.txt).

## Support the Project

If Lumen Sequence helps your pipeline or review workflow, you can tip the developer at:  
**[https://ko-fi.com/mouant8](https://ko-fi.com/mouant8)**
