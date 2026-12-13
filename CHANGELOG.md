# Changelog

## HPL2_Toolhub V1 (`v1.0.0`) — Initial Public Release

First public Linux x86_64 release of **HPL2 Toolhub**, combining all four HPL2 editors (*Level Editor*, *Model Editor*, *Material Editor*, and *Particle Editor*) into a unified modern studio application.

### Core Platform & UI Modernization
- **Unified 4-Tab Native 64-bit Linux App** — Level Editor, Model Editor, Material Editor, and Particle Editor in one window with shared resources and instant switching.
- **Modern Dark Studio Theme** — Overhauled widgets, crisp Inter HiDPI bitmap fonts, 64×64 studio icons with wide labeled sidebar buttons, and modernized checkboxes.
- **Live Window Resize & UI Scaling** — Drag-to-resize/maximize OS window support plus live `1x`, `1.25x`, and `1.5x` UI scale selector.
- **Full UI Overlap & Layout Audit** — Fixed tab header overlays, bottom toolbar clipping, Material Editor right-side preview workspace layout, Particle Editor spacing, and side-panel listbox visibility across all four editors.
- **Modern 2D Color Picker** — Replaced legacy sliders globally with a 2D SV square, Hue & checkerboard Alpha bars, `NEW | ORIG` preview, Hex/RGBA/HSV readouts, Amnesia presets, and recent color swatches.

### Level Editor Features
- **Thumbnail Grid / List View Toggle** — Switch Static Objects, Entities, and Primitives Material browsers between text list and scrollable 2-column lazy-loaded thumbnail grids.
- **Live Search, Favorites & Personal Groups** — Real-time search box, `[Fav] Favorites`, and persistent custom groups for Static Objects, Entities, and Primitives.
- **Cross-Map Compound Library** — Fixed compound export/import across maps and added `[Compounds]` browsing (both saved library `.expobj` files and current-map compounds) inside the Entities browser.
- **Doorframe Auto-Place Door** — Automatic doorframe-to-door pairing from `AmnesiaDoorList` directly in the Static Object General tab, including LevelDoor `+0.1` Y offset, `Flip 180°`, and undo support.
- **`PathNode_Area` Scatter & Randomizer** — Built-in area volume for scattering/randomizing 1–25 enemy PathNodes inside rooms with floor placement, clear/re-randomize, undo/redo, and redesigned HiDPI PathNode billboard icons.
- **50% Dissolve Placement Preview** — Static Objects and Entities preview the rendered 3D model at 50% dissolve before clicking to place (full opacity while holding left-click).
- **`Shift + Q` / `Shift + W` 90° Placement Rotation** — Snap-rotate objects by 90° during placement.
- **Face Scaling & Corner Vertex Snapping** — Drag single faces of shapes/areas (`Ctrl` for symmetric), plus `Shift` corner-to-vertex snapping with live snap indicator line for both face scaling and moving.

### Model Editor Features
- **Fit to Mesh** — One-click Box, Sphere, Cylinder, or Capsule fitting to any submesh with `Auto/X/Y/Z` axis selection.
- **Create Body from Submesh** — Fits shape, creates physics body, and attaches submesh in a single click.
- **Center on Submesh** — Snaps selected shape to any submesh center.
- **Blender-Style Face Scaling & Corner Vertex Snapping** — Shared with Level Editor for collision shapes.

### Bug Fixes & Stability
- Fixed numeric TextBox input crash when editing transform positions/values.
- Fixed HomeDir XML loading for Favorites and exported Compounds.
- Fixed nested compound export, Decal `MaterialIndex` remapping, zero-scale matrix singularity, and invisible side-panel listboxes (`Areas`, `Primitives`, `Combine`).
