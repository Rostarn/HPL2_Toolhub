# Changelog

## HPL2_Toolhub V1.6 (`v1.6.0`) — Full Conversion & UI Studio (WIP Preview), Non-Destructive Visual Nodes, Configurable Autosave, Built-In Ambient Music Player, Tactile Scrub Wheels & Full UI Polish

Major studio expansion introducing an early **Full Conversion & Menu/UI Studio** preview, **non-destructive Visual Nodes ↔ Raw HPS merging**, a **Configurable Autosave & Crash Recovery** system across all 6 document editors, a **modern Built-In Ambient Music Player** with live EQ & Ogg Vorbis artist credits, **tactile bounded Scrub Wheels**, **optional UI Feedback Sounds** with per-sound volume knobs, **248 verified HPL2 AngelScript nodes**, **8 new Event Creator clip types**, a **redesigned Particle Editor & Level Editor sidebar**, and our refreshed **minimalist HPL2 Toolhub app icon**.

> **Heads-Up — Full Conversion Tools Are Currently Work in Progress (WIP):**
> The new **Full Conversion Settings** & **Menu / UI Studio** are still actively evolving. You are very welcome to test around, experiment, and send feedback, but **we do not recommend doing serious Full Conversion production work with it just yet**!
>
> **Heads-Up — Level Editor Lower Menu Moved to the Right Side (+ Subtle Bottom-Right Quick Grid Pop-Up):**
> In the **Level Editor**, the old bottom toolbar (`Grid`, `Snap`, `Viewport`, `Lighting`, `Clip Planes`) has been moved to a **`Grid & View`** toggle button in the left sidebar that opens cleanly on the right side (freeing up viewport height), with a tall **`Play Dev`** button pinned at the bottom of the left rail — plus a subtle **`^`** quick-popup button in the bottom-right viewport corner for fast Grid & Snapping access anytime. The **Model Editor** intentionally still keeps the classic bottom toolbar by default in case too many people prefer the traditional layout — let us know which one you prefer!

### Full Conversion Settings & Menu / UI Studio (WIP Preview)
- **Full Conversion Settings Tab (`Project -> Full Conversion Settings`)** — Configure `main_init.cfg`, `resources.cfg`, `game.cfg`, and `menu.cfg` across 4 clean sections: **Core & Resources**, **Player Settings**, **Inventory & Main Menu**, and **Menu & UI Studio**, plus standalone Windows/Linux launcher generation and Custom Story → FC upgrade scaffolding.
- **Unified `Player Settings` Studio** — Edit player physics, FOV, movement speeds, sanity drain, darkness, lantern settings, and character sounds in one scrollable view, complete with **Daniel (TDD)**, **Justine** (reading real `config/ptest_game.cfg` & `sounds/ptest/player/` assets), **Oswald Mandus (AMFP)**, and **Custom Saved Presets**, plus a live **Lantern `.ent` Inventory Icon preview**, **"Open in Model Editor"** (with open-project safety warning), and dynamic **`Play` ↔ `Stop` / `Pause` / Preview Volume** audio controls.
- **Visual Inventory Designer (`Menu & UI Studio -> Inventory Designer`)** — Dock-grid inventory editor with draggable 800×600 canvas, Left/Right/Hidden icon docking, 9-position resizable Tinderbox counter, custom `.tga`/`.dds` icons & 800×600 inventory backgrounds, 5 auto-scaling 9-slice frame styles (*Vanilla Vines, Clean, Metal, Stone, Parchment*), built-in **Modern** icon pack with 4-stage inspection (**All Stages** view), and bounded scrub wheels.
- **Main Menu Studio & Journal / Notes Studio** — Visually position the Main Menu logo & button stack with optical 50%/50% magnetic center guides, edit fonts/music/zoom sounds & FOV, and customize Journal/Notes/Diaries/Mementos backgrounds (including unique per-note `.ent` style assignment and built-in paper presets).

