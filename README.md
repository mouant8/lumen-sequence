<div align="center">

<img src="res/logo.png" alt="Lumen Sequence Icon" width="96" />

# Lumen Sequence

**A fast, GPU-accelerated VFX image sequence & OpenEXR review player for Windows — featuring Dual-Mode UI (`Clean` / `Studio`), ACES/OCIO color management, A/B split wipe, non-destructive annotations, and one-click FFmpeg export.**

[![Latest Release](https://img.shields.io/github/v/release/mouant8/lumen-sequence?label=Download&color=38bdf8&style=for-the-badge)](https://github.com/mouant8/lumen-sequence/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-22c55e?style=for-the-badge)](LICENSE.txt)
[![Support on Ko-fi](https://img.shields.io/badge/Ko--fi-Support%20mouant8-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/mouant8)

[Download Latest Release](https://github.com/mouant8/lumen-sequence/releases/latest) · [Report an Issue](https://github.com/mouant8/lumen-sequence/issues) · [Tip on Ko-fi](https://ko-fi.com/mouant8)

</div>

---

## Preview

| Clean Mode (100% Viewport + Floating Glass Bars) | Studio Mode (`#141416` Docked Inspector) |
| :---: | :---: |
| ![Lumen Sequence Clean Mode](docs/preview-clean.png) | ![Lumen Sequence Studio Mode](docs/preview-studio.png) |

---

## Why Lumen Sequence?

- **Instant Clean / Studio Switching (`Tab`):** Review full-bleed shots with auto-hiding floating glass bars (**Clean**), or press `Tab` to inspect OCIO color, EXR passes, Cryptomatte, metadata, annotations, and exports (**Studio**) without interrupting playback or clearing RAM cache.
- **Pipeline Color Accuracy:** Powered by **OpenColorIO 2.6** (built-in **ACES 2.0 / 2.1**, AgX, custom `.ocio` configs, LUTs, Exposure & Gamma).
- **Real-Time A/B Wipe Comparison:** Load any sequence or reference still into **Slot B** and drag the interactive **Vertical / Horizontal** split handle, or switch between `A only`, `B only`, `Wipe`, `Diff`, and `Side-by-Side`.
- **Non-Destructive Frame Annotations:** Sketch **Pen, Arrow, Rect, and Circle** callouts plus per-frame text notes saved alongside your sequence (`.lumen_<name>_annotations.json`), shown as timeline markers and optionally baked into exported videos.
- **One-Click Delivery Presets:** Built-in FFmpeg exporter with **Client Review (MP4 H.264)**, **Archive (MP4 H.265 10-bit)**, **Editorial Master (ProRes 422 HQ / 4444 `.mov`)**, and **Web Loop (WebM VP9)**.
- **In-App Auto-Updater:** Checks **GitHub Releases** automatically and downloads/installs updates seamlessly inside the app.

---

## Supported Formats

- **HDR & VFX Sequences:** `.exr` (multi-layer EXR & Cryptomatte), `.dpx`, `.hdr`, `.tiff` / `.tif` (8/16/32-bit)
- **Standard Image Sequences & Stills:** `.png`, `.jpg` / `.jpeg`, `.tga`, `.bmp`, `.psd`
- **Export Codecs:** H.264 (`.mp4`), H.265/HEVC 10-bit (`.mp4`), Apple ProRes 422 Proxy/LT/422/HQ/4444 (`.mov`), WebM VP9 (`.webm`)

---

## Quick Download & Install (Windows x64)

- **Windows Installer (recommended — enables one-click in-app updates):**  
  Download **`LumenSequence-<version>-Setup.exe`** from [**GitHub Releases**](https://github.com/mouant8/lumen-sequence/releases/latest).
- **Portable Edition (no install required):**  
  Download **`LumenSequence-<version>-Portable.zip`**, extract anywhere, and launch `LumenSequence.exe`.

---

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `Space` | Play / Pause |
| `Left` / `Right` | Step `-1` / `+1` frame (`Shift` = 10 frames) |
| `Tab` | Switch **Clean Mode** ↔ **Studio Mode** |
| `F` | Toggle Fullscreen |
| `Shift + F` or `0` | Fit image to viewport (`1`/`2`/`3` = `100%`/`200%`/`50%`) |
| `,` / `.` | Jump to previous / next annotated frame |
| `Ctrl + Z` | Undo last annotation stroke |
| `I` / `O` / `U` | Set In / Out / Clear range |
| `W` / `X` | Cycle A/B Compare mode / Swap A ↔ B |
| `[` / `]` | Adjust Exposure EV (`Backspace` resets EV & Gamma) |
| `Ctrl + E` | Open Video Export dialog |

---

## Build from Source

### Prerequisites
- **Windows 10 / 11 (x64)**
- **Visual Studio 2022 Build Tools** (*Desktop development with C++* + CMake)
- **Git for Windows**

```powershell
# 1. Verify toolchain prerequisites
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 -VerifyOnly

# 2. Install static vcpkg packages, OptiX headers, FFmpeg, compile Release & build installers
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1 -WithInstaller -CreateShortcut
```

---

## License & Acknowledgments

- Licensed under the **MIT License** ([LICENSE.txt](LICENSE.txt)).
- Built upon [**Layerbase Sequence Player**](https://github.com/polloviz/Layerbase-Sequence-Player) © 2026 Layerbase Luxury Vision.
- FFmpeg licensing notices: [third_party/ffmpeg/FFMPEG_README.txt](third_party/ffmpeg/FFMPEG_README.txt).

---

## Support the Project

If Lumen Sequence speeds up your VFX dailies, lookdev, or review workflow, you can buy me a coffee!

[![Buy Me a Coffee on Ko-fi](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-ko--fi.com%2Fmouant8-FF5E5B?style=flat-square&logo=ko-fi&logoColor=white)](https://ko-fi.com/mouant8)
