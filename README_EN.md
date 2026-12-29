<div align="center">

# Sunset Memory Orb · 霞云内存球

**A 3D sunset-cloud frosted-glass floating orb for one-click Windows memory cleanup**

English · [简体中文](README.md)

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011-0078D6?logo=windows)
![Language](https://img.shields.io/badge/Core-Native%20C%2B%2B17-00599C?logo=cplusplus)
![Renderer](https://img.shields.io/badge/Renderer-WebGL2%20%2B%20Win32%20DComp%20%2B%20WebView2-ff6b9d)
![Size](https://img.shields.io/badge/Portable%20EXE-~0.5%20MB-2ecc71)
![GitHub release](https://img.shields.io/github/v/release/jimmyfu0729/memory-orb?color=ffb347)
![License](https://img.shields.io/github/license/jimmyfu0729/memory-orb?color=blueviolet)

![Memory Orb](docs/images/hero.png)

[Download Installer](https://github.com/jimmyfu0729/memory-orb/releases/latest) · [Download Portable EXE](https://github.com/jimmyfu0729/memory-orb/releases/latest) · [Preview](#screenshots)

</div>

---

## Overview

**Memory Orb (霞云内存球)** is a desktop floating widget for Windows that cleans RAM with a single click, inspired by classic PC cleaner accelerator balls — but wrapped inside a living, raymarched **3D sunset-cloud frosted glass sphere**.

Inside the orb, a custom WebGL2 fragment shader volumetrically marches coral pink, amber gold, twilight violet, and cyan-tinted mist clouds, wrapped in a rough-specular frosted glass shell with an iridescent Fresnel rim. It is not just eye candy: clicking performs a real working-set cleanup on system processes (`EmptyWorkingSet`), and the percentage drops to `0` before climbing to the **actual post-cleanup memory load**.

## Features

- **3D sunset clouds & frosted glass feel**: Real-time WebGL2 raymarching with domain-warped FBM value noise, a counter-rotating mist layer, warm sunset directional lighting, rough multi-lobe specular highlights (satin/frosted look rather than mirror-sharp), iridescent Fresnel rim and outer rosy aura. Composited with true per-pixel transparency — no square window box around the orb.
- **Live memory usage percentage**: Read via `GlobalMemoryStatusEx` (matches Task Manager), refreshed every second, optically centered inside the sphere.
- **Hover interaction**: Clouds and mist start rotating slowly at differential speeds on hover, with subtle 3D parallax tilt toward the cursor, while the number gently floats up and down with a soft glowing halo.
- **Real RAM cleanup + signature animation**: Click triggers fast cloud spin-up, a smooth drop of the percentage down to `0`, collapse of all mist into a brilliant singularity point (star flare + accretion ring), then a shockwave burst with an elastic spring-back of the sphere and number rising from `0` to the **real measured post-cleanup memory load**, followed by a floating "RAM released (GB)" badge. If native cleanup is still finishing, the singularity holds until the real result arrives — the final number is never faked.
- **Edge docking into a streak of rosy light**: Drag the orb to any of the four screen edges (top, bottom, left, right) and release — it retracts into a flowing colorful light ribbon hugging the screen bezel. A leave-before-reenter latch prevents accidental pop-outs when your cursor stays parked at the drop point.
- **Hover ribbon to reveal / leave to retract**: Hover the glowing ribbon and the orb slides in from outside the screen; move the mouse away and it retracts back into light. Drag it away from the edge to undock into a normal floating widget.
- **Polished desktop widget behavior**: Launch on Windows startup (enabled by default, toggleable), topmost toggle, position & dock state persistence, single-instance enforcement, multi-monitor and per-monitor DPI support, and **never steals keyboard focus from your active app when clicked**.

## Screenshots

<p align="center">
  <img src="docs/images/normal.png" alt="Normal floating orb" width="300" />
  <img src="docs/images/hover.png" alt="Hover rotation and floating number" width="300" />
</p>
<p align="center">
  <sub>Left: live memory usage · Right: clouds slowly rotating on hover with a floating number and brighter aura</sub>
</p>

<p align="center">
  <img src="docs/images/cleaning_sequence.png" alt="Cleaning animation sequence" width="98%" />
</p>
<p align="center">
  <sub>One-click cleanup sequence: spin-up & drop to 0 → collapse to singularity → shockwave burst → climb to real post-clean %</sub>
</p>

<p align="center">
  <img src="docs/images/edge_strip.png" alt="Docked as a glowing edge ribbon" width="58%" />
</p>
<p align="center">
  <sub>Dropped at the screen edge, the orb retracts into a glowing rosy ribbon and only comes back when hovered</sub>
</p>

## Download & Installation

The core is written in **native C++ with DirectComposition and WebView2's native COM APIs**, statically linked (`/MT` CRT + static WebView2 loader) so the entire app — including the embedded HTML and shaders — fits in an EXE smaller than half a megabyte. Target PCs do **not** need .NET or the Visual C++ Redistributable installed; Windows 10/11's built-in Edge WebView2 Runtime is all that is required.

| Metric | Size |
| --- | --- |
| Portable single-file EXE | **~0.5 MB** (~508 KB) |
| Installer EXE | **~2.4 MB** (mostly Inno Setup's own wizard stub) |
| Installed main EXE | **~0.5 MB** (no loose DLLs in install folder) |
| Host process working set | **~23 MB** |

Choose whichever option you prefer:

### Option A: Installer (Recommended)

1. Download `MemoryOrb_Setup_v1.1.exe` from [Releases](https://github.com/jimmyfu0729/memory-orb/releases) (or use this [direct link](https://github.com/jimmyfu0729/memory-orb/releases/download/v1.1.0/MemoryOrb_Setup_v1.1.exe)).
2. Run the setup wizard: choose the install location (defaults to `%LOCALAPPDATA%\MemoryOrb`, **no admin rights / UAC prompt required**), desktop shortcut, and startup launch options. (The installer UI is in Simplified Chinese.)
3. It registers an entry in Windows **Settings → Apps → Installed apps** for clean uninstallation. If WebView2 Runtime is missing on the target PC, the installer downloads and installs the official runtime automatically.
4. **Uninstall**: Use Windows **Settings → Apps → Installed apps → 霞云内存球 (Memory Orb) → Uninstall**. The uninstaller stops the running app and removes startup entries, shortcuts, registry keys, and cached data.

### Option B: Portable Single-File EXE

Download `MemoryOrb_Portable.exe` ([direct link](https://github.com/jimmyfu0729/memory-orb/releases/download/v1.1.0/MemoryOrb_Portable.exe)) and double-click it from any folder on any 64-bit Windows 10/11 machine. It is a true native single-file executable with zero loose DLLs or asset files and no runtime self-extraction step. On a fresh PC it enables startup launch by default (toggleable via right-click).

> **SmartScreen note**: These executables are self-built and not code-signed. If Windows SmartScreen appears on first launch, click **More info → Run anyway**.

## Usage

| Action | Effect |
| --- | --- |
| **Left-click the orb** | Runs memory cleanup and plays the collapse/burst animation, ending at the real post-clean usage % |
| **Hover over the orb** | Clouds and mist slowly rotate, the number floats gently, outer aura brightens |
| **Left-drag the orb** | Moves the orb around; a subtle glow hints at magnetic edge snapping |
| **Drop near a screen edge** | Snaps flush and retracts into a glowing rosy light ribbon |
| **Hover the edge ribbon** | Slides the orb back in from outside the screen (auto-retracts ~0.7s after cursor leaves) |
| **Drag an expanded docked orb away from the edge** | Undocks it back into normal floating mode |
| **Right-click the orb (or ribbon)** | Menu: Clean Now, Dock/Collapse or Undock, Launch at Startup, Always on Top, Exit |

Position, dock state, and settings are stored in `%LOCALAPPDATA%\MemoryOrb\config.json`. Launching the executable a second time simply wakes the existing instance instead of spawning duplicates.

## How It Works & Safety Notes

- **Window & transparency**: A native Win32 borderless popup window (`WS_POPUP` with `DwmExtendFrameIntoClientArea` glass frame for per-pixel alpha) uses DirectComposition (`IDCompositionDevice`) attached to WebView2's native `ICoreWebView2CompositionController` (`put_RootVisualTarget`, `DefaultBackgroundColor = 0` fully transparent). Mouse messages are relayed via `SendMouseInput` and cursor changes via `CursorChanged`. The HTML and GLSL shaders are embedded `RCDATA` resources served via `WebResourceRequested` and `SHCreateMemStream`, and host communication uses `chrome.webview.postMessage` / `PostWebMessageAsJson`. The whole app runs from one tiny native `.exe` with zero external asset files.
- **Volumetric shader**: 3D value noise is sampled from a 256×256 RGBA noise texture with hardware trilinear filtering. Domain-warped FBM forms billowing clouds, plus a counter-rotating cool-tinted mist layer. Per-step light sampling approximates directional self-shadowing and sunset scattering with front-to-back transmittance accumulation. Collapse/burst phases drive radius-dependent angular twist and cloud envelope scaling for a vortex pull-in and elastic expansion.
- **Memory cleaning algorithm**: Runs on a background thread (`std::thread`) using a `CreateToolhelp32Snapshot` process list, skipping critical OS processes (`csrss`, `lsass`, `wininit`, `winlogon`, `services`, `smss`, `dwm`, etc.) and itself. Opens other processes with the minimal `PROCESS_SET_QUOTA` right and calls `EmptyWorkingSet` / `SetProcessWorkingSetSize(-1, -1)`, then posts the real result back to the UI message loop (`PostMessage` → `PostWebMessageAsJson`) to drive the burst rebound. Protected processes (such as security/EDR agents) that deny access are silently skipped — no privilege elevation, no process termination, no closed apps, no UI frame drops.
- **What to expect after cleaning**: Freed memory is real available RAM reclaimed from idle working sets. Percentage climbing back gradually afterwards is normal Windows behavior as apps touch paged-out pages and use standby cache. Switching back to a just-cleaned app may briefly page memory back in.

## Building from Source

### Prerequisites

- Windows 10 / 11 (x64)
- Visual Studio with the **Desktop development with C++** workload (MSVC x64 toolchain; VS 2022 or newer)
- Microsoft Edge WebView2 Runtime (for running/debugging; `build-native.ps1` automatically downloads the WebView2 NuGet package for headers and `WebView2LoaderStatic.lib` if not present in your local NuGet cache)
- [Inno Setup](https://jrsoftware.org/isinfo.php) (only needed to build the installer; looks for `C:\Program Files (x86)\Inno Setup 7\ISCC.exe`)

**No .NET SDK is required to build.**

### One-Click Build Script

Run the bundled script from the repo root (it compiles the native C++ EXE via `build-native.ps1` and then builds the Inno Setup installer, retrying transient antivirus file locks):

```powershell
powershell -ExecutionPolicy Bypass -File .\build-release.ps1
```

Outputs in `dist\`:
- `dist\霞云内存球_便携版.exe` (~0.5 MB portable EXE)
- `dist\霞云内存球安装包_v1.1.exe` (~2.4 MB installer)

### Manual Commands

```powershell
# Build just the native single-file EXE (outputs to build\native\MemoryOrb.exe)
powershell -ExecutionPolicy Bypass -File .\build-native.ps1

# Or specify a custom output path
powershell -ExecutionPolicy Bypass -File .\build-native.ps1 -OutputPath .\out\MemoryOrb.exe

# Build the Inno Setup installer
& "C:\Program Files (x86)\Inno Setup 7\ISCC.exe" .\installer\MemoryOrb.iss
```

## Repository Structure

```text
memory-orb/
├── native/
│   ├── main.cpp                  # Native Win32 + DirectComposition + WebView2 COM window, dock state machine, RAM cleaner, autostart & config
│   └── app.manifest              # PerMonitorV2 DPI awareness & asInvoker manifest
├── app.ico                       # App & shortcut icon (embedded in EXE resources)
├── web/
│   └── index.html                # WebGL2 volumetric cloud shaders, CSS HUD, animation timeline & pointer handling (embedded via RCDATA)
├── installer/
│   ├── MemoryOrb.iss             # Inno Setup install/uninstall script (v1.1, Simplified Chinese wizard)
│   └── ChineseSimplified.isl     # Simplified Chinese messages for Inno Setup
├── docs/images/                  # README screenshots and diagrams
├── build-native.ps1              # MSVC + rc.exe + WebView2LoaderStatic native build script
├── build-release.ps1             # One-click build for portable EXE & installer
├── .gitignore                    # Excludes build outputs and temp files
├── LICENSE                       # MIT License
├── README.md                     # 中文说明
└── README_EN.md                  # English documentation
```

## FAQ

**Q: Why does memory usage climb back after cleaning?**  
A: It is normal Windows memory management. Pages that get touched again are paged back in, and the OS uses available RAM for file caching and working sets. The widget always shows real physical memory load.

**Q: Why weren't security/EDR processes cleaned?**  
A: Protected processes deny process-handle access. The cleaner silently skips them rather than forcing access or requesting elevated privileges.

**Q: After docking, why doesn't the orb pop out if I keep my mouse where I released it?**  
A: That is the anti-jitter latch. If your cursor is still parked on the strip right after docking, it stays a ribbon until you move off it once and come back (or click the ribbon directly).

## License & Acknowledgements

- Source code is released under the [MIT License](LICENSE).
- Built with [WebView2](https://github.com/MicrosoftEdge/WebView2Feedback) for transparent desktop composition.
- Packaged with Inno Setup. Simplified Chinese wizard messages come from Inno Setup's `ChineseSimplified.isl` translation (maintained by Zhenghan Yang and contributors).