### Script Editor, Visual Nodes & Event Creator
- **Non-Destructive Visual Nodes ↔ Raw HPS Merge + Quick-Jump Buttons (Critical Bug Fix)** — Visual Nodes now emit generated code & metadata inside a dedicated `// >>> TOOLHUB_NODES_CODE_BEGIN ... END` managed region with single-line `TH_Nodes_OnStart()` / `OnEnter()` / `OnLeave()` hooks. Hand-written Raw HPS code stays cleanly at the top and is **100% preserved** whenever you switch between **Nodes**, **Event Creator**, and **Raw HPS**, paired with 1-click **`Manual` / `Nodes` / `Events`** jump buttons in Raw HPS view.
- **248 Verified HPL2 AngelScript Nodes** — Audited the entire HPL2 Engine Scripts wiki & engine source (`LuxScriptHandler.cpp`), adding dozens of missing nodes (including `TeleportPlayer`, player/enemy/prop/inventory/audio/checkpoint/effect scripts) and fixing `GiveItem` (`Health`/`Sanity`) and `IfEnemyState` enum values.
- **8 New Event Creator Clip Types** — Expanded the timeline with 8 additional gameplay & cinematic clips (including `MapFog`, `AudioSlowMo`, `LanternControl`, `EnemyCue`, `PropRotate`, `MapFinale` `ChangeMap`/`StartCredits`, and more).
- **Redesigned Top Bars & Color-Coded Palette Cards** — Replaced cramped shortened buttons with full-word labels, distinct Action vs. Toggle visuals, grouped categories, and a **`Short` / `Full` Category** pill switch in both the Nodes and Event Creator lists.

### Built-In Ambient Music Player, Configurable Autosave & Tactile UI Sounds
- **Modern Top-Bar Ambient Music Player (`Music`)** — Listen to Amnesia, Justine, AMFP, Penumbra, or Custom Story ambient `.ogg` tracks right inside the editor while you work (playback persists across all 7 tabs and automatically yields when Event Creator or Main Menu Studio auditions audio). Features a live 7-bar animated spectrum EQ, interactive `MM:SS` scrub/seek bar, vector transport controls & mute/volume slider, `Ambience`/`All` + `Loop`/`Auto-Next`/`Shuffle` segmented pills, live search, color-coded track cards, native **Folder Select Mode** (pick any game or `music/` folder to recursively index all subfolders), and automatic **Ogg Vorbis Artist / Composer / Album / Title metadata** credits!
- **Configurable Autosave & Crash Recovery (`Settings -> Autosave`)** — Dirty-only revision tracking across all 6 document editors (Level, Model, Material, Particle, Script, Lang), atomic `.tmp`→rename writes, selectable interval (`1–30 min`), retention count, **Safe Backups Only** vs. **Direct Save + Backups** (with vanilla base-game asset protection across all editors), **Next to File / Central / Custom Folder** location modes (with native folder picking), startup **Recover Unsaved Work** dialog (restoring original paths + dirty state), and subtle top-bar `Autosaved HH:MM` toast.
- **Optional Tactile UI Feedback Sounds (`Settings -> UI Sounds`)** — Custom `.ogg` button clicks, scrub-wheel ticks, object-placement ticks, subtle Delete & Rotate Slide sounds, and save chimes (**OFF by default**; opt-in anytime with individual per-sound `0–100%` volume knobs, live preview, and custom `.wav`/`.ogg`/`.snt` file swapping).

