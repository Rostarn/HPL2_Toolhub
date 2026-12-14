# Changelog

## HPL2_Toolhub V1.2 (`v1.2.0`) — Visual Lang Editor, Project Overview & Studio Polish

Major expansion turning **HPL2 Toolhub** into a **7-tab unified studio** with a dedicated zero-`[br]` `.lang` editor, full Custom Story Project Overview hub, upgraded Doorframe Auto-Placer, crisp HiDPI icons across all tabs & major buttons, and a comprehensive cross-platform stability & performance sweep.

### New 6th Tab — Visual Lang Editor (`Ctrl+6`)
- **Zero-`[br]` Plain-Text Authoring** — Write or paste multi-line text directly from any external editor; newlines auto-convert to `[br]` on save, smart quotes/em-dashes/ellipses sanitize automatically to Amnesia-safe characters, and `[new_page]` renders as a clean visual page-break divider.
- **Paired Entry Editing & Live XML Preview** — Notes (`Note_X_Name` + `Note_X_Text`), Diaries (`Diary_X_Name1` + `Diary_X_Text1`), and Inventory Items/Keys (`ItemName_X` + `ItemDesc_X`) edit Title/Name and Body/Description together on one screen with a live auto-converted XML preview strip.
- **Animated `Visual <-> Raw XML` Pill Toggle Switch** — Flip seamlessly between the 3-column Visual Editor and a full-width, syntax-highlighted monospace **Raw `.lang` XML** editor with line numbers, validation, and one-click **Format XML**.
- **Live Map & Script Auto-Detector** — Scans the currently open Level Editor map in real time (even before saving!) for Notes, Diaries, Items/Keys, Level Doors, Locked Door messages, Sign/Examine areas, and Emotion Stones, plus `.hps` script calls (`SetMessage`, `AddQuest`, `GiveHint`, `SetDeathHint`, `AddNote`, `AddDiary`). Shows `[OK]`, `[NEW]`, or `[UNSET]` status with 1-click **Add / Auto-Bind** and **Add All Missing**.

### New 7th Tab — Project Overview (`Ctrl+7`)
- **Custom Story Project Hub** — Browse all Custom Stories in one dashboard, create brand-new stories (with starter `.map`, `.hps`, `custom_story_settings.cfg`, `extra_english.lang`, and standard asset folders), generate paired `.map` + `.hps` files in one click, duplicate/delete maps, set StartMap, and clean stale `.map_cache` files.
- **Story Settings, Health Checker & Asset Browser** — Edit `custom_story_settings.cfg` and story description safely via TinyXML, auto-detect `PlayerStartArea` names, run live Story Health Checks, and double-click any `.map`, `.ent`, `.mat`, `.ps`, `.hps`, or `.lang` file to open it directly in its matching Toolhub tab.

### Doorframe Auto-Placer & Studio UI Polish
- **Upgraded Doorframe Auto-Placer** — Added `wall_door_frame_elevator` (`elevator_door`, `+0.5` Y), `wall_door_frame_large` (`safety_large_vert`, `level_wood_double` with `Scale X 1.15`), `safety_normal_vert`, and calibrated per-door Y offsets across Castlebase, Cellarbase (`+0.05` Y), Dungeonbase, and Mansionbase. Keeps the doorframe selected after placement, adds live **Rotate Door 180°** inside the frame, and instantly **replaces** the door when picking another option from the dropdown.
- **Upper-Right Active File Indicator on All 7 Tabs** — Displays the currently open relative file path and `*` unsaved marker consistently across Level, Model, Material, Particle, Script, Lang, and Project tabs.
- **33 New 64×64 HiDPI UI Icons** — Crisp duotone icons attached to all 7 top-bar tabs, Settings, Reload Assets, and major action buttons in Project Overview, Script Editor, Lang Editor, and Settings.

### Stability, Performance & Cross-Platform Bug Fixes
- Eliminated GPU texture leaks during live theme switching and icon loading via HiDPI icon caching and in-place procedural texture reuse.
- Fixed Windows Material Editor empty-path crash (`PlatformWin32`), custom story `.mat` & root directory resource registration, and European **AltGr** keyboard input in Script & Lang editors.
- Fixed ListBox auto-scroll-to-top jump on click, Project Overview use-after-free & New Story modal closing, Script Editor `ToggleLineComment` OOB crash, blinking caret, and AngelScript validator duplicate registrations.
- Fixed top tab-bar responsive layout thresholds at `1.25x`/`1.5x` UI scaling, Settings viewport clamping, and UTF-8 boundary safety in the Lang Editor.

