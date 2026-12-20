# HPL2 Toolhub — V1.4

**HPL2 Toolhub** is a modern, unified 7-tab editor suite for **Amnesia: The Dark Descent** (HPL2 Engine) on **Linux (64-bit)** and **Windows**. It brings the **Level Editor**, **Model Editor**, **Material Editor**, **Particle Editor**, **Script Editor**, **Lang Editor**, and **Project Overview** together into a single fast, customizable studio application.

> Built from the open-source Frictional Games HPL2 / *Amnesia: The Dark Descent* source code (GPLv3).

---

## Highlights & Features (V1.4)

### New in V1.4
- **Event Creator Timeline Studio (`Script Editor -> Nodes | Event Creator | Raw HPS`)** — Full 50-track video-editor timeline for cutscenes, flashbacks & scripted scares with drag-from-palette clips, real `.ogg`/`.wav`/`.snt` waveforms, FL Studio-style volume/fade automation envelopes, smooth 3D `PlayerStart` camera dollies, Split/Razor tool (`S`), multi-select, magnetic snapping, and live **`Start Event Sequence`** Visual Node integration.
- **Enemy Patrol Path Designer (`Edit -> Patrol Path Designer...`)** — Visually click-drop `PathNode` waypoints onto 3D floors with glowing directional arrows & beacons, edit wait times & animations, import existing `.hps` routes, and sync generated `AddEnemyPatrolNode(...)` AngelScript straight into your script.
- **Map Doctor (`Edit -> Map Doctor (Health Check)...`)** — One-click map health scanner catching missing `PlayerStart` areas, duplicate names (with 1-click Auto-Fix), missing assets, heavy shadow lights, unconfigured LevelDoors, missing `.hps` callbacks, and missing `.lang` entries — double-click any row to jump straight to that object.
- **AMFP & Extra Asset Packs Bridge (`Settings -> Asset Packs`)** — Non-destructively mount *Amnesia: A Machine for Pigs* or community asset packs cleanly separated from stock TDD files, with selective Story Bundling in Project Overview.
- **Live Keybindings & Export/Import (`Settings -> Keybindings`)** — 4-column searchable table for 37 customizable shortcuts across Level Editor, Viewport, Event Creator & Visual Nodes with instant live apply, conflict warnings, and shareable `.cfg` Export/Import.
- **Glowing Saved / Unsaved Tab Indicators & Level Editor `Play Dev (F5)`** — Breathing amber/gold underline & pip on unsaved tabs, emerald green saved underline + save flash, and a direct `Play Dev (F5)` button right in the Level Editor lower toolbar.