### Studio-Wide UI Facelift — Tactile Scrub Wheels, Level & Particle Editors
- **Tactile Bounded Scrub Wheels** — Replaced tiny spin arrows across Level, Model, Material, Particle, and Settings editors with chunkier knurled drag-scrub wheels featuring visible Min/Max gauges, **`Shift`-precision fine stepping**, zero reversal dead-zone at limits, and smooth focus-safe mouse capture.
- **Level Editor Sidebar, Subtle Quick Grid Pop-Up & Right-Panel Overhaul** — Moved **Patrol Paths**, **Sound Design**, **Map Doctor**, **Replace Asset**, **Level Settings**, and **`Grid & View`** into the left sidebar with a tall **`Play Dev`** button at the bottom (auto-compacting cleanly on 1280×720 or scaled displays), added a subtle **`^`** quick Grid & Snapping popup card in the bottom-right viewport corner, gave **Sounds**, **Decals**, and **FogAreas** (both pre- and post-placement, with 6 atmosphere presets & live gradient preview) spacious color-coded right panels, and fixed Patrol Path Designer overlaps.
- **Particle Editor Redesign** — Upgraded to symmetrical 5-per-row multi-row studio tabs, moved **Quick VFX Presets** into its own dedicated **Presets** tab, modernized emitter action vs. Mute/Solo toggle controls, and applied bounded scrub wheels throughout.
- **New Minimalist HPL2 Toolhub Icon** — Updated the application icon across Linux, Windows `.exe`, and shortcuts.

### Stability & Pre-Release Audit Fixes
- Fixed a shutdown texture double-free crash in the Inventory Designer & Lantern icon preview, fixed `cMusicHandler` Pause→Stop audio freeze and live preview volume updates, fixed `O`/`L` (Clip Plane) & `F8` (Fullbright) shortcuts in Level Editor side-panel mode, fixed Material Editor dirty tracking for UV animations / texture unit switches / material variables, fixed Joint EditBox card overlaps, fixed Model Editor lower toolbar initial height clipping, and excluded internal Toolhub cache folders from Release `.zip` exports.

---

## HPL2_Toolhub V1.5.2 (`v1.5.2`) — Clean Windows Packaging & Defender False-Positive Fix

Small packaging update eliminating Windows antivirus/Defender false-positive triggers in the Windows release archive and simplifying installation.

### Changes
- **Removed `.bat` & PowerShell Scripts from Windows Release Zip** — Removed `Create_Desktop_Shortcut.bat` (which invoked `powershell -ExecutionPolicy Bypass` + `WScript.Shell`) and `run_toolhub.bat` from the Windows release package, which caused Windows Defender and browser heuristics to flag the archive on some systems.
- **Direct Drop-In Windows Install + `HOW_TO_INSTALL.txt`** — Copy `HPL2_Toolhub.exe` and `assets/` directly into your *Amnesia: The Dark Descent* folder and double-click `HPL2_Toolhub.exe`! Added automatic exe-folder working directory resolution (for Desktop shortcuts) and a friendly install dialog if launched outside the Amnesia directory.
- **Embedded Windows `VS_VERSION_INFO` Metadata** — Added full PE product name, description, version (`1.5.2.0`), and GPLv3 copyright metadata to `HPL2_Toolhub.exe` alongside the embedded application icon.

---

## HPL2_Toolhub V1.5.1 (`v1.5.1`) — Event Creator Audio & File Browser Patch

Small maintenance patch fixing mono audio playback in the Event Creator and semicolon file filters across the file browser.

### Fixes & Improvements
- **Fixed Mono SFX / GUI Sound Audio Corruption (OpenAL Listener NaN Fix)** — Fixed an original HPL2 engine bug where `iLowLevelSound::m_mtxListener` started uninitialized (or became `NaN` from degenerate Ortho camera vectors), causing mono `.snt` clips (`Play GUI Sound` & `Play 3D Sound`) to inject `NaN` positions into OpenAL and blast static or mute/click over the entire mix until the clip ended. Non-3D GUI sounds now also use true `AL_SOURCE_RELATIVE = AL_TRUE` centered at `(0, 0, 0)`.
- **Event Creator Preview Master Volume & Sensible Defaults** — Added a live **`Vol`** preview master slider in the Event Creator top bar (click/drag `0%–100%`, mouse wheel `±5%`, right-click to mute; affects editor preview only, never exported `.hps`), lowered default `Play GUI Sound` / `Play Music` / `Play 3D Sound` starting volumes to comfortable levels, and routed `.snt` `.ogg` preview playback through the clean streaming path.
- **Fixed File Browser Multi-Extension Filters (`0 files` Bug)** — Updated `iFileBrowser::AddFilter()` globally to split `;`-separated masks (`*.ogg;*.wav`, `*.png;*.tga;*.dds`), fixed Linux `cPlatform::FindFilesInDir()` UTF-8/long-path handling, and added `.snt` / `.ogg` / `.wav` / `All Files` categories to the Event Creator file picker.

