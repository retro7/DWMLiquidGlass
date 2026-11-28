# DWMLiquidGlass

The Liquid Glass material on the title bars and frames of Windows windows.

DWMLiquidGlass is a **modified version of [DWMBlurGlass](https://github.com/Maplespe/DWMBlurGlass) by
Maplespe** (LGPL-3.0). It uses DWMBlurGlass's way into the Desktop Window Manager and adds a LiquidGlass
material whose values come from [liquid-glass-windows](https://github.com/retro7/liquid-glass-windows),
where they were measured against screen recordings of iOS 27 (glass slider near "More Clear").

[ภาษาไทย](README.th.md)

> **Status: experimental, step 1.** Tested inside DWM on Windows 11 build **26300.10075** (28 November
> 2026): the material appears on classic title bars, normal and maximized (checked over a known picture:
> stripes behind the title bar come out as smooth frosted glass, as in `tools\preview`), and DWM stayed
> up through opening, maximizing, minimizing, restoring and closing windows, in light and dark mode. Not
> tested yet: live previews (taskbar thumbnails, Alt+Tab), and other builds of Windows. Try it in a
> virtual machine or on a spare PC first.
>
> **Windows builds.** The code comes from DWMBlurGlass 2.3.1 (Windows 10 2004 to Windows 11 24H2) and
> was ported to build 26300, where DWM changed: see [Build 26300](#build-26300). The settings window and
> `--install` check that every DWM function the running build needs is in its symbols, and the extension
> checks inside DWM, before changing anything, that the structure layout it uses matches (each window
> must point back to its own data). If either check fails nothing is installed or changed.

## What it does, and what it does not

| | |
|---|---|
| Changes | Title bars and frames that Windows draws itself: File Explorer, Notepad, Control Panel, Paint, Task Manager and other classic Win32 apps |
| Does not change | Apps that draw their own title bar (browsers, VS Code, most Store / WinUI apps); the content inside windows, which apps paint opaque |
| The material | A blur of what is behind the window, a saturation boost, its brightness evened out towards the glass colour (so a white page behind dark glass, or a dark one behind light glass, does not turn the glass a muddy grey), the glass colour mixed over it, a hairline of light on the top edge and a soft sheen below it, and a lens along the top edge: in a band about 9 px high, what is behind is only lightly blurred and squeezed towards the edge, so the rim reads as the clearer, light-bending edge of a slab of glass |
| Not yet | **Per-pixel refraction.** Windows.UI.Composition, which this step uses, cannot run custom shaders, and the 2D transform it offers only takes a backdrop (or its blur) as input: the lens is one uniform squeeze in a masked band, along the top edge only (the brush does not know the window's width or height), not the curved, mirrored rim of liquid-glass-windows. Step 2 would add that inside DWM's own blur code |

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

1. Download the zip from [Releases](https://github.com/retro7/DWMLiquidGlass/releases) (or build it,
   below) and unpack it into a folder such as `C:\Program Files\DWMLiquidGlass`.
2. Run `DWMLiquidGlass.exe` (it asks for administrator rights).
3. Press **Download symbols**: DWM's public symbols for your build of Windows come from Microsoft's
   symbol server into `data\symbols`. The status line then shows how many of the DWM functions were found.
4. Press **Install**. A sign-in task starts the host, which loads `DWMLiquidGlassExt.dll` into DWM.
5. Adjust the sliders: changes are saved and applied a moment after you stop moving one, and the
   settings window's own title bar shows them. **Defaults** puts back the default look. A click on a
   slider moves it there; the mouse wheel and the arrow keys step it (Tab moves between controls).
   The window follows the Windows light or dark mode and the accent colour.

| Setting | Meaning | Default | Measured on iOS 27 |
|---|---|---|---|
| Frost (blur) | Gaussian blur of the backdrop, pixels | 12 | 3 |
| Dark glass: colour over the backdrop | how much of the 0.124 grey covers what is behind | 45 % | 72 % |
| Light glass: colour over the backdrop | the same for light mode (white 0.97) | 35 % | 61 % (estimate) |
| Saturation | of what is seen through the glass | 160 % | 135 % |
| Edge light | the hairline along the top edge | 60 % | 19 % |
| Even brightness | how far the brightness of what is behind is pulled to the glass colour's, keeping its colours (like Windows' Acrylic) | 60 % | (none) |
| Sheen from the top edge | a soft light that fades out over 20 px below the edge | 18 % | (none) |
| Lens at the top edge | how strongly the band along the top edge squeezes what is behind towards the edge (100 % = from three times further in); 0 turns the lens off | 60 % | (none) |
| Lens width | the height of that band, pixels | 9 | (none) |

The defaults were chosen by eye in `tools\preview` over a desktop of windows, text and wallpaper. The
values measured on iOS (glass slider near "More Clear") look clear on iOS because refraction and
highlights show the glass; without refraction they showed what was behind the title bar almost
sharply, and a single colour over very different content turned the glass a muddy grey.

### Command line

`DWMLiquidGlass.exe` also works without its window (run as administrator; messages go to `data\cli.log`):

| Command | Does |
|---|---|
| `--status [file]` | writes the build, symbol coverage, the missing functions (`missing=` needed on this build, `not_needed=` used only on other builds) and whether it is installed / running |
| `--download-symbols` | downloads DWM's symbols for this build |
| `--install` | installs the sign-in task and loads the extension; refuses if a DWM function this build needs is missing |
| `--refresh` | makes the extension inside DWM reload `data\config.ini` |
| `--uninstall` | unloads the extension and removes the task |

Inside DWM the extension writes to `data\extension.log`: one line each time it loads (started, with how
many windows the layout check covered, or why it did not start), and each place where an error occurs
afterwards (once per place).

## Build 26300

What changed in DWM between 24H2 and build 26300, found in the disassembly of uDWM.dll 10.0.26300 with
its public symbols, and what this version does about it:

| In DWM 26300 | Change in DWMLiquidGlass |
|---|---|
| `CTopLevelWindow::GetBorderMargins` is gone; the margins of a maximized window outside the monitor come from `GetFrameMaximizedClipMargins` (field +0x27C) | uses `GetFrameMaximizedClipMargins` when `GetBorderMargins` is missing |
| `SetDirtyChildren` is `CContainerVisual::SetDirtyChildren`; DWMBlurGlass looked it up under the bare name `CContainerVisual`, which no longer exists | looks for both; calling the missing one would have crashed DWM for every window |
| `CVisual::SetSize` has two overloads, `(int, int)` and `(const SIZE*)`, and returns nothing | asks for the `const SIZE*` one by its decorated name |
| `CWindowData` has the 26100.7171 layout: dark mode at byte 741, the non-client flags at 736 | uses them from 26100.7171 / 25H2 on (as DWMBlurGlass 2.3.2 found) |
| `CVisual` keeps its size at +0x48 and its inset at +0x50 | `GetWidth`, `GetHeight`, `GetMargins` |
| `CText`, `CCustomBlur`, `CArrayBasedCoverageSet::AddAntiOccluderRect` and a few others are gone | they were only used before Windows 11 / 22H2; a table (`g_hookFunNeeds` in `DefFunctionList.h`) says which builds need which function |
| Unchanged and checked: the `CTopLevelWindow` visuals (+0xF8 to +0x128), its data (+0x2C8), backdrop type (+0x320), style (+0x248), title text (+0x210); `CDesktopManager` (window list +0x1A8, compositor +0x30, WIC +0xF0, D2D +0x38); the window list; `CLegacyNonClientBackground`; `CAccent`; the signatures of every hooked function | |

`tools\symcheck` lists symbols by pattern (`--raw` prints the decorated names, which carry the
parameter types).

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

- New `LiquidGlass` effect type (`DWMBlurGlassExt/Backdrops/LiquidGlassBrush.hpp`, built by
  `BackdropFactory::GetOrCreateBackdropBrush`, which is what draws the backdrops in DWMBlurGlass 2.3.1;
  `Section/BackdropMaterials.*` also has a LiquidGlass backdrop, but that older pipeline is not used)
  and its settings `lgSaturation`, `lgEdgeLight`.
  It is the default; the measured colours are the default glass colours. Later: the luminosity and
  sheen layers (`lgLuminosity`, `lgSheen`), the lens along the top edge (`lgLens`, `lgLensWidth`,
  `Effects/Transform2DEffect.hpp`), and defaults chosen in the preview.
- Own names for the DLL, the exe, the sign-in task, the mutexes and the DWM message windows, so it never
  talks to DWMBlurGlass; refuses to load next to it.
- Safety fixes: DWM functions missing from the symbols are skipped instead of being hooked at the start of
  the module; the extension unloads if the desktop manager cannot be found; `GetModuleOffset` checks its
  bounds in entries rather than bytes.
- Effect fixes: effects now report their number of properties (they reported their number of inputs),
  missing properties are reported instead of throwing across COM, the colour-matrix effect passes all 20
  values and lives in the extension's namespace.
- The MiaoUI settings interface is replaced by a small window of our own (`DWMBlurGlass/SettingsWindow.cpp`),
  drawn with Direct2D and DirectWrite in the style of Windows 11 (light or dark, the accent colour,
  cards, its own buttons and sliders; changes apply as they are made; the DWM status is checked on a
  thread of its own so the window opens at once), so no UI library is needed; the optional VC-LTL and
  import-helper packages were dropped. The original
  interface sources (`MainWindow`, `UIManager`, `Page`, `Extend`, `pugixml`, `uiproject`, `Languagefiles`)
  are still in the tree, unchanged and not built, to keep merging from DWMBlurGlass easy.
- `tools/preview`: the material in an ordinary window.
- Port to Windows 11 build 26300 (see [Build 26300](#build-26300)), the table of which DWM functions
  each build needs, and the layout check the extension runs inside DWM before changing anything.
- The first versions put the LiquidGlass backdrop into `Section/BackdropMaterials.*`, which DWMBlurGlass
  2.3.1 no longer uses: in DWM the backdrop factory had no LiquidGlass case and drew a flat, unblurred
  colour. `data\extension.log` now also records errors inside DWM, which is how this was found.
- Fixes to DWMBlurGlass code that affect every build:
  - `class_method_cast` kept the converted address in a `static` of a function template, so every DWM
    function of the same signature called the first one used (`CVisual::Unhide` instead of `Hide`,
    `OnAccentPolicyUpdated` instead of `OnClipUpdated`, ...).
  - When the extension decided not to start, its start-up thread called `FreeLibrary` on its own DLL
    and carried on, returning into unloaded code and crashing DWM; it now uses
    `FreeLibraryAndExitThread`.
  - The system-backdrop "trick" around `UpdateNCAreaBackground` changed DWORD 200 of the window
    *data* (and, from 22H2, put back a value it had never read); the field DWM reads belongs to the
    window. The copy in the clone hook, which ran after DWM had cloned the window and never put the
    value back, is removed.
  - The command line and the settings window initialise COM (the Task Scheduler needs it; MiaoUI
    used to do it).
  - `GetClientAreaOffset` checks the client area's parent visual for null, as DWM does.
  - `CTopLevelWindow::GetBorderGeometry` returned a reference to a local variable, and
    `GetTitlebarGeometry` read through a null pointer when the window had no legacy background visual
    (a crash inside DWM); both now return the pointer itself, `nullptr` when there is none.

The original README is in [docs/upstream](docs/upstream/README.md).

## License

GNU Lesser General Public License v3.0, like DWMBlurGlass: see [COPYING.LESSER](COPYING.LESSER) and
[LICENSE.txt](LICENSE.txt) (the GPL text the LGPL refers to). DWMBlurGlass is Copyright (C) 2023-2025
Maplespe. The material values come from liquid-glass-windows (MIT).