### Unified 7-Tab Studio Suite & Custom Themes
- **All 7 Tools in One Window** — Switch seamlessly between **Level Editor**, **Model Editor**, **Material Editor**, **Particle Editor**, **Script Editor**, **Lang Editor**, and **Project Overview** (`Ctrl+1`–`Ctrl+7` or top tab bar) with shared OpenGL/resource caches, crisp 64×64 HiDPI icons on tabs & major buttons, and an upper-right active file indicator on every tab.
- **Visual Lang Editor (`Ctrl+6`)** — Dedicated `.lang` editor for `extra_english.lang` with zero-`[br]` plain-text editing (type or paste normally — line breaks auto-convert to `[br]`, smart quotes/em-dashes sanitize safely for Amnesia's font decoder, and `[new_page]` shows as visual page breaks). Edits paired entries (Notes, Diaries, Inventory Items) together with a live XML preview, includes a custom animated **`Visual <-> Raw XML`** pill switch for direct syntax-highlighted XML editing, and auto-detects Notes, Diaries, Items/Keys, Level Doors, Examine/Sign areas, and `.hps` script messages straight from your live open Level Editor map (with 1-click **Add & Auto-Bind**).
- **Custom Story Project Overview (`Ctrl+7`)** — Built-in project hub & browser for all your Custom Stories: create brand-new stories with starter map/script/config, generate paired `.map` + `.hps` files in one click, **1-click Launch in Dev Environment** (windowed + Debug Menu with configurable resolution in Settings), run **Deep Story Validation** & **ZIP Story Packager**, clean stale `.map_cache` files, and browse/open any custom story asset directly in its matching Toolhub tab.
- **Integrated AngelScript Editor & Visual Node Scripting (`Ctrl+5`)** — Automatically opens/creates the matching `.hps` script whenever you open or save a `.map` in the Level Editor. Switch smoothly between a **Visual Node Workspace** (drag-and-drop palette, `Shift+A` Quick-Add, multi-output branching, `Ctrl+G` Group Frames, Reroute Dots, Sticky Notes, and `Locate in 3D`) and a full **AngelScript Code Editor** with syntax highlighting, real HPL2 compiler checking (`F7`) against all 261 Amnesia functions, `Ctrl+F` Find bar, live **Map Objects** sidebar, and searchable **Script API** browser.
- **16 Built-In Themes + Custom Theme Builder & Sharing** — Click **Settings** in the top bar to switch live between 16 themes (including **Obsidian Dark**, **Bumblebee**, **Synthwave Outrun**, **Copper Steampunk**, **Deep Abyssal**, **Sakura Blossom**, **Liminal Monochrome**, and more), customize all 6 palette colors with the HSV picker, **Save / Export / Import** `.ththeme` files, choose from 6 coding fonts, and configure the **FPS Limiter** & **Dev Launch Resolution**.
- **Visual `.snt` Sound Designer & DAW Volume Faders** — Create or edit Amnesia `.snt` files visually (Main/Start/Stop `.ogg`/`.wav` clips, 5 audio presets, live DAW volume faders & real-time audition) right from the Sound Browser, Sound Placement panel, Sound Inspector, or `Edit -> Sound Designer (.snt)...`.
- **Native 64-bit Linux (`x86_64`) & Windows** — Drag-to-resize/maximize OS window support, live **`1x` / `1.25x` / `1.5x`** UI scaling, crisp HiDPI Inter fonts, 64×64 studio icons, and official HPL2 Toolhub app icon & desktop shortcuts.
- **Upgraded Material & Particle Editors + Cross-Tab Bridges** — Large right-side Material Editor preview, Particle Editor multi-stop **Color Gradient Editor** & templates, plus 1-click **"Edit in Model Editor" / "Edit Material" / "Edit Particle"** buttons from the Level Editor.

### Level & Model Editor Workflow Upgrades
- **SwingDoor Live `OpenAmount` Preview** — Preview partially opened SwingDoors directly inside the Level Editor viewport around their real `<JointHinge>` pivots as you adjust `OpenAmount`.
- **Model Editor Multi-Joint Splitter & Compound Packager** — Split models mixing multiple joint types (e.g., slide drawers + swing doors) into standalone `.msh`/`.ent` assets and an importable Level Editor `.expobj` Compound.
- **Blender-Style Face Scaling & Corner Vertex Snapping** — Drag any face of a collision shape or area directly while the opposite side stays anchored (hold `Ctrl` to scale symmetrically). Hold `Shift` while scaling faces or moving shapes/areas to snap corners to the nearest mesh vertex with a live snap guide line and hover midpoint indicator.
- **Model Editor Submesh Physics Tools** — One-click **Fit to Mesh** (Box, Sphere, Cylinder, Capsule with `Auto/X/Y/Z` axis choice), **Create Body from Submesh** (fits shape, creates body, and attaches submesh in one step), and **Center on Submesh**.
- **Thumbnail Grid / List View Toggle** — Switch any visual browser (**Static Objects**, **Entities**, and **Primitives** materials) between compact text list view and a scrollable **2-column thumbnail grid** (`Grid` button) with lazy loading, hover tooltips, favorite badges, and instant search filtering.
- **Live Search, Personal Favorites & Custom Groups** — Filter Static Objects, Entities, and Primitive Materials as you type, star favorites, and organize assets into persistent custom groups (`~/.frictionalgames/HPL2/ToolhubFavorites.xml`).
- **Cross-Map Compound Library** — Export compounds (`.expobj`) cleanly across maps and browse/place both saved library compounds and current-map compounds directly from the Entities browser under **`[Compounds]`**.
- **Doorframe Auto-Place Door (Upgraded)** — Select any supported Amnesia doorframe static object (including `wall_door_frame_elevator`, `wall_door_frame_large`, and `safety_normal_vert` / `safety_large_vert` / `level_wood_double`) and pick a compatible door in the **General** tab with calibrated per-door Y offsets & scale. Keeps the doorframe selected after placement, lets you **Rotate Door 180°** live inside the frame, and instantly **replaces** the door when you choose another from the dropdown (all with full undo support).
- **`PathNode_Area` Enemy Patrol Generator** — Place a built-in `PathNode_Area` volume, pick 1–25 nodes, and scatter/randomize well-spaced PathNodes inside the room (with floor placement and undo/redo) — paired with redesigned HiDPI PathNode billboard icons.
- **50% Dissolve Placement Preview** — Hovering before placing Static Objects or Entities previews the actual 3D model using HPL2's clean 50% dissolve effect (solidifies while holding left-click to place).
- **`Shift + Q` / `Shift + W` 90° Placement Rotation** — Snap-rotate objects by ±90° during placement for fast modular wall and room building.
- **Snap-to-Floor (`End`), Multi-Light Batch Tweak & Find & Replace Asset** — Drop selected objects flush onto surfaces below (`End`), batch-adjust Brightness/Radius/Color Temp/Shared Color/Shadows across multiple selected lights in one click, and swap `.dae` Static Objects or `.ent` Entities across your selection or entire map while keeping all transforms & properties (100% undoable).
- **Atmosphere Mood Presets & Fullbright Builder Toggle (`F8`)** — Apply 6 curated Amnesia lighting/fog presets in one click from `Level Settings`, and toggle **`Fullbright`** (`F8`) in the lower toolbar to light up dark rooms and hide dense fog while building without ever modifying `.map` data.
- **Interactive Lamp -> PointLight Connector & Grid Snap Presets** — Create/connect PointLights directly above lamps with interactive drag-height placement (`Ctrl+Scroll` to scale radius) & synced properties, plus quick `0.05` / `0.25` / `0.50` / `1.0` grid snap preset buttons in the lower toolbar.
- **Modern Studio Color Picker** — Full 2D Saturation/Value picker, rainbow Hue bar, checkerboard Alpha bar, `NEW | ORIG` split preview, Hex / float RGBA / HSV readouts, curated Amnesia lighting presets, and persistent recent swatches wherever colors are picked.

---

## Requirements

- **OS:**
  - **Linux:** 64-bit Linux (`x86_64`) with OpenGL support (tested on Linux Mint / Ubuntu / Debian-based distros)
  - **Windows:** Windows 10 / 11 (x64 or x86) with OpenGL support and [Microsoft Visual C++ Redistributable (x86)](https://aka.ms/vs/17/release/vc_redist.x86.exe)
- **Game Assets:** A legal installation of **Amnesia: The Dark Descent** (Steam, GOG, Epic, or Heroic Games Launcher) containing `resources.cfg` and the `editor/` folder.
  *(Proprietary game data is NOT included in this repository or release archives.)*

---

## Quick Start (Prebuilt Release)

### Linux (`x86_64`)
1. Download `HPL2_Toolhub_V1.4-linux-x86_64.tar.gz` from the **[GitHub Releases](../../releases)** page.
2. Extract it anywhere you like:
   ```bash
   tar -xzf HPL2_Toolhub_V1.4-linux-x86_64.tar.gz
   cd HPL2_Toolhub_V1.4-linux-x86_64
   ```
3. Launch Toolhub:
   ```bash
   ./run_toolhub.sh
   ```
   `run_toolhub.sh` automatically searches standard Steam, Flatpak Steam, GOG, and Heroic paths — or opens a folder picker dialog if your game is installed in a custom location. You can also pass your game directory once (saved automatically to `~/.config/hpl2_toolhub/gamedir`):
   ```bash
   ./run_toolhub.sh --gamedir "/path/to/Amnesia - The Dark Descent"
   ```

### Windows
1. Download `HPL2_Toolhub_V1.4-windows-x86.zip` from the **[GitHub Releases](../../releases)** page and extract it anywhere.
2. Double-click **`run_toolhub.bat`**.
   - It automatically detects Steam, GOG, and Epic installations of *Amnesia: The Dark Descent* — or pops up a Windows folder picker dialog (and saves your choice to `%APPDATA%\HPL2_Toolhub\gamedir.txt`).
   - It automatically loads Amnesia's bundled HPL2 DLLs (`SDL2.dll`, `DevIL.dll`, `Newton.dll`, `OpenAL32.dll`, etc.) directly from your game installation.
   - You can also run it from Command Prompt with an explicit path:
     ```bat
     run_toolhub.bat --gamedir "C:\Path\To\Amnesia The Dark Descent"
     ```

---

## Building from Source (Linux x86_64)

### Build Dependencies
Install standard C++ build tools, CMake, OpenGL/GLU headers, X11 headers, and `unzip`:

**Ubuntu / Linux Mint / Debian:**
```bash
sudo apt install build-essential cmake unzip libgl1-mesa-dev libglu1-mesa-dev libx11-dev zlib1g-dev
```

### Compile in One Command
```bash
git clone https://github.com/Rostarn/HPL2_Toolhub.git
cd HPL2_Toolhub
./build.sh
```

`build.sh` automatically unpacks `HPL2/dependencies.zip`, restores Linux `.so` symlinks, configures CMake in Release mode, and builds `build/HPL2_Toolhub.bin.x86_64`.

Then launch it:
```bash
./run_toolhub.sh --gamedir "/path/to/Amnesia - The Dark Descent"
```

### Packaging a Portable Release Archive
```bash
./scripts/package_release.sh V1.4
```
Produces `dist/HPL2_Toolhub_V1.4-linux-x86_64.tar.gz` and its `.sha256` checksum.

---

## Useful Controls & Shortcuts

| Action | Shortcut |
|---|---|
| Switch Editor Tab | `Ctrl + 1` – `Ctrl + 7` or click top tab bar |
| Open Themes & Settings | Click **`Settings`** in top header bar |
| Script Editor: Save / Find / Find Next / Check Script | `Ctrl + S` / `Ctrl + F` / `F3` / `F7` |
| Script Editor: Toggle Line Comment | `Ctrl + /` |
| Script Node Workspace: Quick-Add / Group Nodes | `Shift + A` / `Ctrl + G` |
| Lang Editor: Visual <-> Raw XML Mode | Click the **`Visual / Raw XML`** pill switch |
| Snap Selected Object(s) to Floor / Surface | `End` |
| Toggle Fullbright Builder Mode | `F8` |
| Rotate placement object (fine) | `Q` / `W` |
| Rotate placement object (±90°) | `Shift + Q` / `Shift + W` |
| Face scale (symmetric) | Drag shape/area face + hold `Ctrl` |
| Vertex snap (face scale or shape move) | Hold `Shift` while dragging |
| Toggle Thumbnail Grid / List view | Click **`Grid`** button in browser |

---

## License & Credits

- **License:** GNU General Public License v3.0 — see [LICENSE](LICENSE).
- **Original Engine & Editors:** Copyright © 2009–2020 [Frictional Games](https://frictionalgames.com/) (*Amnesia: The Dark Descent* / HPL2).
- **HPL2 Toolhub Modernization & Features:** Copyright © 2026 HPL2_Toolhub Contributors.