---

## HPL2_Toolhub V1.5 (`v1.5.0`) — Pro NLE Event Creator, Visual Node Studio, Model Editor Overhaul & Screen Overlays

Major studio update transforming the **Event Creator** into a full-featured NLE cutscene editor, overhauling the **Model Editor** with smart hybrid auto-shapes, live 3D joint gizmos, and vanilla overwrite protection, upgrading the **Visual Node Scripter** with an interactive minimap, graph validator, and live debug tracing, and introducing a **Screen Overlays** system across both editors.

### Event Creator — Pro NLE Timeline, Screen Overlays & Real-Hinge Doors
- **Full NLE Timeline Toolkit** — Added **Named Cue Markers** (`M`, `[`/`]`, drag to move, double-click to rename, magnetic snapping), **Loop Region `In` / `Out` Brackets** (`I`/`O`), **Ripple Edit Mode** (`R`, shifts downstream unlocked clips on move/resize/delete), **Clip Linking** (`Ctrl+L`), **Track Lock** (`L` / `Alt+L`), **Track Solo** (`S` / `Alt+S`), **Draggable Track Heights**, **Track Renaming / Coloring / Subtrack Grouping**, **Time-Stretch Dialog** (`Ctrl+T`), and a persistent **Scare Snippets Library** (`Snip` tab + `Save Snip` / `Alt+P`).
- **Upgraded Automation Curves & Circular Handles** — Added **AUTO** & **SNAP** pill switches, point copy/paste (`Ctrl+C`/`Ctrl+V`), deadzone click protection, **zero-subpixel time-anchored points** when extending/retracting clips, anti-aliased **circular ring-with-dot handles**, and extended automation curve support to Camera Dolly, LookAt, FOV, Roll, HeadMove, Shake, Fade, PostFX, Overlays, and Door Open/Close.
- **Screen Overlays (`Ovl` Track) & 1-Click FC Asset Export** — Added **Black Bars (Letterbox)**, **Screen Mask / Vignette** (`DarkVignette`, `Keyhole`, `GasMask`, `Binoculars`, or **Custom `.png`/`.tga`/`.dds`**), **Blood / Claw / Slash Splatter `[Vanilla]`**, and **Screen / Memory Flash `[Vanilla]`** — all rendered live over the 3D preview monitor, plus a 1-click **`Export FC Overlay Assets (.tga + .cfg)`** generator for Full Conversions.
- **5 Horror Gameplay Clips & Automation-Driven `Door Open / Close`** — Added `PlayerMotion` (speed/crouch with live 3D crouch drop), `PostFX`, `PropImpulse`, `MoveObject`, `EnemyPatrol`, and **`Door Open / Close`** (reads true `.ent` `<JointHinge>` pivots in Live 3D Preview and compiles a 25Hz local-force curve timer in `.hps`!).
- **Live 3D Preview Polish** — Added 3D **Camera Path Spline & Waypoint Overlay**, top-down **`CAM PATH`** radar, smooth fading **Amnesia Subtitle Overlay**, and live bouncing **Stereo Master Audio Peak Meter** with peak hold directly on the Live 3D preview monitor, plus automatic `.lang` subtitle syncing and `Ctrl+S` saving.

