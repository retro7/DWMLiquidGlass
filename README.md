# DWMLiquidGlass

The Liquid Glass material on the title bars and frames of Windows windows.

DWMLiquidGlass is a **modified version of [DWMBlurGlass](https://github.com/Maplespe/DWMBlurGlass) by
Maplespe** (LGPL-3.0). It uses DWMBlurGlass's way into the Desktop Window Manager and adds a LiquidGlass
material whose values come from [liquid-glass-windows](https://github.com/retro7/liquid-glass-windows),
where they were measured against screen recordings of iOS 27 (glass slider near "More Clear").

[ภาษาไทย](README.th.md)

> **Status: experimental, step 1.** It builds and the material renders correctly in the preview
> program, but it has **not yet been run inside DWM**. Try it in a virtual machine or on a spare PC
> first.
>
> **Windows builds.** The code comes from DWMBlurGlass 2.3.1, which supports Windows 10 2004 to Windows 11
> 24H2. On build **26300** (checked 2026-11-28) 19 of the 124 DWM functions it changes no longer exist
> under the same names: `CCustomBlur` was replaced by `CBlurRenderingGraph`, `CText` is gone, and
> `CTopLevelWindow::GetBorderMargins` and a few others were removed or moved. Install refuses on such a
> build (the settings window warns, `--install` stops) because loading would very likely crash DWM.
> `tools\symcheck` searches the downloaded symbols for where a function went.

## What it does, and what it does not

| | |
|---|---|
| Changes | Title bars and frames that Windows draws itself: File Explorer, Notepad, Control Panel, Paint, Task Manager and other classic Win32 apps |
| Does not change | Apps that draw their own title bar (browsers, VS Code, most Store / WinUI apps); the content inside windows, which apps paint opaque |
| The material | A light blur of what is behind the window, a saturation boost, the glass colour mixed over it (dark glass: a 0.124 grey over 72 %), and a hairline of light on the top edge |
| Not yet | **Refraction.** Windows.UI.Composition, which this step uses, cannot run custom shaders, so the bent, mirrored band along the rim that defines Liquid Glass is not there. Step 2 would add it inside DWM's own blur code |

## Safety

DWMLiquidGlass runs code **inside `dwm.exe`**, the process that draws the whole desktop, with administrator
rights.

- If it crashes, DWM restarts (the screen flashes black). If DWM restarts again within 10 seconds, the host
  stops loading it and asks whether to try again (kept from DWMBlurGlass).
- It refuses to load while **DWMBlurGlass** is loaded, since both change the same functions. Uninstall
  DWMBlurGlass and sign out and back in first.
- It relies on Microsoft's symbol files for the exact build of Windows. After a Windows update, download
  the symbols again. Functions missing from the symbols are skipped rather than guessed.
- Keep it in a folder only administrators can change (for example `C:\Program Files\DWMLiquidGlass`):
  a sign-in task runs it with administrator rights. It refuses to run from inside your user folder.
- Some antivirus programs flag DLL injection.

**If something goes wrong:** open the settings and press Uninstall. If the desktop is unusable, start in
Safe Mode, rename or delete `DWMLiquidGlassExt.dll` in the DWMLiquidGlass folder, and restart. Then remove
the sign-in task from an administrator command prompt:

```
schtasks /delete /tn DWMLiquidGlass_Extend /f
```

## Try the material without touching DWM

`tools\preview\preview.exe` draws the same brush (same code, same settings file) in an ordinary window,
over your wallpaper or a picture of your choice:

```
tools\preview\preview.exe [--config Build\x64\Release\data\config.ini] [--image picture.png] [--shot out.png]
```

## Install

1. Build (below), or put the release files in a folder such as `C:\Program Files\DWMLiquidGlass`.
2. Run `DWMLiquidGlass.exe` (it asks for administrator rights).
3. Press **Download symbols**: DWM's public symbols for your build of Windows come from Microsoft's
   symbol server into `data\symbols`. The status line then shows how many of the DWM functions were found.
4. Press **Install**. A sign-in task starts the host, which loads `DWMLiquidGlassExt.dll` into DWM.
5. Adjust the sliders and press **Apply**. **Measured values** puts back the values from the recordings.

| Setting | Meaning | Measured value |
|---|---|---|
| Frost (blur) | Gaussian blur of the backdrop, pixels | 3 |
| Dark glass: colour over the backdrop | how much of the 0.124 grey covers what is behind | 72 % |
| Light glass: colour over the backdrop | the same for light mode (white 0.97) | 61 % (estimate) |
| Saturation | of what is seen through the glass | 135 % |
| Edge light | the hairline along the top edge | 19 % |

### Command line

`DWMLiquidGlass.exe` also works without its window (run as administrator; messages go to `data\cli.log`):

| Command | Does |
|---|---|
| `--status [file]` | writes the build, symbol coverage, the missing functions and whether it is installed / running |
| `--download-symbols` | downloads DWM's symbols for this build |
| `--install` | installs the sign-in task and loads the extension; refuses if DWM functions are missing |
| `--install-anyway` | the same, without that check |
| `--uninstall` | unloads the extension and removes the task |

## Build

Visual Studio 2022 or later with the C++ workload and the Windows SDK. The WIL headers come from NuGet:
`nuget restore DWMBlurGlass.sln`, or unpack `Microsoft.Windows.ImplementationLibrary 1.0.240122.1` into
`packages\`. Then:

```
build.bat
```

Output: `Build\x64\Release\` (`DWMLiquidGlass.exe`, `DWMLiquidGlassExt.dll`, plus `dbghelp.dll` and
`symsrv.dll` copied from the Windows SDK's Debugging Tools) and `tools\preview\preview.exe`.

## Changes from DWMBlurGlass

Made in November 2026, on top of DWMBlurGlass 2.3.1 (the first commit of this repository is the unmodified
source):

- New `LiquidGlass` effect type (`DWMBlurGlassExt/Backdrops/LiquidGlassBrush.hpp`,
  `CLiquidGlassBackdrop` in `Section/BackdropMaterials.*`) and its settings `lgSaturation`, `lgEdgeLight`.
  It is the default; the measured colours are the default blend colours.
- Own names for the DLL, the exe, the sign-in task, the mutexes and the DWM message windows, so it never
  talks to DWMBlurGlass; refuses to load next to it.
- Safety fixes: DWM functions missing from the symbols are skipped instead of being hooked at the start of
  the module; the extension unloads if the desktop manager cannot be found; `GetModuleOffset` checks its
  bounds in entries rather than bytes.
- Effect fixes: effects now report their number of properties (they reported their number of inputs),
  missing properties are reported instead of throwing across COM, the colour-matrix effect passes all 20
  values and lives in the extension's namespace.
- The MiaoUI settings interface is replaced by a small Win32 window (`DWMBlurGlass/SettingsWindow.cpp`),
  so no UI library is needed; the optional VC-LTL and import-helper packages were dropped. The original
  interface sources (`MainWindow`, `UIManager`, `Page`, `Extend`, `pugixml`, `uiproject`, `Languagefiles`)
  are still in the tree, unchanged and not built, to keep merging from DWMBlurGlass easy.
- `tools/preview`: the material in an ordinary window.

The original README is in [docs/upstream](docs/upstream/README.md).

## License

GNU Lesser General Public License v3.0, like DWMBlurGlass: see [COPYING.LESSER](COPYING.LESSER) and
[LICENSE.txt](LICENSE.txt) (the GPL text the LGPL refers to). DWMBlurGlass is Copyright (C) 2023-2025
Maplespe. The material values come from liquid-glass-windows (MIT).
