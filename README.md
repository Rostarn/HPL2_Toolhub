# HPL2 Toolhub — V1

**HPL2 Toolhub** is a modern, unified editor suite for **Amnesia: The Dark Descent** (HPL2 Engine) on **Linux (64-bit)** and **Windows**. It brings the **Level Editor**, **Model Editor**, **Material Editor**, and **Particle Editor** together into a single fast, tabbed application with a modernized dark studio UI and dozens of workflow quality-of-life upgrades.

> Built from the open-source Frictional Games HPL2 / *Amnesia: The Dark Descent* source code (GPLv3).

---

## Highlights & Features (V1)

### Unified 64-Bit Studio Suite
- **All 4 HPL2 Editors in One Window** — Switch seamlessly between **Level Editor**, **Model Editor**, **Material Editor**, and **Particle Editor** using top studio tabs (`1`–`4` or click) with shared OpenGL/resource caches.
- **Native 64-bit Linux (`x86_64`)** — Rebuilt cleanly for modern 64-bit Linux systems with no 32-bit multilib headaches.
- **Modern Dark UI & HiDPI Crispness** — Redesigned dark studio theme, high-resolution Inter bitmap typography, 64×64 vector-rendered toolbar icons with labeled side buttons, modern checkboxes, and zero overlapping panels.
- **Live Window Resizing & UI Scaling** — Drag window corners or maximize like any modern desktop app, and switch UI scale on the fly between **`1x`**, **`1.25x`**, and **`1.5x`**.
- **Expanded Material Editor Workspace** — Large right-side live preview pane freeing ample room for texture units, blending, and material properties.

### Level & Model Editor Workflow Upgrades
- **Blender-Style Face Scaling & Corner Vertex Snapping** — Drag any face of a collision shape or area directly while the opposite side stays anchored (hold `Ctrl` to scale symmetrically). Hold `Shift` while scaling faces or moving shapes/areas to snap corners to the nearest mesh vertex with a live snap guide line and hover midpoint indicator.
- **Model Editor Submesh Physics Tools** — One-click **Fit to Mesh** (Box, Sphere, Cylinder, Capsule with `Auto/X/Y/Z` axis choice), **Create Body from Submesh** (fits shape, creates body, and attaches submesh in one step), and **Center on Submesh**.
- **Thumbnail Grid / List View Toggle** — Switch any visual browser (**Static Objects**, **Entities**, and **Primitives** materials) between compact text list view and a scrollable **2-column thumbnail grid** (`Grid` button) with lazy loading, hover tooltips, favorite badges, and instant search filtering.
- **Live Search, Personal Favorites & Custom Groups** — Filter Static Objects, Entities, and Primitive Materials as you type, star favorites, and organize assets into persistent custom groups (`~/.frictionalgames/HPL2/ToolhubFavorites.xml`).
- **Cross-Map Compound Library** — Export compounds (`.expobj`) cleanly across maps and browse/place both saved library compounds and current-map compounds directly from the Entities browser under **`[Compounds]`**.
- **Doorframe Auto-Place Door** — Select any supported Amnesia doorframe static object and pick a compatible SwingDoor or LevelDoor in the **General** tab, click **Place** (with automatic `+0.1` Y elevation for LevelDoors and `Flip 180°` option), with full undo support.
- **`PathNode_Area` Enemy Patrol Generator** — Place a built-in `PathNode_Area` volume, pick 1–25 nodes, and scatter/randomize well-spaced PathNodes inside the room (with floor placement and undo/redo) — paired with redesigned HiDPI PathNode billboard icons.
- **50% Dissolve Placement Preview** — Hovering before placing Static Objects or Entities previews the actual 3D model using HPL2's clean 50% dissolve effect (solidifies while holding left-click to place).
- **`Shift + Q` / `Shift + W` 90° Placement Rotation** — Snap-rotate objects by ±90° during placement for fast modular wall and room building.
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
1. Download `HPL2_Toolhub_V1-linux-x86_64.tar.gz` from the **[GitHub Releases](../../releases)** page.
2. Extract it anywhere you like:
   ```bash
   tar -xzf HPL2_Toolhub_V1-linux-x86_64.tar.gz
   cd HPL2_Toolhub_V1-linux-x86_64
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
1. Download `HPL2_Toolhub_V1-windows-x86.zip` from the **[GitHub Releases](../../releases)** page and extract it anywhere.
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
./scripts/package_release.sh V1
```
Produces `dist/HPL2_Toolhub_V1-linux-x86_64.tar.gz` and its `.sha256` checksum.

---

## Useful Controls & Shortcuts

| Action | Shortcut |
|---|---|
| Switch Editor Tab | Click top tab bar |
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