### Visual Node Scripter — Minimap, Graph Validator, Overlays & Live Debug Trace
- **Right-Click & `Space` Fuzzy Context Search** — Right-click empty canvas, press `Space`/`Shift+A`, or drag off any pin to fuzzy-search & auto-wire nodes.
- **Double-Click Wire Reroute & Auto-Arrange Graph** — Double-click any wire (or press `R`) to insert a Blueprint Reroute Dot; click **`Arrange`** (`Ctrl+Shift+L`) for automatic left-to-right column layout, plus horizontal/vertical alignment tools (`Alt+A`).
- **Interactive Corner Minimap & Resizable Sticky Notes** — Click/drag corner Minimap (`M`) showing colored **Group Names**, nodes, error markers, and viewport camera box, plus draggable **Resizable Sticky Notes** (`+Note` / `N`).
- **Live Graph Validator & `View in Raw` / `Debug Trace`** — On-canvas Red (`X`) & Amber (`!`) error/warning badges validating live Map Objects, Event Sequences, and disconnected chains (`F8` cycles issues), expanded chain preview with 1-click **`View in Raw`** jump & highlight, **`Debug`** trace toggle (`Alt+D`) injecting `AddDebugMessage(...)` at every node for live Amnesia Dev Mode tracing, **6 Screen Overlay `[OVL]` nodes**, and **`Slow Open / Close Door`**.

### Model Editor — Hybrid Auto-Shape Fit, 3D Joint Gizmos, Model Doctor & Vanilla Protection
- **Hybrid OBB + Voxel Auto-Shape Fit & Body Presets** — Dramatically improved automatic collision shape generation for angled/flat meshes, chairs, tables, and complex furniture, plus 1-click **Body Presets** (*SwingDoor, Heavy Box, Grab Prop, etc.*).
- **Left Sidebar `ENTITY` Tools & Redesigned Editors** — Moved **Variables**, **Animations**, and new **Model Doctor** into the left sidebar with custom icons and modernized layouts; added **SubMesh `Edit Material (.mat)` + Pivot Tools** (`Floor Y=0`, `Center XZ`, `Target H Rescale`) and a Physics Test **Animation Event Timeline Scrubber**.
- **3D Joint Limit Gizmos & Studio Joint / Sound Inspectors** — Bold 3D ribbon sweep arcs for Hinges and travel rails for Sliders, plus redesigned Joint & Sound inspectors with live 2D protractor/rail/cone visualizers, color-coded Min/Max sliders, and dual-handle 3D falloff range sliders.
- **Vanilla Asset Overwrite Protection** — Modern warning modal (`Cancel`, `Overwrite Anyway`, `Save As Copy...`) preventing accidental overwrites of vanilla Amnesia models.

### Core Fixes & Keybindings
- **OS Window Close (`X`) Fixed** — Fixed SDL2 `SDL_WINDOWEVENT_CLOSE` and unfocused/paused engine wait-loop handling so clicking the standard top-right OS window `X` cleanly prompts and exits.
- **54 Customizable Keybindings** — Expanded **Settings -> Keyboard Layout** with 11 new Event Creator shortcuts and 6 new Visual Node shortcuts (all rebindable and exportable/importable).
- **UI & Font Polish** — Fixed `cWidgetTabFrame` phantom `< >` scroll arrows overlapping tabs globally, and replaced unsupported Unicode em-dash/bullet glyphs across all Toolhub status bars and inspectors.

---

## HPL2_Toolhub V1.4.1 (`v1.4.1`) — Patch & QoL Update

Small follow-up patch addressing early `v1.4.0` community feedback and polishing the Event Creator preview.

