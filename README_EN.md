<div align="center">

# Sunset Memory Orb · 霞云内存球

**A 3D sunset-cloud frosted-glass floating orb for one-click Windows memory cleanup**

English · [简体中文](README.md)

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011-0078D6?logo=windows)
![.NET](https://img.shields.io/badge/.NET-8.0-512BD4?logo=dotnet)
![Renderer](https://img.shields.io/badge/Renderer-WebGL2%20%2B%20WPF%20%2B%20WebView2-ff6b9d)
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

Both options are self-contained and bundle the .NET runtime, so target PCs do **not** need .NET installed. Windows 10/11 with the Edge WebView2 Runtime is all that is required.

### Option A: Installer (Recommended)

1. Download `MemoryOrb_Setup_v1.0.exe` from [Releases](https://github.com/jimmyfu0729/memory-orb/releases) (or use this [direct link](https://github.com/jimmyfu0729/memory-orb/releases/download/v1.0.0/MemoryOrb_Setup_v1.0.exe)).
2. Run the setup wizard: choose the install location (defaults to `%LOCALAPPDATA%\MemoryOrb`, **no admin rights / UAC prompt required**), desktop shortcut, and startup launch options. (The installer UI is in Simplified Chinese.)
3. It registers an entry in Windows **Settings → Apps → Installed apps** for clean uninstallation. If WebView2 Runtime is missing on the target PC, the installer downloads and installs the official runtime automatically.
4. **Uninstall**: Use Windows **Settings → Apps → Installed apps → 霞云内存球 (Memory Orb) → Uninstall**. The uninstaller stops the running app and removes startup entries, shortcuts, registry keys, and cached data.

### Option B: Portable Single-File EXE

Download `MemoryOrb_Portable.exe` ([direct link](https://github.com/jimmyfu0729/memory-orb/releases/download/v1.0.0/MemoryOrb_Portable.exe)) and double-click it from any folder on any 64-bit Windows 10/11 machine. It self-extracts runtime components into the system temp folder and needs no companion files next to it. On a fresh PC it enables startup launch by default (toggleable via right-click).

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

- **Window & transparency**: A borderless WPF window (`AllowsTransparency=True`) hosts `WebView2CompositionControl` with `DefaultBackgroundColor = Transparent` for true composition-layer transparency. The HTML and GLSL shaders are embedded assembly resources served via `WebResourceRequested`, so a single `.exe` works with zero external asset files.
- **Volumetric shader**: 3D value noise is sampled from a 256×256 RGBA noise texture with hardware trilinear filtering. Domain-warped FBM forms billowing clouds, plus a counter-rotating cool-tinted mist layer. Per-step light sampling approximates directional self-shadowing and sunset scattering with front-to-back transmittance accumulation. Collapse/burst phases drive radius-dependent angular twist and cloud envelope scaling for a vortex pull-in and elastic expansion.
- **Memory cleaning algorithm**: Iterates running processes, skipping critical OS processes (`csrss`, `lsass`, `wininit`, `winlogon`, `services`, `smss`, `dwm`, etc.) and itself. Opens other processes with the minimal `PROCESS_SET_QUOTA` right and calls `EmptyWorkingSet` / `SetProcessWorkingSetSize(-1, -1)`. Protected processes (such as security/EDR agents) that deny access are silently skipped — no privilege elevation, no process termination, no closed apps.
- **What to expect after cleaning**: Freed memory is real available RAM reclaimed from idle working sets. Percentage climbing back gradually afterwards is normal Windows behavior as apps touch paged-out pages and use standby cache. Switching back to a just-cleaned app may briefly page memory back in.

## Building from Source

### Prerequisites

- Windows 10 / 11 (x64)
- [.NET 8 SDK](https://dotnet.microsoft.com/download/dotnet/8.0) (or a newer compatible SDK)
- Microsoft Edge WebView2 Runtime (for running/debugging)
- [Inno Setup](https://jrsoftware.org/isinfo.php) (only needed to build the installer; default path `C:\Program Files (x86)\Inno Setup 7\ISCC.exe`)

### One-Click Build Script

Run the bundled script from the repo root (it retries transient antivirus file locks automatically):

```powershell
powershell -ExecutionPolicy Bypass -File .\build-release.ps1
```

Outputs in `dist\`:
- `dist\霞云内存球_便携版.exe`
- `dist\霞云内存球安装包_v1.0.exe`

### Manual Commands

```powershell
# Debug / local build
dotnet restore .\MemoryOrb.csproj
dotnet build .\MemoryOrb.csproj -c Release

# Self-contained single-file payload for the installer (uncompressed inner layer for LZMA)
dotnet publish .\MemoryOrb.csproj -c Release -r win-x64 --self-contained true `
  -p:PublishSingleFile=true -p:IncludeAllContentForSelfExtract=true `
  -p:EnableCompressionInSingleFile=false -p:DebugType=none -o "build/installer_payload"

# Compressed self-contained single-file portable EXE
dotnet publish .\MemoryOrb.csproj -c Release -r win-x64 --self-contained true `
  -p:PublishSingleFile=true -p:IncludeAllContentForSelfExtract=true `
  -p:EnableCompressionInSingleFile=true -p:DebugType=none -o "build/single_extract"

# Build the Inno Setup installer
& "C:\Program Files (x86)\Inno Setup 7\ISCC.exe" .\installer\MemoryOrb.iss
```

## Repository Structure

```text
memory-orb/
├── MemoryOrb.csproj              # .NET 8 WPF project, NuGet & embedded resource config
├── Program.cs                    # Entry point, single-instance mutex, crash logging
├── OrbWindow.cs                  # Window state machine, edge-dock ribbon logic, context menu, JS bridge
├── MemoryCleaner.cs              # GlobalMemoryStatusEx readings & working-set trimming
├── NativeMethods.cs              # Win32 / Kernel32 / User32 / psapi P/Invoke declarations
├── AppConfig.cs                  # JSON settings persistence & HKCU Run / StartupApproved keys
├── app.ico                       # App & shortcut icon
├── web/
│   └── index.html                # WebGL2 shaders, CSS HUD, animation timeline & pointer handling
├── installer/
│   ├── MemoryOrb.iss             # Inno Setup install/uninstall script (Simplified Chinese wizard)
│   └── ChineseSimplified.isl     # Simplified Chinese messages for Inno Setup
├── docs/images/                  # README screenshots and diagrams
├── build-release.ps1             # One-click build for portable EXE & installer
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