---

## HPL2_Toolhub V1.1 (`v1.1.0`) — Script Editor, Themes & Studio Expansion

Major feature update expanding **HPL2 Toolhub** into a **5-tab unified studio** with an integrated AngelScript IDE, full Dark/Light/Custom theming with shareable `.ththeme` files, live SwingDoor preview, and Model Editor multi-joint packaging.

### New 5th Tab — Integrated Script Editor (`Ctrl+5`)
- **Automatic `.map` -> `.hps` Sync** — Opening or saving any `.map` in the Level Editor automatically loads its matching `.hps` script in the Script Editor (or prepares a clean `OnStart` / `OnEnter` / `OnLeave` template if none exists yet), with unsaved-edit protection and manual `Sync Map`.
- **AngelScript Syntax Highlighting & IDE Editing** — Bundled HiDPI monospace fonts, line numbers, active-line & error-line highlighting, selection, undo/redo (`Ctrl+Z`/`Ctrl+Y`), OS clipboard (`Ctrl+C`/`Ctrl+X`/`Ctrl+V`), smart auto-indent, `Tab`/`Shift+Tab` indent/unindent, `Ctrl+/` comment toggle, font zoom (`A-`/`A+`), and collapsible `Find` bar (`Ctrl+F`).
- **Real HPL2 AngelScript Compiler Check (`Check Script` / `F7`)** — Compiles scripts in-memory against AngelScript + all 261 real *Amnesia: The Dark Descent* script functions, highlighting errors in red and jumping directly to the error line and column.
- **Live Sidebars (`Map Objects` & `Script API`)** — Searchable, category-filtered list of named entities/areas/lights/sounds from the currently open Level Editor map (double-click to insert `"object_name"`), plus quick callback snippet buttons and a searchable 261-function API browser with signature preview and one-click call insertion.

### Appearance, Themes & Toolhub Settings
- **Studio Settings Dialog** — Accessible from the top Toolhub header bar on every tab, with instant live preview and full persistence in `HPL2_Toolhub.cfg`.
- **11 Built-In Studio Themes** — **Obsidian Dark**, **Amnesia Amber (Dark)**, **Midnight Violet (Dark)**, **Emerald Slate (Dark)**, **Brennenburg Crimson (Red)**, **Toxic Laboratory (Green)**, **Rose Quartz (Pink)**, **Brushed Steel (Gray)**, **Liminal Monochrome (B&W)**, **Studio Light**, and **Warm Parchment (Light)**, plus matching Dark & Light Script Editor syntax palettes.
- **Custom Theme Builder & Shareable `.ththeme` Files** — Click any of the 6 color swatches (`Backdrop`, `Panel`, `Card`, `Accent`, `Text`, `Code BG`) to edit with the HSV Color Picker, **Save** named presets to your personal library, **Export...** `.ththeme` files to share with others, and **Import...** community themes live.
- **Script Editor Font & Editor Preferences** — Switch live between 6 bundled fonts (`DejaVu Sans Mono`, `DejaVu Sans Mono Bold`, `Ubuntu Sans Mono`, `Liberation Mono`, `Noto Mono`, `Inter UI`), configure font size (`11–22px`), tab width (`2`/`4` spaces), line numbers, and auto-sync toggle.

### Level & Model Editor Upgrades
- **SwingDoor Live `OpenAmount` Preview** — Editing `OpenAmount` on any SwingDoor in the Level Editor rotates the door mesh around its real `<JointHinge>` pivot in real time (also applied on map load, clone, and undo/redo).
- **Model Editor Multi-Joint Splitter & Compound Packager** — Automatically splits multi-joint models (e.g., desks with both slider drawers and hinge doors) into valid standalone `.msh` + `.ent` pieces per joint type, and generates a ready-to-place Level Editor `.expobj` Compound plus a Single-Entity Grab Preset.

---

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