- **Connected PointLight Fixes** — Fixed auto-created lamp-connected PointLights staying at full brightness regardless of `Conn. Amount` (now uses black `Base Diffuse` with real-time additive preview matching HPL2's `LuxProp_Lamp` behavior), hid the non-functional `Cast Shadows` toggle on PointLights & BoxLights (SpotLights only), and prevented Map Doctor from flagging lamp-driven lights.
- **Object Browser "Search All" Toggle** — Added a glowing **`ALL`** pill switch beside the search box in Static Objects & Entities browsers so you can search across all categories in that browser without selecting a category first.
- **Event Creator Live 3D Preview & Audio Seeking** — Added a live 3D preview monitor (`3D Live` + `Lantern` toggles) rendering the open Level Editor map in real time with smooth camera movement (`CameraMove`, `LookAt`, `CameraRoll`, `HeadMove`, `FadeFOV`, `ScreenShake`, `SanityHit`), live light/lamp/entity preview, and mid-clip audio seek/resume when starting playback partway through a sound or music clip.

---

## HPL2_Toolhub V1.4 (`v1.4.0`) — Event Creator Timeline Studio, Patrol Path Designer, Map Doctor, AMFP Asset Packs, Keybindings & Tab Status Glow

Major creative & workflow expansion introducing the **Event Creator** cutscene/flashback timeline studio, **Enemy Patrol Path Designer** with glowing 3D arrows, **Map Doctor** one-click health checker, **AMFP & Custom Asset Pack Bridge**, **Live Keybindings** with Export/Import, **Glowing Saved/Unsaved Tab Indicators**, and a deep stability audit across the entire suite.

### Event Creator — Cutscene & Flashback Timeline Studio (`Script Editor -> Nodes | Event Creator | Raw HPS`)
- **Video-Editor Playlist Timeline** — 50 color-coded non-overlapping tracks (`Camera & Player` cyan, `Audio & Voice` amber, `Subtitles & Text` emerald, `World & Scares` coral) with drag-from-palette placement, live snapped ghost preview, horizontal & vertical scrollbars (`Wheel` L/R, `Ctrl+Wheel` zoom around cursor, `Shift+Wheel` U/D), Magnetic Edge/Playhead snapping, Split/Razor tool (`S`), Multi-Select & Group Drag (`Shift+Click`, `Ctrl+A`), Arrow-key nudging, Loop (`L`), Fit (`F`), Auto-Follow, and Per-Track Mute (`M`).
- **Real Audio Waveforms & FL Studio-Style Automation Envelopes** — Decodes real `.ogg`, `.wav`, and `.snt` waveforms directly inside audio clips, auto-sizes clips to their exact audio length, supports draggable volume/fade-in/fade-out automation dots with live real-time preview volume modulation, and exports clean AngelScript fade/stop cues.
- **Cutscene Camera Toolkit & Visual Nodes Integration** — Includes `Camera Move (Dolly)` (reads live 3D `PlayerStart` coordinates from the open Level Editor map and generates smooth ~60fps vanilla AngelScript camera motion), `Camera Cut`, `Camera Tilt / Roll`, `Head Offset`, `Return player at end`, Pickup/Interact/LookAt triggers, and a **`Start Event Sequence`** action node in Visual Nodes synced live with Event Creator sequences.

### Level Editor Power Tools — Patrol Path Designer & Map Doctor
- **Enemy Patrol Path Designer (`Edit -> Patrol Path Designer...`)** — Select any enemy, toggle **Drop Waypoints in 3D**, and left-click floors in the viewport to drop undoable `PathNode` areas connected by **glowing 3D directional arrows & waypoint beacons** (or import existing routes from `.hps`). Customize per-waypoint wait times & idle animations, reorder nodes, and click **Generate & Sync to Script (`.hps`)** to inject clean `AddEnemyPatrolNode(...)` functions.
- **Map Doctor (`Edit -> Map Doctor (Health Check)...`)** — One-click map health & bug scanner checking for missing `PlayerStart` areas, duplicate object names (with 1-click undoable **Auto-Fix Duplicate Names**), missing `.dae`/`.msh`/`.ent`/`.snt`/`.ps` assets, heavy shadow-casting lights, unconfigured `LevelDoor`s, enemies without `PathNode`s, missing `.hps` callbacks, and missing `extra_english.lang` entries. Double-click any issue to snap the camera right to that object.
- **Fullbright Fix & Direct Level Editor Dev Launch (`F5`)** — Fixed the rotating dark shape artifact in Fullbright mode (including ortho viewport camera tracking) and added a direct **`Play Dev (F5)`** button right in the Level Editor lower toolbar & `File -> Test Map in Dev Mode (F5)`.

### Non-Destructive AMFP & Extra Asset Packs Bridge (`Settings -> Asset Packs`)
- **Mount *A Machine for Pigs* & Custom Asset Packs Without Touching Game Files** — Auto-detect or browse your AMFP or community asset pack folder to browse its static objects, entities, sounds, textures, and particles cleanly separated from stock TDD assets, plus **1-click AMFP Asset Bundling** in Project Overview to package only the external assets your custom story uses.

### 4-Tab Studio Settings, Live Keybindings & Glowing Tab Bar
- **Reorganized 4-Tab Settings Window** — Cleanly split into **`Display & Perf`**, **`Theme & Style`**, **`Asset Packs`**, and **`Keybindings`**.
- **Live Keybindings with 4-Column Table & Export/Import** — Browse, filter, search, and live-rebind **37 shortcuts** across Level Editor, Viewport & Tools, Event Creator, and Visual Nodes with instant apply (no restart), live menu label updates, conflict warnings, **Reset/Unbind**, and **`.cfg` Export & Import**.
- **Glowing Saved / Unsaved Tab Status Indicators** — Top Toolhub tabs now display a breathing **amber/gold glowing underline & pip** when a tab has unsaved changes (even on background tabs!) and a crisp **emerald green underline, pip & save-bloom flash** when saved.

### Comprehensive Bug Audit & Stability Fixes
- Fixed `SavePreferencesNow()` config pointer teardown, SDL2 unbound shortcut misfires (`eKey_None`), shortcut unregistering on editor destroy, Object Browser top-level folder shadowing (`lights`/`misc`/`models`), Linux Dev Mode absolute path mounting for AMFP/Extra Packs, Event Creator `std::sort` strict-weak-ordering UB, malformed WAV chunk handling, audio cleanup across tab switches, `UpsertManagedCodeBlock` nested-brace/comment parsing, Map Doctor XML DOM leak, and `cSurfacePicker` state restoration.

---

## HPL2_Toolhub V1.3 (`v1.3.0`) — Visual Node Scripting, Sound Designer, Particle & Material Overhaul, Dev Launch & Level QoL

Massive studio expansion introducing **Visual Node Scripting**, a **Visual `.snt` Sound Designer**, **1-Click Dev Environment Launch**, a **Particle & Material Editor Overhaul**, **Level Editor Power Tools** (Snap-to-Floor, Batch Lights, Find & Replace Asset, Atmosphere Mood Presets, Fullbright Builder Mode), **5 new Studio Themes** (including Bumblebee!), and official **HPL2 Toolhub app icons & desktop launchers**.

### Visual Node Scripting (`Script Editor -> Nodes <-> Code`)
- **Construct/Blender-Style Node Workspace** — Switch cleanly between visual **Nodes** and raw **Code** via an animated pill toggle in the Script Editor. Drag events/actions straight from the palette or press **`Shift+A`** for a searchable Quick-Add popup.
- **Full Graph Authoring** — Multi-output branching from any Event/Flow node, box selection + **Group Frames** (`Ctrl+G` with custom titles), **Reroute Dots**, resizable **Sticky Notes**, middle-mouse panning, smooth rounded nodes with category icons, **`Locate in 3D`** (jumps Level Editor camera right to any referenced entity!), and live `.hps` AngelScript generation.

### Sound Workflow & Visual `.snt` Sound Designer
- **Visual `.snt` Sound Designer** — Create or edit Amnesia `.snt` XML files visually without editing raw XML: manage multiple Main `.ogg`/`.wav` variations plus optional Start/Stop clips, live DAW Volume Fader & real-time clip audition, Min/Max Distance, 3D/Loop/Stream/Fade/Occlusion/Random/Interval/Priority, and **5 quick audio presets**. Reachable from Sound Browser, Sound Placement panel, Selected Sound Inspector, and `Edit -> Sound Designer (.snt)...`.
- **Upgraded Sound Browser & DAW Volume Faders** — Fixed legacy Sound Browser icon use-after-free crash and Linux relative-path bug; added interactive color-coded **DAW Volume Faders** with live volume adjustment during audition, `.snt` default tick markers, smart default syncing when unchecking `Use .snt File Defaults`, and Cyan/Amber 3D falloff radius spheres.

### Level Editor Power Tools & Atmosphere
- **Snap to Floor / Surface (`End` Key)** — Drops selected object(s) flush onto surfaces directly below using mesh-accurate downward raycasts and bounding-box bottoms in one undoable action.
- **Multi-Edit & Batch Light Tweak** — Selecting 2+ objects opens a rich Multi-Edit inspector with **Snap to Floor**, **Find & Replace Asset**, **Active ON/OFF**, and (when lights are selected) 1-click **Brightness (`-20%`..`+20%`)**, **Radius (`-20%`..`+20%`)**, **Warmer / Cooler** color temp tint, **Shared Color Picker**, and **Shadows ON/OFF** (all undoable).
- **Find & Replace Asset (`Edit -> Find & Replace Asset...`)** — Lists every unique `.dae` Static Object or `.ent` Entity in the map with instance counts and swaps across **Entire Map** or **Selected Objects Only** while preserving transforms and properties in one undoable action.
- **Atmosphere & Mood Presets + Fullbright Builder Mode (`F8`)** — 6 curated Amnesia mood presets (*Mansion Candlelight, Damp Cellar, Foggy Courtyard, Deep Cistern, Shadow Nightmare, Clear Neutral*) in `Level Settings` that set Global Fog, Skybox tint, and optionally update/create an Ambient `BoxLight`. Plus a 1-click **`Fullbright`** toggle (`F8`) in the lower toolbar that brightens the viewport and temporarily hides dense fog while building without modifying `.map` data.
- **Interactive Lamp -> PointLight Placement & Sync** — Floating button above selected lamps to create/connect a PointLight, interactive drag-height placement (`Ctrl+Scroll` to scale radius, click to confirm), and synchronized Lamp/Light editing in a dedicated Light tab.
- **Grid Snap Presets & Modern File Picker** — Quick `0.05` / `0.25` / `0.50` / `1.0` snap buttons right next to Snap Separation, plus a facelifted Open/Save file picker with type/paste path navigation and fixed Places sidebar.

### Particle Editor, Material Editor & Cross-Tab Bridges
- **Particle Editor Overhaul** — Interactive multi-stop **Color Gradient Editor**, emitter templates, live emission preview controls, and cleaner inspector spacing.
- **Material Editor Upgrade & Cross-Tab Bridges** — Enhanced live material preview controls plus one-click **"Edit in Model Editor"**, **"Edit Material"**, and **"Edit Particle"** bridges directly from Level Editor inspectors.
- **1-Click Dev Environment Launch, Deep Story Validator & ZIP Packager** — Launch your active map straight into Amnesia's windowed Development Environment with Debug Menu (with configurable resolution in Settings), run deep Custom Story validation (missing assets, script/lang cross-checks), and package a clean distributable `.zip` from Project Overview.

### Performance, App Icon & 5 New Studio Themes (16 Total)
- **Decoupled FPS Limiter & VSync** — Limit GPU frame rate (`30` / `60` / `90` / `120` / `144` / `Unlimited`) in Settings without adding mouse input latency.
- **5 Brand-New Studio Themes** — **Bumblebee (Black & Yellow)**, **Synthwave Outrun (Neon Cyber)**, **Copper Steampunk (Bronze)**, **Deep Abyssal (Oceanic)**, and **Sakura Blossom (Light)** (now 16 built-in themes + Custom Theme builder & `.ththeme` import/export).
- **Official HPL2 Toolhub App Icon & Launchers** — Custom high-res lantern/gear studio icon embedded into the Windows `.exe`, Linux window icon (`SDL_SetWindowIcon`), `./run_toolhub.sh --install-desktop`, and `Create_Desktop_Shortcut.bat`.

---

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
