# Rinne: the plan

Rinne (輪廻, the cycle of death and rebirth) is an add-on for The Line: Conway's Game of Life as a living wallpaper,
one world across linked screens, that you draw on, stamp known patterns into, and play or pause at any time.

This is the plan agreed with the owner on 2026-12-07 and completed on 2026-12-08. Section 3 lists every decision
taken; section 18 lists what could not be checked while planning.

**Status (2026-12-09):** P0 to P8 are done (the-line's side on its branch `rinne`): the engine, drawing a screen, the
shell hooks, linked worlds and gates, the interaction (the editor, drawing on the desktop, the compass), the catalogue
(the classics and 347 patterns from the Lexicon), the settings (Add-ons, Kagemusha's page, Rinne's page; the owner
likes the pages) and the extras (dashboard figures, notification gliders, the idle corruption). Waiting for the
owner: the compass's form and motion (8.3), the families and their order (10), the corruption's timing and look
(12.4), Golly's pattern folders (their licence). Next: P9, the release.

## Contents

1. Goals
2. What exists today
3. Decisions
4. Architecture
5. The engine
6. Drawing a screen
7. When it plays
8. Interaction
9. Cost budget
10. The pattern catalogue
11. Settings
12. Extras
13. Configuration
14. Packaging
15. Phases
16. Tests
17. Risks
18. Not verified while planning
19. Ideas not in this plan

---

## 1. Goals

- **Optional.** An add-on package: installing it adds Rinne, removing it takes Rinne away, and The Line never breaks
  without it.
- **Very light.** Cheaper than a video wallpaper on CPU, GPU and RAM, with measured targets (section 9).
- **A wallpaper like the others.** Chosen per screen, from its own page and from both wallpaper pickers.
- **Linked screens.** A cell leaving one screen enters the next; the outer edges wrap around (a torus).
- **Configurable.** Cell size, speed, rule, when it plays, battery, which screens are linked, the look.
- **Interactive.** Draw, erase, stamp known patterns, play and pause at any time.

Not in v1: other families of cellular automata (Generations, Larger than Life), HashLife-sized worlds, sound.

## 2. What exists today

Read from the code on 2026-12-07.

**The wallpaper.**
- `modules/desktop/Wallpaper.qml` is one `PanelWindow` per screen, on the Background layer (namespace
  `the-line-wallpaper`), with an empty input mask. `modules/line/TheLine.qml` loads it (Loader `wallpaper`) with
  `paused: root.fullscreen || Lock.locked || (Config.wallpaperStillOnBattery && UPower.onBattery)`.
- `Config.wallpaperKind(path)` returns `still`, `gif` or `video`, by file extension. The choice is stored as `wallpaper`
  (every screen) and `wallpapers` (`{ screen: path }`) in `config.json`, and set through `Accent.setWallpaper(path, screen)`.
- These files read the wallpaper path, and each one must handle a wallpaper that is not a file:
  - `Wallpaper.qml`
  - `TheLine.qml` (the intro, the welcome cover)
  - `LockBackdrop.qml`
  - `WallpaperPreview.qml`
  - `WallpaperStrip.qml` (SUPER+T)
  - the settings app's `WallpaperPicker.qml`
  - `Accent.qml` (matugen)
  - `Welcome.qml`
  - `Wallpapers.qml` (the file scan and the video thumbnails)

**The line's surface and the screen state.**
- The line's surface (`the-line`, Top layer, full screen) takes input only on the tiles while nothing is open. A click
  on the bare desktop therefore reaches the Background layer.
- Panels and dialogs get the keyboard through `HyprlandFocusGrab` (`keysHere`).
- `TheLine.qml` already computes, per screen, `fullscreen` (a real fullscreen, mode 2) and `desktopEmpty`.
- The shell runs `QSG_RENDER_LOOP=basic`. The perf rules apply: no animation of anything that changes every second,
  hidden items never tick, per-second updates share `Time`'s tick.

**The native half.**
- TheLine.Core (repo `the-line-core`) is a Qt QML plugin. Each service runs one worker QThread and emits only on a
  change.
- On the laptop it is reached through a bridge symlink inside `the-line-ui/TheLine/`. The shell must be restarted after
  each rebuild.

**The settings app.**
- `settings/services/Registry.qml` declares every row by kind: `toggle`, `slider`, `choice`, and custom components
  listed in `customs`. Rows with a `source` read and write another backend.
- `services/SettingsSections.qml` holds the spine, which the launcher searches too.

**Kagemusha and kokuin.**
- Kagemusha is the "Decoy screen" group of Settings > Displays (`settings/services/Kage.qml`, source `kage`).
  `kira-kagemusha` is a hard runtime dependency of `kira-the-line`.
- Kokuin is an app of its own (`kokuin.desktop`, `Exec=kokuin`).

**Keys.**
- `session/hyprland.lua` binds through `bind()`. It follows `keys.lua` (Settings > Shortcuts can move a key), and the
  description `"Group: text"` feeds the cheat sheet and the launcher.
- User Lua files are loaded with `pcall(dofile)` (`load_user`).
- Free today: SUPER+B, G, O, S, Z.

**This laptop's screens.**
- eDP-1: 2560x1440 at (0, 0), 165 Hz.
- DP-2: 1920x1080 at (2560, 0), 144 Hz.
- HDMI-A-1: 1920x1080 at (4480, 0), 60 Hz.
- All at scale 1.0. Under DP-2 and HDMI-A-1 lies a 3840x360 px area that no screen shows.

**Tools on the machine.**
- Qt 6.12, with `qsb` and Qt ShaderTools installed.
- Quickshell 0.3.2 (its binary has `IdleMonitor`).
- flux: `install -y <pkg>`, `remove <pkg>`. Recipes accept `optional =`.
- Privileged settings go through `session/the-line-settings-helper` and the polkit action `org.kira.the-line.settings`.

## 3. Decisions

Owner's choices, 2026-12-07.

| Question | Decision |
|---|---|
| Add-on shape | Generic add-on hooks (api 1), but only the hooks Rinne needs. A second add-on would need no new shell code. |
| Screens of different sizes | The area no screen shows is **hidden space**: simulated like the rest. Both axes wrap. No wall option. |
| When it plays, by default | **Where the desktop shows.** All four policies of section 7 are choices in the page. |
| Pattern picker | **Compass + ruler** (radial, two levels), plus keys **1 to 9** for favourites chosen in the page. As many patterns as can be found, sorted by family. The compass must fit The Line's style. |
| Settings | A new **Add-ons** section listing Rinne, Kagemusha and Kokuin, each one installed, removed and configured there. An installed add-on opens its own page: these pages are not in the spine but the settings search finds them. Kokuin opens its own app. Kagemusha moves there from Displays. Rinne is also offered in **both wallpaper pickers**. |
| Drawing on the bare desktop | A setting, **on** by default. |
| A world that settles | **Keep going** or **Add life** (default). The delay is set from 10 s to 2 min in 5 s steps. Patterns that repeat for a long time must be handled (section 5.3). |
| Name | **Rinne** (輪廻). Repo `the-line-rinne`, QML module `TheLine.Rinne`, recipe `kira-the-line-rinne`, add-on id `rinne`. |
| Keys | **SUPER+G** opens and closes the editor. **SUPER+SHIFT+G** plays and pauses. |
| Extras | All four of section 12: figures on the dashboard; notification gliders (a toggle); the lock shows the frozen world (automatic with a Rinne screen, as the lock already does with any wallpaper); an idle "corruption" in the seconds before the dim (a toggle, rolled back fast by any input). |

Added on 2026-12-08:

| Question | Decision |
|---|---|
| Special patterns | "Kira Linux" and "The Line", in **both styles**. A **sign**: each font pixel is a 2x2 block on a 4-cell pitch, so the text is a still life that stays until something hits it. **Burning**: solid 1-cell letters that dissolve into life when played. |
| Their place | **First in "Yours"**, under a "Kira" label at the head of that ruler. |
| Kira extras | A **text tool** (T in the editor): any text, in either style, with the same font. **"The Line" as a real line**: a 1-cell line of live cells under the real line, with a length picked so it unfolds symmetrically. **First world**: a fresh install starts with "Kira Linux" burning in the middle of the primary screen. |
| Editor | Opening it **pauses** the world (a setting, "Pause while editing", on by default). See 8.2. |
| Favourites | The defaults of 8.4 are confirmed. |
| Catalogue base | The **Life Lexicon**, Release 29 (the copy Golly ships), credited in the README. Its licence is CC BY-SA 3.0 (section 10), so the imported patterns keep it in `patterns/lexicon/`, apart from the GPL code. |
| Repos | `shinigami-os/the-line-rinne` (private for now): every commit is pushed. The-line's hooks: see the evening's table below (a branch). |

Added on the evening of 2026-12-08, after the P2 probe:

| Question | Decision |
|---|---|
| Colours | **Black and white** by default. The page offers two other modes: **Greys** (the theme's greys, no accent) and **Accent** (the accent marks births). Section 6. |
| Trail | **None** by default (still a setting, 0 to 15). |
| Grid | A setting to **show the grid** (every cell's gap drawn in a faint colour), off by default. |
| Accent from the wallpaper | When the primary screen shows Rinne, "accent from the wallpaper" gives **Kira violet**, the shell's default accent. |
| A value changed by a key | Shown where the shell shows a level today: **the clock tile** gives way to its name and value, as for volume and brightness (owner's suggestion). The shell offers it to add-ons as a hook (P3); Rinne uses it for play / pause and the editor's speed keys. |
| The-line's hooks | On a **branch, `rinne`**, pushed, merged into main once Rinne is complete. It lives in its own worktree, `Kira-Linux/the-line.rinne`, so the main checkout (the live shell, other work) stays on main. |

Added late on 2026-12-08, after P3:

| Question | Decision |
|---|---|
| Speed against the CPU target | **Keep 10 generations a second** (about 1.5 % of a core above idle on one drawing screen, section 9). |
| The Accent mode | **The cells in the accent** (section 6). |
| A test lock | Allowed for Rinne's checks (`ipc call line lockTest`, with `THE_LINE_DEV=1`). |

Defaults picked while planning, all changeable in the page:

| Setting | Default |
|---|---|
| Settled delay | 30 s |
| Speed | 10 generations per second |
| Cell size | 8 logical px |
| Notification gliders | on |
| Idle corruption | on, over the last 45 s before the dim |
| Favourites | see 8.4 (confirmed) |

## 4. Architecture

### 4.1 Pieces and where they live

Repo `the-line-rinne` (`git@github.com:shinigami-os/the-line-rinne.git`, private for now). The code is
GPL-3.0-or-later like The Line; the patterns imported from the Lexicon keep CC BY-SA 3.0 (`patterns/lexicon/LICENSE`).

```
CMakeLists.txt             the engine and runner libraries; qt_add_qml_module(URI TheLine.Rinne) and qt_add_shaders
                           (qsb at build time) from P2
src/World.{h,cpp}          engine (plain C++, no Qt): the grid, the rule, a step, tiles, edits and undo, hashes
src/Pattern.{h,cpp}        engine: RLE and plaintext reader and writer, the 8 symmetries, a line
src/Font.{h,cpp}           engine: the Kira font (our own glyphs), text as a sign or burning, for the Kira patterns and T
src/Settle.{h,cpp}         engine: repeats over the last 1024 generations
src/Layout.{h,cpp}         engine: link groups, world sizes, what each screen shows
src/Runner.{h,cpp}         Qt Core: one world on the worker QThread, its clock, queued edits, snapshots, save and load
src/Rinne.{h,cpp}          QML singleton: the screens, the worlds (one Runner per link group) and their settings, play,
                           edits on every world; each screen's placement for the views. P4 adds the gates and figures.
src/RinneView.{h,cpp}      QQuickItem, one screen's rectangle of a world, drawn as one textured quad
src/Material.{h,cpp}       the cell texture (R8, through QRhi), the material and its shader (shaders/rinne.vert,
                           shaders/rinne.frag, built by qsb), the quad's node
src/PatternImage.{h,cpp}   P5: QQuickItem, a pattern's still thumbnail (one upload, then nothing)
qml/                       module TheLine.Rinne.Addon (QML over Quickshell, apart from the engine's module so the probe
                           and anything else load TheLine.Rinne without Quickshell):
qml/RinneShell.qml         hook "shell": one per shell (IPC, gates, idle monitor, notification gliders, tools)
qml/RinneWallpaper.qml     hook "wallpaper" (and its `still` form for the lock)
qml/RinneOverlay.qml       hook "overlay": editor, ghost, compass, corruption (per screen, on the line's surface)
qml/Compass.qml, Ruler.qml the pattern picker
qml/RinnePage.qml          the settings page's own rows (screen links map, favourites)
qml/RinneConfig.qml        its config file, ~/.config/the-line/addons/rinne.json
qml/RinneFigures.qml       hook "dashboard"
addon/addon.json           the manifest
addon/hypr.lua             its two key binds
addon/thumbnail.png        for the wallpaper pickers
patterns/lexicon/          the imported catalogue (<family>/*.rle, index.json), CC BY-SA 3.0, its own LICENSE
tools/import-patterns.py   run by hand; its output is committed (a build never downloads anything)
bench/                     step timings; the probe window (Probe.qml: the module's view, the looks to compare, the
                           frame and CPU figures), kept as a tool (THELINERINNE_BENCH)
tests/                     ctest
```

**Where it installs.**
- The QML modules go to `${QT6_INSTALL_QML}/TheLine/Rinne` and `.../TheLine/Rinne/Addon`, like Core.
- The add-on data goes to `/usr/share/the-line-addons/rinne/` (`$XDG_DATA_DIRS/the-line-addons/` on other
  distributions).
- Never under `/usr/share/the-line/`: on the laptop that path is a symlink to the the-line checkout.

**Testing on the laptop.** Drags need real motion (`ydotool mousemove`, `ydotoold` running); a `cursor.move` warp
reaches the surface as its last point only. Close shell surfaces through IPC, never with a typed Escape (it reaches VS
Code once a grab ends).

**Development on the laptop.**
- The shell loads TheLine.Ui and Core from the installed `/usr/lib/qt6/qml/TheLine` (real folders since the packages of
  2026-12-06), not from the-line-ui: the P2 bridge symlink there was never seen, and is gone.
- So a shell that should load Rinne is started with `QML_IMPORT_PATH=<the-line-rinne>/build` (that folder holds only
  `TheLine/Rinne`; Ui and Core still come from the system).
- A user add-on folder `~/.local/share/the-line-addons/rinne -> the-line-rinne/addon`, which needs no root.
- The shell is restarted after each plugin rebuild (the hooks' QML is compiled into the plugin too).
- A live test of the branch: stop the session's shell loop and its `qs`, start
  `THE_LINE_DIR=<the-line.rinne> QML_IMPORT_PATH=<the-line-rinne>/build <the-line.rinne>/session/the-line-shell` through
  `hyprctl dispatch 'hl.dsp.exec_cmd(...)'`, then put back `config.json`'s wallpapers (main does not know `addon:`) and
  start `/usr/share/the-line/session/the-line-shell` the same way.

### 4.2 The add-on hooks in the shell

Manifest, `addon.json`:

```json
{
  "id": "rinne",
  "api": 1,
  "name": "Rinne",
  "about": "Conway's Game of Life as a living wallpaper",
  "module": "TheLine.Rinne.Addon",
  "shell": "RinneShell",
  "wallpaper": { "component": "RinneWallpaper", "label": "Rinne", "thumbnail": "thumbnail.png" },
  "overlay": "RinneOverlay",
  "settings": { "object": "RinneSettings", "keywords": "rinne life conway game of life cells glider pattern wallpaper" },
  "dashboard": "RinneFigures",
  "hypr": "hypr.lua"
}
```

Each hook: where it plugs into the-line, what Rinne gives it, and what happens when the add-on is absent.

| Hook | Where in the-line | What the add-on gives | Without the add-on |
|---|---|---|---|
| discovery | new `services/Addons.qml`: reads every `the-line-addons/*/addon.json` (system and user folders), keeps `api == 1` | the manifest | empty list |
| shell | `shell.qml`: one Loader per add-on | `RinneShell` | nothing |
| wallpaper | `addon:<id>` is a fourth kind in `Config.wallpaperKind`; `Wallpaper.qml` loads its component; a "Living" lane in both pickers; `WallpaperPreview` shows it live | `RinneWallpaper`, thumbnail | the value resolves to the screen's previous picture (`wallpaperPrevious`) or the default one; the config keeps `addon:rinne`, so a reinstall brings it back |
| still | `LockBackdrop.qml` | `RinneWallpaper { still: true }` | picture fallback |
| overlay | `TheLine.qml` `content`, between the wallpaper preview and the tiles. Its `wantsKeys` joins `dialogHere` (the focus grab). Its `wantsInput` selects `fullMask`. | `RinneOverlay` | nothing |
| settings | the Add-ons section; a hidden section per add-on; rows with `source: "addon:rinne"` read and written through the add-on's settings object; custom rows (kind `addon`, a `component` of the module) | `RinneSettings`: its `rows` and the values they use | listed as not installed |
| keys | `hyprland.lua` loads each add-on's `hypr.lua` with `pcall`. `bind()` is exposed as `the_line_bind`, so Settings > Shortcuts can move add-on keys too. | `hypr.lua` | no binds; the cheat sheet is unchanged |
| launcher | `Tools.list` plus each shell object's `tools` | its tools | nothing |
| cheat sheet | `Cheatsheet` tabs plus each shell object's `sheet` | a "Rinne" tab | nothing |
| dashboard | a slot in `PerformancePanel.qml` | `RinneFigures` | nothing |
| events | the shell interface's `toastShown(screen)`, sent by the clock tile of the screen where a toast grows (not `Notifs`: the settings app shares `Addons.qml` and has no `Notifs`); `idleDim` and `idleLock` on the interface. (The idle monitor lives in the add-on.) | it listens | nothing |

**Creating a hook's object.** The shell calls `Qt.createComponent(manifest.module, typeName)`, the Qt 6.5+ form that
takes a module URI. A missing or broken module gives a component in the Error state: it is logged once, and the add-on
counts as absent. No QML file of The Line ever `import`s an add-on module, so none of them can fail to load because
the add-on is gone.

**Bringing the keys to Hyprland.** `io.open` cannot list a folder. Way (b) was built in P3, so `io.popen` is not
needed: the shell writes `~/.config/the-line/hypr/addons.lua` (the `hypr.lua` paths, each loaded only if it still
exists) when the list changes, then reloads Hyprland, as it does for `keys.lua`. `hyprland.lua` sets
`the_line_bind = bind` and loads it after The Line's own binds.

**Removal while the shell runs.**
1. The Add-ons page first asks the shell to let the add-on go (`ipc call line addonUnload rinne`).
2. The add-on's objects are destroyed and the screens fall back to their pictures.
3. flux removes the files.

The loaded `.so` stays mapped until the next shell start, unused and harmless. After an install, the page sends
`addonRefresh`.

### 4.3 Why inside the shell process

Chosen: a QML plugin loaded by the shell.
- The shell already knows fullscreen, `desktopEmpty`, the lock, the battery and the focused screen.
- It costs a few MB of RAM.
- The editor, the compass and the page reuse TheLine.Ui.

Ruled out:
- **A second Quickshell process.** Another Qt and QML engine (tens of MB), and every piece of state copied over IPC.
- **A small native layer-shell client.** The lightest RAM, but its own Wayland, EGL, input and multi-screen code, and no
  UI kit for the editor and the picker.
- **QML only.** A Repeater of Rectangles or a Canvas is far too heavy. A ShaderEffect ping-pong on the GPU does GPU work
  at every generation, and the edits, the hashes and the figures need the cells on the CPU anyway.

The price of being in-process: a C++ bug takes the whole shell down (the session loop restarts it). Mitigations:
- tests built with ASan and UBSan;
- bounds-checked edit ops;
- a random-input pass on the pattern reader.

## 5. The engine

### 5.1 World and topology

**Which screens.** Rinne screens are the screens whose wallpaper is `addon:rinne`. They all share one world, except
the screens set to "own world" in the page.

**The shared world.**
- It covers the bounding box of its screens, in Hyprland's logical layout.
- With a cell size `c` (logical px): `W = ceil(bboxW / c)` and `H = ceil(bboxH / c)`. Cell `(i, j)` is the square at
  `(bbox.x + i*c, bbox.y + j*c)`.
- Both axes wrap. The cells no screen shows are hidden space and live like the others.
- On this laptop at `c = 8`: 800 x 180 cells, of which the hidden strip under DP-2 and HDMI-A-1 is 480 x 45.

**What each screen shows.**
- A screen draws the cells its rectangle covers, and the shader gets the sub-cell offset.
- So a cell cut by a seam (with `c = 12`, 2560 / 12 is not whole) shows its left part on one screen and its right part
  on the next, like a window straddling two screens.
- A screen with its own world covers its own rectangle and wraps on itself.

**Crossings to test (P1, this layout):**
- a glider leaving eDP-1's right edge at y = 400 enters DP-2 at y = 400;
- one leaving DP-2's bottom crosses 45 hidden rows and comes back at DP-2's top;
- one leaving HDMI-A-1's right edge comes back at eDP-1's left edge.

**A layout change** (a screen plugged or unplugged, Settings > Displays, mirroring):
- A new world is made, and the old cells are copied by layout position, so whatever still overlaps survives.
- A mirrored output has no picture of its own and is left out.

**Fractional scales.**
- Positions are logical, so seams stay exact.
- At scale 1.25, a 6 px cell is 7.5 device px, and cell widths alternate between 7 and 8.
- The page points out the cell sizes that land on whole device pixels on every screen (multiples of 4 at 1.25).

### 5.2 One step

**The cells.**
- One byte per cell (0 or 1), in two buffers, each with a one-cell halo. Wrapping copies the edges into the halo, so the
  inner loop has no modulo.
- One fused pass counts the neighbours with running column sums and applies the rule from an 18-entry table
  (`birth[9]`, `survive[9]`, built from the rule string). The same pass writes the display byte.

**The display byte** (what the shader reads, one R8 texel per cell):

| Value | Meaning |
|---|---|
| 0 | empty |
| 1 to 15 | dead for that many generations: the trail, fading |
| 128 | born this generation |
| 129 | alive for longer. Not counted further, so a still life stops changing after one generation and costs no more uploads. |

**Tiles of 32 x 32 cells.**
- A tile is stepped only if it or one of its neighbours changed in the last generation.
- A tile whose trails are still fading only decays its trail bytes.
- So a settled corner of the world costs nothing. Tiles on and tiles off must give identical worlds (tested).

**Rules.**
- B3/S23 (Conway) by default.
- Offered: HighLife B36/S23, Day & Night B3678/S34678, Seeds B2/S, Life without death B3/S012345678, Maze B3/S12345.
- Any `B.../S...` can be typed by hand.
- The pattern catalogue shows only the patterns of the current rule.

**Threading.**
- One worker QThread (like Core) steps every world.
- After a step it publishes an immutable snapshot through a triple buffer: the worker writes one, the views read the
  latest, and only the swap takes a short mutex. The snapshot carries the generation number and a bitmap of the
  changed tiles.
- The GUI thread never runs a step.

**The clock.**
- One QTimer per running world, on the worker, every `1000 / speed` ms.
- A paused world has no timer at all.

### 5.3 Settled worlds, and the patterns that repeat for a long time

**How a repeat is found.**
- After a step, each changed tile's 64-bit hash is recomputed, and the world hash mixes the tile hashes.
- The last 1024 world hashes are kept with a map from hash to generation, so a repeat of period `p <= 1024` is found in
  O(1) per generation.
- A repeat counts only once the next `p` generations repeat too. That confirmation rules out a hash collision.

**Why patterns that "repeat for a long time before changing" cannot fool it.**
- The world is closed and deterministic: once its whole state has repeated, it repeats for ever, and only an edit can
  change that. So an exact repeat is never a false "settled".
- What escapes the detector is the opposite case:
  - periods longer than 1024 generations (rare in random soups);
  - things that never repeat. For example, a lone glider on a torus repeats only after about `4 * lcm(W, H)`
    generations: 28,800 at 800 x 180, which is 48 minutes at 10 per second.
- Those count as alive and the world keeps going, which is also what they look like.

**A second detector, over the visible tiles only.**
- The same ring, but over the visible tiles.
- If the visible part repeats for the whole delay while something wanders in hidden space, that also counts as settled:
  the user sees nothing new.
- Adding life when it was not strictly needed does no harm.

**What happens then** (a setting):
- **Keep going**, or **Add life** (the default).
- Delay: 10 s to 2 min in 5 s steps (30 s by default), counted only while the world runs.
- Add life drops one methuselah that leaves debris behind: R-pentomino, acorn, B-heptomino, pi-heptomino, rabbits and
  the like. Not diehard, which dies out.
- It gets a random rotation and flip. It lands in the emptiest visible place of a screen that is drawing: a box of the
  pattern's size plus 8 cells, with no live cell in it.

**Starting over.** An edit, a stamp, a layout change or a new rule resets both detectors.

**As built (P4).** The delay is counted in the world's own generations (`settledDelay` x speed), so it only runs while
the world runs. The methuselahs are R-pentomino, acorn, B-heptomino, pi-heptomino and rabbits (`methuselahs()`, a test
checks each one lives). The box is the emptiest of 64 random places in the drawing screens' areas.

### 5.4 Edits

**The operations.**
- Set cells along a stroke, filling the gaps between pointer samples (Bresenham), so a fast drag leaves no holes.
- Stamp a pattern, with one of its 8 symmetries, at a position.
- Clear the world.
- A random soup, in a square or over the whole world, at the density setting.
- Undo and redo.

**When they apply.**
- They are queued to the worker and applied between two generations.
- On a paused world they apply at once, and a snapshot goes out with the same generation and a new edit counter.

**Undo.** Each operation keeps the previous value of every cell it touched (a sparse diff); the last 64 operations are
kept.

### 5.5 Persistence

**Start with:** the last world (default), a random soup, or an empty world.

**The very first world** (a fresh install, nothing saved yet): "Kira Linux" in the burning style, in the middle of the
primary screen (`Config.primaryScreen`). It dissolves into a living soup as soon as the world plays.

**Saving.**
- The world is written to `~/.cache/the-line/rinne/<group>.rle`: the live cells as RLE, plus the generation.
- It is written on pause, at the lock, at shell exit, and every 10 minutes while it runs.

**Loading.** At start, the world is read back. If the layout has changed, the overlapping part is kept, as in 5.1.

**As built (P4).**
- Each world is a file: `linked.rle` for the linked screens, `<screen>.rle` for a screen with a world of its own. Its
  `#C` lines keep the generation and the world's place (`place <x> <y> <cell>`: its top-left in logical px, its cell
  size). Read back into another layout with the same cell size, the cells land where they were on the screens.
- "Nothing saved yet" means no `.rle` in the folder: that is the first world. It lands on the primary screen's world
  (or the first one), scaled so the text spans about half the screen; the other worlds get a soup.
- A world whose cell size changes while the shell runs gets a soup (what was saved no longer fits); with `start`
  "empty", nothing.
- The settings come from QML bindings in no set order, so new worlds are filled one event later, once all are in.
- The last save as the shell ends waits for the worker (a blocking call), so it is on disk before the thread stops.

## 6. Drawing a screen (RinneView)

**One quad.** A QQuickItem draws one screen's rectangle of a world as a single quad: an R8 texture of the cells
(nearest filtering) and a fragment shader. The shader draws each texel as a square cell with its gap and grid lines and
maps the display byte to colours.

**When it draws.**
- Only when the world's generation or edit counter has changed and the view is open.
- It uploads only the rows of the changed tiles (a sub-rectangle upload), then calls `update()` once: one frame and one
  commit to Hyprland per generation.
- No animation ever runs on the wallpaper surface (the perf rules): trails fade in steps, one per generation.

**Colours.**
- Colours are uniforms, so changing them costs nothing.
- Proposal, from the style guide:
  - background `bg`;
  - live cells `muted` grey;
  - cells born this generation in the accent: the accent marks what changes, in small amounts;
  - trails in a few steps, `borderStrong` then `border` then `surface`;
  - a 1 px gap, no grid lines, square cells.
- The look is the owner's call. It is shown live on HDMI-A-1 for a verdict (P2/P3).

**When a view is closed or paused.**
- It keeps its last frame: nothing is drawn and nothing is committed.
- When it opens again, it uploads the current generation once: a jump, with no transition.

**As built (P2, 2026-12-08).**
- `RinneView { screen: "HDMI-A-1"; drawing: <gate> }` finds its part of a world through the `Rinne` singleton
  (`placement`). The item stands for the whole screen: a smaller item (a preview) scales the cells down.
- The texture is an R8 `QRhiTexture`, one byte a cell. A view uploads the bounding rectangle of the tiles it shows that
  changed since its last upload (`changedCells`), then calls `update()` once. A world whose visible tiles did not change
  asks for no frame at all.
- The gap is on each cell's top and left sides, so a cell cut by a seam keeps its size across both screens.
- The trail: a cell that just died has the trail colour; each generation after, it fades by 1 / trail towards the
  background.
- Colours are view properties (`backgroundColor`, `aliveColor`, `bornColor`, `trailColor`, `gridColor`), with `gap`
  (device px) and `grid`; the shell binds them to the theme in P3.
- Checked in the probe: square cells, the exact theme colours (7 colours on screen, no blending), still lifes steady, no
  row shear at an odd width (237 cells).

**The colour modes** (owner, 2026-12-08: black and white by default, the other two offered in the page; in the probe,
key L):

| Mode | Alive | Born | Trail | Grid |
|---|---|---|---|---|
| **Black and white** (default) | #FFFFFF | #FFFFFF | #808080 | #262626 |
| Greys (no accent) | `muted` #9C968C | `text` #ECE8E1 | `borderStrong` #5A544C | `surface` #1B1A18 |
| Accent (owner: the cells in the accent) | the accent | `accentSoft` (the accent, lighter) | the accent, darker (`Qt.darker`, 2.2) | `surface` #1B1A18 |

The background is black in every mode. The view's own defaults are black and white; the shell binds the other modes to
the theme. The grid (off by default) draws every cell's gap, 1 px at least, in the grid colour.

## 7. When it plays

There are two levels: whether a world runs, and whether each screen draws. Computing is cheap (section 9). Drawing is
the cost, because each frame makes Hyprland redraw that screen, so drawing is gated per screen.

**A screen draws when all of these hold:**
- its wallpaper is Rinne;
- it has no real fullscreen window (`TheLine.fullscreen`, mode 2);
- it is on (DPMS);
- the "when it plays" choice allows it:

| Choice | The screen draws while |
|---|---|
| Always | always (subject to the conditions above) |
| **Where the desktop shows** (default) | its workspace has no tiled window and no maximized window. Floating windows don't count. Read from the toplevels' `floating` and `fullscreen` in `lastIpcObject`. |
| Empty workspaces only | its workspace has no window at all (`desktopEmpty`) |
| Only the focused desktop | the focused screen's workspace is empty; then every Rinne screen with an empty workspace draws |

**A world runs when all of these hold:**
- it is playing (SUPER+SHIFT+G, Space in the editor, the launcher, IPC; kept across restarts);
- the session is not locked;
- the battery choice allows it: **Pause** (default, the same as the existing "Still on battery"), **Half speed**, or
  **Keep going**;
- and at least one of these:
  - one of its screens draws (with "Only the focused desktop": the focused screen draws);
  - the editor is open on it;
  - the idle corruption runs.

**As built (P4).**
- Each `RinneWallpaper` decides whether its screen draws. It reads its monitor's active workspace from
  `Quickshell.Hyprland`: the toplevels' `floating` and `fullscreen`, read again on `changefloatingmode` (the shell already
  does it on the other window events). A window not read yet counts as tiled.
- The views tell the `Rinne` singleton whether they draw (`setViewDrawing`). A world runs while it plays and at least one
  view of it draws, so the editor (P5) and the corruption (P8) will only need a view that draws.
- **DPMS is not gated.** The Line never turns screens off (its idle steps are dim, lock, suspend), and a Wayland surface
  that gets no frame callbacks is not drawn by Qt anyway.
- Checked live on the laptop, all three screens Rinne:
  - "Kira Linux" on DP-2 as the first world, burning once played;
  - a spaceship from eDP-1 into DP-2, one leaving HDMI-A-1 back on eDP-1's left edge, a glider through the hidden strip
    back on HDMI-A-1's top;
  - commits per second (`WAYLAND_DEBUG`): HDMI-A-1 at 10, then 0 for the 9 s a tiled terminal covered it, then 10
    again; DP-2 under VS Code only its first frame; eDP-1 at 10 throughout;
  - the world saved by IPC and read back after a restart;
  - the test lock showing the frozen, softened world;
  - Add life on a cleared world after the 10 s delay, on a drawing screen;
  - HDMI-A-1 given a world of its own: a spaceship leaving its right edge came back at its own left edge.

**Covered screens and edits.**
- A covered screen keeps its last frame while its world runs elsewhere, and catches up when it is uncovered.
- An edit on a paused world still draws, one frame per edit.

## 8. Interaction

### 8.1 On the bare desktop

A setting, on by default.

**Input.**
- The wallpaper surface takes pointer input (its mask covers the screen) only while the setting is on.
- Clicks reach it only where there is no window and no tile, since the line's mask is the tiles at rest.

**Mouse actions.**
- **Left drag** draws. A drag that starts on a live cell erases instead.
- **Right button held still for 180 ms** opens the compass (8.3). A quick right click opens it to stay open, and a
  click picks.
- **With a pattern armed**, its ghost follows the pointer:
  - a left click stamps it once;
  - the wheel rotates it;
  - the middle button flips it;
  - a right click drops it.

**No keyboard here.** The Background surface never has the keyboard, and Wayland sends the modifier keys (SHIFT, CTRL)
only to the surface that has it. So nothing on the bare desktop depends on a modifier.

### 8.2 The editor (SUPER+G)

**Where it opens.**
- On every screen of the focused screen's world.
- If the focused screen is not a Rinne screen, it opens on every Rinne screen.
- With no Rinne screen at all, the line says so and nothing opens.

**How it shows.**
- The world is drawn on the line's surface of those screens, opaque over the windows. The line and the tiles stay above
  it.
- One `HyprlandFocusGrab` covers all those surfaces, so a click on any of them keeps the editor open. A click elsewhere,
  Esc or SUPER+G closes it.

**Pause while editing** (a setting, on by default, owner 2026-12-08).
- Opening the editor pauses the world.
- Closing it plays again only if the world was playing when the editor opened and Space was not pressed meanwhile.
- With the setting off, the editor keeps the play state, and drawing into a running world works.

| Key | In the editor |
|---|---|
| Left drag | draw (a drag that starts on a live cell erases) |
| SHIFT + left drag | erase |
| CTRL + left drag | select a rectangle |
| Right held / right click | the compass |
| 1 to 9 | arm a favourite |
| 0 | arm the last stamped pattern again |
| Left click, armed | stamp (it stays armed) |
| R / SHIFT+R | rotate clockwise / anticlockwise |
| F | flip |
| Space | play / pause |
| N or Right | one generation (while paused) |
| + / - | faster / slower |
| X | a random soup in a 32 x 32 square under the pointer |
| T | type a text, arm it as a pattern (Tab switches sign and burning, Enter arms it) |
| C, held 1 s | clear the world (the line fills while it is held, like the kit's HoldButton) |
| CTRL+Z / CTRL+SHIFT+Z | undo / redo |
| CTRL+C | copy the selection as RLE (pastes into Golly, LifeWiki, the forums) |
| Delete, Backspace | clear the selection (one step of the history) |
| CTRL+X | cut the selection (copied as RLE, then cleared) |
| Enter | pick up a copy of the selection (armed: stamp it elsewhere, turn and flip it) |
| M | move the selection (picked up, cleared where it was) |
| X, with a selection | fill the selection with a random soup |
| CTRL+V | arm the clipboard's RLE as a pattern (also saved to "Yours") |
| CTRL+S | save the selection to "Yours" (asks for a name) |
| Esc | drop the armed pattern or the selection; pressed again, leave |

Global keys, in `addon/hypr.lua` through `the_line_bind`:
- `SUPER+G`: "Rinne: open the editor".
- `SUPER+SHIFT+G`: "Rinne: play / pause".

### 8.3 The compass (the pattern picker)

Built only from The Line's own forms: a hairline square, 1 px spokes, a ruler with ticks and the accent marker. No
circle and no rounded corner (style guide, rule 1).

**Level 1: the families.**
- A square of hairlines (1 px, `border`), 192 px wide (through `Theme.u`), centred on the pointer and kept inside the
  screen. At its centre sits a 6 x 6 px square in `borderStrong`.
- Eight families sit at the four corners and the four edge midpoints, in compass order:

| Position | Family |
|---|---|
| North | Spaceships |
| North-east | Guns |
| East | Puffers & rakes |
| South-east | Growth |
| South | Methuselahs |
| South-west | Yours |
| West | Still lifes & eaters |
| North-west | Oscillators & reflectors |

- Each family has:
  - a 1 px spoke from the centre to its point;
  - a small emblem: its typical pattern, drawn in 2 px cells in `muted`;
  - its name in `muted`.
- The pointer's direction picks a family, in 45° sectors beyond a 16 px dead zone. The chosen spoke turns accent and the
  name turns `text`.

**Level 2: the ruler of a family.**
- Pushing past the square's edge in that direction, or resting there for 350 ms, draws a ruler: a horizontal 1 px line
  (`borderStrong`) from the family's point, towards the side of the screen with more room.
- The family's patterns hang under it on ticks, each one a still thumbnail (`PatternImage`) with its name below.
- This is the vocabulary of the workspace ruler and of SUPER+T: the accent marker (14 x 3) stands on the line above
  the current pattern.
- Moving the pointer along the ruler slides the marker, and the ruler scrolls near its ends. The wheel moves one pattern
  at a time.
- Sub-groups are marked where they start, by small `muted` labels on the line: "p2", "p3", ... for oscillators;
  "c/4", "c/2", ... for spaceships.
- In the editor, typing filters the family through a `›` field on the ruler, in the kit's field style.

**Picking.**
- Releasing on a pattern arms it.
- Releasing in the dead zone, or Esc, cancels.

**Motion and cost.**
- The spokes draw out from the centre (`Anim.panel`, quartic ease-out), the ruler draws like the line (`lineDraw`), and
  the patterns hang in after it, as in SUPER+T. With reduced motion, everything appears at once.
- Optional: the pattern under the marker plays its first generations in its thumbnail, a tiny world of its own, only
  while the ruler is shown.
- The compass costs frames only while it is open.

**Verdict.** It is shown live on HDMI-A-1 for the owner's verdict (P5). It was wired at once (the owner asked to finish
P5): its look can change without touching the wiring.

**As built (P5, reworked after the owner's first look, 2026-12-09).**
- `qml/Compass.qml`, drawn by the overlay on the line's surface (over the windows), the screen behind it darkened
  (black at 60 %).
- Every ruler lies outside the square, so the pointer reaches it without crossing the square: east and west run
  outward from their point, the corners outward from theirs (towards their own side; a side with fewer than three
  slots flips), north and south hang above and below the square from a short stem. The line is as long as the
  patterns shown, and carries the family's name over its start ("SPACESHIPS · 4", as the lanes of SUPER+T).
- Choosing: inside the square the direction picks; resting 250 ms or pushing out opens the ruler; outside, resting
  250 ms on another family changes to it; back inside the square starts over. While a ruler is out, the families'
  names and emblems step back (the spokes stay, the chosen one lit).
- Motion: the square opens from its centre, the spokes draw out, the families arrive one after another round the
  compass; a ruler draws from its point (north and south: the stem first), then its patterns hang in one by one; the
  marker and the scrolling slide; colours ease on hover.
- The pointer resting on the last slot shown (or the first) slides the ruler one pattern at a time.
- Held from the bare desktop, the wallpaper keeps the pointer until the release: the overlay takes no input and no
  keyboard grab meanwhile (taking them moved the pointer to the overlay mid-press, and the release was lost).
- `track()` runs after the pointer's bindings have caught up (`Qt.callLater`): read in the change handler itself,
  `family` was still the previous one.
- A family with no pattern says "none yet" (since P6 every family has some under B3/S23; another rule can empty them).
- P6 (2026-12-09), for families of a few hundred patterns: only the slots in view and one on each side are built; the
  ruler's title says which ones show ("1–8 of 193"); the slide speeds up the longer the pointer rests (260, then 130,
  then 60 ms a pattern) and stops while the pointer is off the screen; a sub-group's label also shows over the first
  slot shown; the emblem is the family's first classic (else its first pattern), shrunk to fit its box.
- The wheel slides the ruler one pattern a notch, also while the right button is held on the bare desktop: the press
  keeps the pointer on the wallpaper, which passes the wheel on (`RinneEditor.compassScroll`).

### 8.4 Favourites, launcher, IPC, cheat sheet

**Favourites 1 to 9.** Set in the page (a picker of the catalogue, by family, with search). Defaults (confirmed by
the owner on 2026-12-08):

| Key | Pattern |
|---|---|
| 1 | Glider |
| 2 | Lightweight spaceship |
| 3 | Pulsar |
| 4 | Pentadecathlon |
| 5 | Gosper glider gun |
| 6 | R-pentomino |
| 7 | Acorn |
| 8 | Eater 1 |
| 9 | Block |

**Launcher tools.**
- "Rinne editor" (SUPER+G).
- "Rinne" (a switch showing on/off: play or pause, SUPER+SHIFT+G).
- "Rinne: random soup".
- "Rinne: clear" (undo exists).
- The settings search also finds the Rinne page.

**IPC**, target `rinne`:
- `play`, `pause`, `toggle`, `step`, `clear`, `random`, `editor`;
- `speed(n)`;
- `stamp(pattern, screen, x, y)`: a catalogue id or name, any case ("classics/glider", "Copperhead"), else an RLE text
  (`\n` for a new line); `save()`;
- `figures()`.

**Cheat sheet.** A "Rinne" tab with the editor's keys and the bare desktop's mouse actions.

## 9. Cost budget

These are estimates until P0 measures them.

**The world on this laptop (all three screens linked):**

| | 8 px cells | 4 px cells |
|---|---|---|
| cells | 800 x 180 = 144,000 | 1600 x 360 = 576,000 |
| memory (two cell buffers, three display buffers, halo) | about 0.75 MB | about 3 MB |
| one step, dense soup, fused byte pass (about 1 ns per cell) | about 0.15 ms | about 0.6 ms |
| CPU at 10 generations per second | about 0.15 % of one core | about 0.6 % of one core |
| texture upload per generation (all three screens, at most) | 144 KB | 576 KB |

**A 1440p video wallpaper, for comparison:**
- decoding 30 to 60 frames per second (often in software through Qt's ffmpeg);
- uploading about 5.5 MB per frame (NV12);
- 30 to 60 full-screen redraws per second in Hyprland.

**Targets** (P0 and P3 check them):

| Measure | Target |
|---|---|
| One step, 800 x 180 dense soup | 0.5 ms or less |
| One step, 1600 x 360 dense soup | 2 ms or less |
| Shell CPU above idle, Rinne at 10 generations per second | 1 % of one core or less |
| Frames committed by a wallpaper surface | exactly the generations per second, never more; 0 while paused or covered |
| Extra frames on the line's surface | none |
| Shell RSS growth | 10 MB or less |
| A settled world with Add life off | 0 frames, close to 0 CPU (tiles) |

**How they are measured:**
- `WAYLAND_DEBUG=client` commit counts per layer surface (the method from the earlier perf work);
- `/proc/<qs pid>/stat` for CPU;
- the dashboard's own figures (12.2);
- `intel_gpu_top` or `nvidia-smi` on the host, for the GPU that drives the screen.

**Measured in P0** (2026-12-08, this laptop, Release build, `bench/`):

| World | Case | Tiles | Median | p95 | ns per cell |
|---|---|---|---|---|---|
| 800 x 180 | fresh 30 % soup | on | 0.299 ms | 0.397 ms | 2.07 |
| 800 x 180 | soup 3000 generations later | on | 0.220 ms | 0.226 ms | 1.53 |
| 800 x 180 | settled (blocks everywhere) | on | **0.002 ms** | 0.002 ms | 0.01 |
| 800 x 180 | settled | off | 0.162 ms | 0.170 ms | 1.12 |
| 1600 x 360 | fresh 30 % soup | on | 1.206 ms | 1.608 ms | 2.09 |
| 1600 x 360 | soup 3000 generations later | on | 0.933 ms | 0.962 ms | 1.62 |
| 1600 x 360 | settled | on | **0.006 ms** | 0.006 ms | 0.01 |

- Both step targets are met with bytes, so the cells stay one byte each (no bit-packing).
- A live soup keeps almost every tile busy, so tiles only pay off once parts of the world settle. There they bring a
  step down to almost nothing.
- The probe window (`rinne-probe`, 60 s on HDMI-A-1, 1894 x 1002 px, 237 x 126 cells of 8 px, `QSG_RENDER_LOOP=basic`)
  gave:
  - 9.99 generations and 9.99 frames per second: one frame per generation, never more;
  - 0.39 ms to sync and render a frame;
  - a step of 0.22 ms, so about 7 ns per cell at 10 Hz (a mostly idle CPU at low clock with cold caches, against
    1.5 to 2 ns in the back-to-back bench);
  - 1.70 % of one core for the whole process.
- That 1.70 % is an upper bound. The probe makes a new texture every generation and Qt widens its grey image to 4
  bytes a cell; the real view (P2) keeps one R8 texture and uploads only the changed tiles. It is measured again in P2
  and P3.

**Measured in P3** (2026-12-08, the branch's shell, Rinne on HDMI-A-1 alone, 1920 x 1080, cells of 8 px, 10
generations a second, a fresh soup; the other two screens on pictures, music playing):

| | Shell CPU (one core) |
|---|---|
| without Rinne | 0.87 % |
| with Rinne on HDMI-A-1 | **2.37 %**, so about 1.5 % above idle (the target was 1 %) |
| the add-on removed live | 0.93 % (its worlds stop) |

- HDMI-A-1's wallpaper surface committed 10.03 frames a second (`WAYLAND_DEBUG=client`), the other wallpapers none.
- The shell's memory stayed at 289 MB over a minute of Rinne (its growth from before Rinne was not measured).
- The 1 % target is missed by about half a percent, as the probe foretold (about 1 ms of CPU per frame, mostly swap and
  driver). The owner decides: keep 10 generations a second, take 6 (about 0.9 %), or look for a cheaper frame.

**Measured in P2** (2026-12-08, the module's own view in `rinne-probe`, 60 s on HDMI-A-1, 1894 x 1002 px, cells of
8 px, OpenGL on the Intel iGPU through Mesa, the shell's GPU too):

| Case | Generations/s | Frames/s | Sync + render of a frame | Process CPU |
|---|---|---|---|---|
| P0 probe (a new RGBA texture each generation) | 9.99 | 9.99 | 0.39 ms | 1.70 % |
| the real view, a living soup | 10.02 | 10.00 | **0.118 ms** | 1.35 % |
| the real view, an empty world (ticking, nothing to draw) | 10.02 | 0 | | 0.20 % |

- One frame per generation, never more; none when nothing shown changed.
- Drawing costs about 1 % of a core for 10 frames a second, so about 1 ms of CPU per frame. Only 0.12 ms of it is Qt's
  sync and render: the rest is the buffer swap and the driver. That floor is paid by any surface that redraws, so a video
  wallpaper at 30 frames a second pays it three times over before decoding anything.
- So the shell target (1 % above idle) is tight at 10 generations a second on one drawing screen; three drawing screens
  would be about three times that. P3 and P4 measure it inside the shell, where the gates keep covered screens at 0.
- Without an alpha channel this GPU gives Qt a 16-bit (565) surface. The probe asks for one, as the shell's surfaces
  have, so the colours it shows are exact.

**Costs that cannot be removed:**
- Qt Quick damages the whole surface on each frame, so Hyprland redraws the whole screen at each generation. That is
  the same cost per frame as a video, but 10 frames per second instead of 30 to 60.
- A transparent blurred window (the terminal's glass) over a running Rinne screen makes Hyprland recompute its blur at
  each generation: the blur cache holds only while the background stays still. This is one more reason for "where the
  desktop shows" by default. P0 and P3 measure it.

## 10. The pattern catalogue

### Sources and their terms

Checked on 2026-12-07, the Lexicon corrected on 2026-12-08.

| Source | Terms | How it is used |
|---|---|---|
| The classics (glider, blinker, block, the small spaceships, ...) | Mathematical facts, written here by hand. | Bundled. |
| **Kira patterns** ("Kira Linux", "The Line", the real line) | Ours, GPL-3.0-or-later like the code. | Built from the Kira font when the catalogue loads (no files). |
| **The Life Lexicon**, Release 29, 2018 July 2 (compiled 1997 to 2006 by Stephen A. Silver, updated in 2016-18 by Dave Greene and David Bell; the copy Golly 3.3 ships, `Help/Lexicon/lex.htm`) | "This lexicon is copyright (C) Stephen Silver, 1997-2018. It may be freely copied, modified and distributed under the terms of the Creative Commons Attribution-ShareAlike 3.0 Unported licence (CC BY-SA 3.0), as long as due credit is given." (Debian's `debian/copyright` for golly still quotes an older, looser sentence: the page itself wins.) Each entry has a name, a description that says what it is (p2, c/4, ...) and an ASCII picture. | **The main source.** `tools/import-patterns.py` turns it into RLE files in `addon/patterns/lexicon/`, which keeps CC BY-SA 3.0: its own LICENSE file, the credit in the README and in each file's `#C` lines. CC BY-SA 3.0 cannot become GPL, so those files never mix into the code; the program only reads them. |
| **Golly's `Patterns/Life`** (Golly is GPL-2.0-or-later). Folders: Breeders, Guns, Methuselahs, Miscellaneous, Oscillators, Puffers, Rakes, Signal-Circuitry, Spaceships, Still-Lifes, Syntheses, Bounded-Grids; about 90 files in the eight main ones. | No licence is written for the pattern files themselves, only thanks to their authors "who allowed us to distribute" them. | Only after the owner checks (or asks the Golly team). |
| **LifeWiki's pattern collection** (2,200+ RLE files, according to a third-party package) | Unknown: conwaylife.com refused automated reading. | Not bundled. If its terms allow, a later "Get LifeWiki's patterns" button downloads it into the user's own folder, so nothing is redistributed. |

### Families and sort order

| Family | Sorted by |
|---|---|
| Spaceships | speed (c/2, c/3, c/4, c/5, c/7, slower), then size |
| Guns | period |
| Puffers & rakes | speed, then period |
| Growth (breeders, spacefillers, infinite growth, sawtooths) | size |
| Methuselahs | lifespan |
| Yours | the Kira patterns first, under a "Kira" label; then your files, newest first |
| Still lifes & eaters | eaters first (the useful ones), then population |
| Oscillators & reflectors | period, then population |

### Filters and your own patterns

- Only the patterns of the current rule are listed.
- A pattern bigger than the world is shown dimmed, with its size.
- "Yours" is `~/.local/share/the-line/rinne/yours/`. Any `.rle` or plaintext `.cells` file works there, so files
  from Golly and LifeWiki work too. CTRL+S and CTRL+V in the editor save there.

### As built (P6, 2026-12-09)

**The import.** `tools/import-patterns.py <Golly's Help/Lexicon> [addon/patterns/lexicon]`, run by hand, its output
committed. The Lexicon came from Golly 4.3's source tarball (conwaylife.com answers scripts with 403); its pages are
`lex_a.htm` to `lex_z.htm` and `lex_1.htm`. Of 1380 entries, 685 have a picture; 347 are kept:

| Family | Kept | | Family | Kept |
|---|---|---|---|---|
| Spaceships | 40 | | Methuselahs | 13 |
| Guns | 25 | | Still lifes & eaters | 66 |
| Puffers & rakes | 11 | | Oscillators & reflectors | 188 |
| Growth | 4 | | | |

- **Family.** From the tag ("p2", "c/4 orthogonally, p4", "stabilizes at time 148"), the name and the first sentence
  only: later sentences talk about other patterns ("See converter", "a glider synthesis was found"), and read whole
  they sent Gosper's gun to growth and dropped the copperhead. Entries about agar, wicks, fuses, conduits, converters,
  reactions, syntheses or predecessors, and pictures with marks of their own, are left out (291 have no family).
- **Checked by simulation** before it is written: a still life or oscillator comes back at exactly its period, a
  spaceship comes back moved, a gun, puffer or growth pattern grows, a methuselah lives. 20 fail and are left out: the
  bumpers and bouncers (their picture holds the glider they reflect), the fuses, PPS, slide and switchable guns.
  Longer checks (a period over 600, more than 3000 cells) are trusted: 4 guns (p184 to p690).
- **Once.** An entry that is a classic, or an earlier entry, in any phase, turned or mirrored, is left out (24: the
  classics). The test `noPatternTwice` checks the whole catalogue.
- Each file: `#N` the name, `#C` the first sentence (cut at a word past 200 characters), `#C` the credit; `index.json`
  holds the family, group, speed, period, lifespan and the check; `LICENSE` the CC BY-SA 3.0 notice.

**The catalogue.** Sorted as the table above says, an unknown speed, period or lifespan last; the speed comes from
the group ("c/4", "2c/5", "(2,1)c/6") and the period from the check or the group ("p30") when the index has none.
Methuselahs go from the shortest life (diehard, 130) to the longest (rabbits, 17,331; the ark, 736,692).
- **Rule.** `Catalogue.rule` follows `Rinne.rule`. A file that states no rule is B3/S23; "23/3" is read as B3/S23; a
  rule that is not life-like matches no world. The Kira patterns go with any rule. `pattern()` finds any pattern,
  whatever its rule.
- **Too big.** The compass dims a pattern that fits the world (`Rinne.worldSize(screen)`) neither way round, and shows
  its size. Nothing in the catalogue is over 100 x 240 cells, so at 8 px cells nothing dims.
- **Yours** lists `.rle` and `.cells` files, newest first, after the Kira patterns.

### The Kira patterns

- One small pixel font of our own (A to Z, 0 to 9, a few signs), in `src/Font.cpp`.
- **Sign**: each font pixel is a 2x2 block, and blocks sit on a 4-cell pitch (2 empty cells between them). A dead cell
  then touches at most one block, so it never has 3 neighbours, and every block keeps its own 3: the text is a still
  life by construction, whatever the letters. (A 3-cell pitch fails: an L of three blocks gives a birth in its corner.)
  At 8 px cells, "Kira Linux" is about 240 x 28 cells, 1920 px wide.
- **Burning**: each font pixel is one cell. The letters burst into life at the first generation.
- Entries: "Kira Linux" and "The Line", each as a sign and burning; "The real line" (`Pattern::line(n)`), 1 cell
  thick, its length chosen among the lengths that unfold symmetrically and live long (a bench mode lists them; the
  owner picks among 2 or 3, live).
- `rinne-bench lines` (2026-12-08), lengths 2 to 80, in an empty world. Every line stays mirror-symmetric (Life keeps
  symmetry). Candidates:

  | Length | What it does | Settles after about | Peak cells | Left at the end |
  |---|---|---|---|---|
  | 10 | becomes a pentadecathlon at once | 2 generations | 40 | 18, blinking for ever (p15) |
  | 33 | a long show | 580 generations | 656 | 272 |
  | 72 | the longest up to 80 | 2,255 generations | 1,304 | 668 |
  | 75 and 78 | long-lived | about 1,516 generations | 1,560 and 1,286 | 332 and 364 |

  Lines as wide as a screen (240 to 320 cells at 8 px) are not measured yet.
- The text tool (T) and the very first world use the same font.

## 11. Settings

### 11.1 The Add-ons section (new, in the spine)

**The list.**
- Every known add-on, from a catalogue in The Line (`settings/addons.json`): Rinne, Kagemusha, Kokuin.
- For each: its name, one line about it, installed or not, and its version.

**Install and Remove** (Kira):
- Through `the-line-settings-helper addon install|remove <id>`, under the existing polkit action.
- The helper maps the id to packages from a fixed list inside the helper, never from a name given by the caller:

| Id | Packages |
|---|---|
| rinne | `kira-the-line-rinne` |
| kagemusha | `kira-kagemusha` |
| kokuin | `kira-kokuin`, `kira-kokuin-cli` |

- It runs `flux install -y` or `flux remove`, and the page shows flux's output lines.
- On other distributions (no flux), the buttons are replaced by the package name and the repo link.

**Clicking an installed add-on.**
- Rinne and Kagemusha open their page: a hidden section, not in the spine, found by the settings search and by the
  launcher's settings search.
- Kokuin opens its app (`kokuin.desktop`).

**Kagemusha moves here.**
- The "Decoy screen" group of Displays and `Kage.qml` become the Kagemusha page.
- `kira-kagemusha` leaves the hard dependencies of `kira-the-line`. Installed machines keep it; new ones install it
  from this page.

### 11.2 The Rinne page

| Group | Rows |
|---|---|
| Wallpaper | on which screens (every screen, or a list of checkboxes); playing; speed (1 to 30 generations per second) |
| When it plays | the four choices of section 7; on battery (Pause, Half speed, Keep going); when it settles (Keep going, Add life) and its delay (10 s to 2 min, 5 s steps) |
| World | cell size (4 to 32 px, the whole-device-pixel sizes marked); rule (the list, or B.../S... by hand); start with (last world, random soup, empty); random density |
| Screens | the link map: the screens drawn as hairline rectangles at their layout positions (as in Displays), the shared world's box around them, the hidden space shaded `surface`; click a screen to give it a world of its own |
| Look | gap, trail length, colours (after the owner's verdict on the look) |
| Drawing | draw on the bare desktop; favourites 1 to 9 |
| Extras | notification gliders; idle corruption |
| Patterns | open my patterns folder; how many patterns there are, by family |

### 11.2b As built (P7, 2026-12-09)

**In the-line (branch `rinne`).**
- `SettingsSections` (shared with the launcher) has "Add-ons" on the spine, and `hidden` sections: Kagemusha's, and one
  per add-on whose manifest has `settings` (`addon:<id>`). A hidden section hangs from its parent's tick; its title
  carries "16 · Add-ons"; Esc goes back to its row on the Add-ons page. Both searches (the app's, the launcher's) find it.
- `settings/services/AddonStore.qml`: the known add-ons (Rinne, Kagemusha, Kokuin, with their packages and repos),
  installed or not (`flux list`, the commands `kage` / `kokuin`, or a manifest), the version (flux's, or "your copy" for
  an add-on in the user's folder), and installing or removing through `pkexec the-line-settings-helper addon
  install|remove <id>`: flux's last line shows on the page while it works. Removing an add-on the shell runs sends
  `addonUnload` first; after either, `addonRefresh`.
- The helper maps the id to packages itself (`rinne` kira-the-line-rinne, `kagemusha` kira-kagemusha, `kokuin`
  kira-kokuin then kira-kokuin-cli), refuses anything else before touching flux, and says so when there is no flux.
  The polkit message names add-ons.
- `AddonEntry.qml`: a row per add-on: installed or not, its version; Open (its page, or Kokuin's app through its
  desktop entry), Install, Remove (asked twice). Enter does the first, Delete removes. Without flux: the packages and
  the repo's link.
- Kagemusha's page: the decoy's size (moved from Displays) and the screen it shows on (it used the screen picked in
  Displays); its errors show on its page (`Kage.error`).
- `Addons.type(id, name)` loads any type of an add-on's module (the hooks use it); `settingsOf(id)` makes the settings
  object once in the settings app, with `shell`; `shell.showWallpaper(id, screen, on)` puts an add-on's wallpaper on a
  screen or gives the screen back its picture (`Accent.setWallpaper`, so `wallpaperPrevious` is kept).
- `SettingRow` loads a row of kind `addon` from the add-on's module; `SectionPage` keeps in view what opens under a
  tall row's cursor (`cursorH`).

**In the add-on.** `RinneSettings` (the manifest's `settings.object`): every value forwarded to RinneConfig (so the
defaults live in one place and the shell, which watches the file, follows at once), and the rows of 11.2 with these
changes:
- Wallpaper: "On which screens" is `RinneScreens` (every screen, then each one; off gives back its picture).
- World: the cell size is a row of stops (4, 5, 6, 8, 10, 12, 16, 20, 24, 32 px; a new size starts the world again,
  so no slider sweeping through them); the rule is five named rules (Life, HighLife, Day & Night, Morley, 2x2) plus
  "Any rule" typed by hand (checked as B.../S...).
- Screens: `RinneWorlds`, the link map (the shared world's box shaded `surface2`, as the page itself is `surface`).
- Drawing: `RinneFavourites`, keys 1 to 9; Enter opens a field under the key that finds patterns by name.
- Patterns: "Your patterns" opens the folder (made if missing), "In the compass" counts them by family.
- Extras: "Notification gliders" and "Idle corruption" (P8), both on by default. The whole-device-pixel marks on the
  cell size are not drawn (every size is whole at scale 1 on this laptop).

**Checked live** (the branch's settings app on HDMI-A-1's empty workspace, `QML_IMPORT_PATH` on this build): the
Add-ons page with the three add-ons in their real state, the Rinne page and its values, the link map, the favourites
picker (key 1 set to Copperhead and back; the config file it made was removed after, as it did not exist before),
Esc back to the Add-ons row, the search finding Rinne, the Kagemusha page, "On which screens" turning eDP-1 on and off
(its own picture kept in `wallpaperPrevious` and given back; `config.json` restored from a backup after). **Not
checked:** Install and Remove (they install packages for real, and `kira-the-line-rinne` does not exist before P9),
Open on Kokuin, the link map's clicks.

**Left for the merge (P9).** `kira-kagemusha` leaves `kira-the-line`'s hard dependencies when the branch is merged
(the page that installs it lives on the branch).

### 11.3 The wallpaper pickers

- A third lane, "Living", in SUPER+T, and a tile in Settings > Appearance > Wallpaper, both showing the add-on's
  thumbnail.
- In SUPER+T, the full-screen preview shows the live world.
- Picking it keeps the screen's previous picture in `wallpaperPrevious`; that picture is what shows if the add-on is
  removed.
- "Accent from the wallpaper" with an add-on's wallpaper on the primary screen gives Kira violet (owner, 2026-12-08):
  matugen has no picture to read.

## 12. Extras

### 12.1 The lock

Automatic whenever at least one screen is a Rinne screen.
- Today the lock shows each screen's wallpaper as a still, softened and dimmed; for a Rinne screen that still is the
  world as it stopped (`RinneWallpaper { still: true }`: one upload, nothing runs).
- The world pauses while locked.
- Built in P3 (`LockBackdrop.qml`): the still form, hidden, is the source of the same blur and dim as a picture. Checked
  in a test window with the same `MultiEffect`; not on the real lock, whose test (`lockTest`) starts a real PAM
  conversation.

### 12.2 Figures on the dashboard (SUPER+P)

- A small Rinne block: generation, population, generations per second (actual), step time (average ms), frames per
  second of the wallpaper surfaces.
- Read on `Time`'s tick (one frame shared, as the perf rules ask), and only while the dashboard is open.

### 12.3 Notification gliders

A toggle, on by default.
- When a toast shows on a Rinne screen (the new `Notifs.shown(screen)`), a glider enters under the line, on the toast's
  side, heading down into the screen.
- It is one stamp, drawn by the next generation.
- No toast (do not disturb), no glider.

### 12.4 The idle corruption

A toggle, on by default.

**When.**
- During the **45 s before the idle dim** (`idleDim`). If the dim is off, before the lock instead. If both are off,
  never.
- An `IdleMonitor` (Quickshell.Wayland, `respectInhibitors`) with a timeout of `idleDim * 60 - 45` s. A video player
  or Keep awake prevents it, exactly as they prevent the dim.

**Why 45 s.**
- 30 s squeezes the build-up into a few seconds of visible blocks, which reads as a flash rather than a slow corruption.
- 60 s starts while someone may still be reading a long page without touching anything, which is the annoying case.
- With 45 s, the first 15 s show only a few small strips (a hint) and the last 15 s fill quickly.
- The owner judges it live, and the constant moves if needed.

**Look.**
- Blocks of the world break through the windows: grid-aligned rectangles, wide and short (4 to 48 cells by 1 to 6),
  with hard edges and no fade (style guide).
- A few blocks show the world shifted by some cells, like a tear.
- Their number grows as `(t / 45)^3`, up to about 70 % of the screen at the dim. The world runs at full speed under
  them.

**How it is drawn.**
- On the line's surface (the overlay hook) of every Rinne screen, under the tiles.
- The input mask does not change: the pointer and the keys still reach the windows, and that input is what ends it.
- One RinneView per screen, with a coverage mask texture at cell resolution: one byte per cell (hidden, shown, or shown
  with an offset), uploaded when a block appears.

**How it ends.**
- When the dim is reached, the picture freezes: no frames while dimmed.
- On any input, `IdleMonitor` reports activity, and the blocks go away in reverse order in 250 ms (`Anim.d`; instant
  with reduced motion).
- The lock covers it, and it stops.
- A screen with a fullscreen window gets no corruption (the line's surface is unmapped there).

### 12.5 As built (P8, 2026-12-09)

**Figures** (`RinneFigures`, the manifest's `dashboard`; the-line's `PerformancePanel` loads each add-on's under the
machine's). Per world: its screens (and "resting" when no screen draws it), the generation, the live cells, the
generations a second really made, the last step's time, and each screen's frames a second. `Rinne.figures()` measures
from one call to the next; `RinneView` counts its frames (`frameDrawn`, called while the GUI thread waits for the scene
graph). Read on `Time.tick`, only while the dashboard is open. Seen live: generation 76,541, 1,133 cells, 9.9 gen/s,
0.11 ms a step, 10 frames/s on HDMI-A-1.

**Notification gliders.** The clock tile of each screen where a toast grows sends `toastShown(screen)` on the shell
interface (every new toast, not only the first). RinneShell stamps the classic glider 2 px under the line at the
screen's middle (up to 80 px to either side), heading down-left or down-right at random, only into a world that plays.
Seen live: it came out under the toast's edge and hit the debris next to it.

**The idle corruption.**
- `RinneView.masked` and the shader's mask: one byte per cell of the screen, 0 nothing (fully transparent, blending on
  for that view only), 1 the cell, 2 .. 9 the cell some cells away (eight fixed tears, mostly sideways). Every other
  view gets a 1 x 1 mask of 1: no cost, the same pixels. A masked view whose mask does not fit its cells shows none of
  them. The mask lives on the CPU side (`setBlock`, `clearMask`) and goes up by rectangles.
- RinneShell: an `IdleMonitor` (`respectInhibitors`) with `idleDim * 60 - 45` s (or `idleLock`, without a dim; off when
  neither comes, or at 45 s or less) starts it (`RinneEditor.corruptStart`); its end of idleness stops it with the
  unwinding; 45 s in, the dim: the picture freezes (`corruptFrozen`); the lock ends it at once.
- RinneOverlay, on each Rinne screen, under everything else: every 100 ms, blocks of 4 to 48 by 1 to 6 cells (one in
  ten a tear) until the cells really covered reach 0.7 x (t / 45)^3 of the screen (a byte per cell counts them, at most
  60 blocks a tick); input: the blocks go, the last first, all in 250 ms (at once with reduced motion, or when the lock
  or the editor comes). Its input mask does not change.
- IPC `idleTest`: the corruption now, as if the dim came in 45 s: once still for a second, a movement ends it, and it
  ends by itself 5 s after the freeze.
- Checked live over a terminal on HDMI-A-1: a few strips at 20 s, more at 35 s, most of the screen at 43 s, gone after.
  The look (black blocks on a dark terminal read faintly) and the timing wait for the owner.

**Bugs met on the way.** The overlay was visible only when its corruption view was, and an item's `visible` reads
false while its parent is hidden: neither ever showed (now the block count decides). A first test window went to
workspace 9, which was DP-2's hidden one after a reboot (HDMI-A-1 showed 7).

**Not checked:** the real idle path (an `IdleMonitor` timeout before the hypridle dim: only the test path ran), the
freeze at the dim, the lock ending it, reduced motion, tears seen up close, a toast on a screen with its own world.

## 13. Configuration

**In The Line's `config.json`** (the wallpaper choice stays where it is today):
- `wallpaper` and `wallpapers`: the value `addon:rinne`;
- `wallpaperPrevious`: `{ screen: picture }`.

**In `~/.config/the-line/addons/rinne.json`**, the add-on's own file (it stays after a removal, harmlessly):

| Key | Default | Values |
|---|---|---|
| `playing` | `true` | |
| `speed` | `10` | 1 to 30 generations per second |
| `cell` | `8` | 4 to 32 logical px |
| `gap` | `1` | 0 to 2 px |
| `grid` | `false` | the gaps drawn in the grid's colour |
| `colors` | `"mono"` | `mono` (black and white), `greys`, `accent` |
| `trail` | `0` | 0 to 15 generations |
| `rule` | `"B3/S23"` | `B.../S...` |
| `start` | `"last"` | `last`, `random`, `empty` |
| `density` | `0.3` | random soup |
| `when` | `"visible"` | `always`, `visible`, `empty`, `focused` |
| `battery` | `"pause"` | `pause`, `slow`, `keep` |
| `settled` | `"add"` | `add`, `keep` |
| `settledDelay` | `30` | 10 to 120 s, step 5 |
| `ownWorld` | `[]` | names of screens with a world of their own |
| `desktopDraw` | `true` | |
| `editPause` | `true` | the editor pauses the world while it is open |
| `favourites` | see 8.4 | nine pattern ids |
| `notifGliders` | `true` | |
| `corruption` | `true` | |

## 14. Packaging

**New recipe `kira-the-line-rinne`** (flux-recipes, branch `kira-only`), rolling like `kira-the-line-core`:
- build: `gcc g++ libc-dev cmake ninja pkgconf qt6-qtbase-dev qt6-qtdeclarative-dev qt6-qtshadertools-dev`;
- runtime: `kira-the-line qt6-qtbase qt6-qtdeclarative`.

**`kira-the-line`:**
- `kira-the-line-rinne` and `kira-kagemusha` go to `optional`, and `kira-kagemusha` leaves `runtime`.
- Rolling recipes: installed machines pick this up at their next upgrade, and nothing is removed from them.

**The repo is private for now.** Like kagemusha, `kira-the-line-rinne` can only be built by others (and installed
from the Add-ons page) once `shinigami-os/the-line-rinne` is public.

**Other distributions.** The-line's `install.sh` mentions the add-ons; the add-on installs with
`cmake --install build --prefix /usr`.

**Docs.**
- The-line README: a short Add-ons part.
- Notes: `desktops/the-line.md` and a new `desktops/rinne.md`.
- kira-docs: proposed to the owner when the user-facing part lands.

## 15. Phases

Each phase ends with its tests and a check by the owner. Commits follow the usual rules (`<type>[scope]: <desc>`, no
attribution). Every commit of this repo is pushed. The-line's hook commits (P3) go on the branch `rinne`, pushed
(owner, 2026-12-08).

| Phase | Work | The owner checks |
|---|---|---|
| **P0** numbers (on main; the bench stays as a tool). **Done 2026-12-08.** | A benchmark binary: step times at 800 x 180 and 1600 x 360, dense soup and settled world, tiles on and off. A standalone Qt Quick window (not the shell) with a first RinneView at 10 generations per second: frames, upload time. If a target is missed, bit-packed cells (64 per word) replace bytes. | the numbers against section 9 |
| **P1** engine. **Done 2026-12-08.** | World, rules, topology, hidden space, tiles, hashes and both settle detectors, edit ops, undo, the pattern reader and writer, the Kira font, the runner on its worker thread, persistence. ctest: 43 test functions, clean under ASan and UBSan. | nothing visible yet |
| **P2** drawing. **Done 2026-12-08.** | RinneView, the shader, the QML module (`TheLine.Rinne` with the `Rinne` singleton), the dev bridge (`the-line-ui/TheLine/Rinne`). The probe shows the real view, with three looks to compare. ctest: 49 test functions. | the look of the cells, in the probe (`build/rinne-probe`, key L) |
| **P3** shell hooks. **Done 2026-12-08** (the-line branch `rinne`). | In the-line: `Addons.qml` (discovery, the `shell` interface, shell objects, `hypr/addons.lua`), the wallpaper kind `addon:<id>` and its previous picture, the lock still, Kira violet as the accent, the "Living" lane in both pickers and the live preview, the clock tile's readout, IPC `addonRefresh` / `addonUnload`, the launcher's add-on tools. In the add-on: `RinneConfig`, `RinneShell` (play / pause, its key, IPC `rinne`, tools) and `RinneWallpaper`, in the module `TheLine.Rinne.Addon`. The overlay, cheat sheet, settings and dashboard hooks come with their first users (P5, P7, P8). | Checked live on HDMI-A-1: the shell without the add-on is unchanged; with it, Rinne runs there alone (picked in SUPER+T, its live preview first); removing the user-folder link and refreshing falls back to the picture, and the worlds stop; putting it back brings Rinne back. |
| **P4** worlds and gates. **Done 2026-12-08.** | Linked worlds over all three screens, the per-screen gates ("when it plays"), own worlds, battery (P3), saving and restoring the world in place, the first world, settled detection and Add life; DPMS needs no gate (7). ctest: 59 test functions. | Checked live (section 7, "As built"): the crossings, covered screens at 0 commits, the lock, Add life, the first world. |
| **P5** interaction. **Done 2026-12-09.** | Bare-desktop drawing, the editor and its keys, undo, clipboard RLE, the compass and the ruler. Also: the catalogue's first source (24 hand-written classics, each checked by a test: period, speed, growth, death), the Kira patterns and "Yours" (`~/.local/share/the-line/rinne/yours`), pattern thumbnails, the overlay hook with one focus grab over the editor's screens, and The Line's desktop focus fix (main). ctest: 6 suites. | the compass's form and motion, live (waiting) |
| **P6** catalogue. **Done 2026-12-09.** | Lexicon import and the classics (Golly's folders after the licence check), "Yours", favourites. As built: section 10. The favourites' picker is the Rinne page's (P7). ctest: 6 suites, 381 catalogue checks (every pattern of every source run against its index). | the families and their order (waiting) |
| **P7** settings. **Done 2026-12-09** (the-line branch `rinne`). | The Add-ons section (catalogue, the helper verb, install and remove, Kokuin opening its app, the Kagemusha page moved from Displays) and the Rinne page, both found by search. As built: 11.2b. | the pages: liked (2026-12-09) |
| **P8** extras. **Done 2026-12-09.** | Dashboard figures, notification gliders, the idle corruption. As built: 12.5. | the corruption's timing and look, live (waiting; `ipc call rinne idleTest`) |
| **P9** release | The `kira-the-line-rinne` recipe, `kira-the-line`'s dependencies, READMEs, notes, the kira-docs proposal. | the user's checklist (repo creation, push, release) |

## 16. Tests

### Engine (ctest; ASan and UBSan in a debug build)

**Classic patterns.**
- A blinker has period 2 and a block never changes.
- A glider moves by (1, 1) every 4 generations; a lightweight spaceship by (2, 0) every 4.
- Seeds B2/S: no cell survives a generation.

**Topology.**
- The three crossings of 5.1, on this laptop's layout.
- A cell size that cuts a seam (12).
- A screen with its own world.
- Cells in the hidden strip evolve.

**Correctness and settling.**
- Tiles on and off give identical worlds after 1000 generations of random soups.
- Settled detection:
  - a world of blinkers is found with period 2, and a pentadecathlon world with period 15;
  - a period over 1024 is never reported;
  - a lone glider on the torus is not reported;
  - an edit resets it;
  - a forced hash collision is caught by the confirmation.

**Patterns, edits, layout.**
- Patterns:
  - RLE read and write round-trip;
  - the 8 symmetries;
  - random bytes never crash the reader and are refused;
  - every pattern tagged still really is still (one step changes nothing);
  - every sign text, and every pair of glyphs side by side, is unchanged after one step; a burning text changes;
  - an unknown character in a text is skipped.
- Undo and redo restore exactly.
- A layout change keeps the overlapping cells.

### In the shell (by hand, on the laptop, HDMI-A-1 first)

- Without the add-on: the pickers, the lock and the intro behave as today, and `scripts/lint.sh` passes.
- With it: the wallpaper, both pickers and the preview, the lock still, the editor and the compass.
- Gates:
  - a tiled window on a screen stops that surface's commits (`WAYLAND_DEBUG`);
  - fullscreen;
  - DPMS off.
- Live removal and reinstall.
- Battery: there is no real discharge at the desk, so the gate is tested by toggling the battery choice and checked once
  unplugged by the owner.

### Performance

The targets of section 9, before and after each phase from P2 on.

## 17. Risks

| Risk | Plan |
|---|---|
| With the basic render loop every surface renders on the GUI thread. If Hyprland stops sending frame callbacks to a covered Background surface that still asks to draw, Qt can wait on it. | The gates close covered views, so no frame is asked for by default. "Always" is measured in P3. |
| Blur recomputed at each generation under transparent windows | Measured in P0 and P3; the default gate avoids it for tiled windows. |
| A crash in the plugin takes the shell down | Tests with sanitizers, bounds-checked ops, the random-input pass on the reader. |
| `Qt.createComponent(uri, type)` with a missing module | Checked in P3: an Error state with a clear message ("No module named ..."), logged once; the add-on counts as absent. |
| Hyprland's Lua may have no `io.popen` | Not needed: way (b) of 4.2 is built. |
| A shell reload makes the new hook objects before it destroys the old ones | Found in P3: the old `RinneShell`'s clean-up stopped the new one's worlds. Now the worlds stop only when the last object holding them (`Rinne.hold`) is gone, and the bindings restore nothing. |
| The plugin must match the Qt the shell runs (as Core does). The cell texture uses QRhi, Qt GUI's semi-public API (five functions, versioned `Qt_6_PRIVATE_API`, so a newer Qt still loads the plugin), which promises no compatibility across minor releases. | The rolling recipe rebuilds; a Qt upgrade needs a rebuild, which `flux upgrade` does. |
| Pointer input on a Background surface | Checked: Hyprland gives it the pointer. Since The Line's focus fix (2026-12-09) the wallpaper also takes the keyboard on demand: the pointer over the bare desktop (or a click there) gives it the keyboard, a window under the pointer takes it back. |
| `flux remove kira-kokuin` while `kira-desktop-apps` lists it | Check what flux does before offering Remove for Kokuin. |
| The kagemusha and the-line-rinne repos are private | Installing them from the page fails for everyone else until they are public. |
| Mixed fractional scales give uneven cell widths | The page suggests the sizes that land on whole device pixels. |
| The owner runs the shell from the the-line checkout | Every hook edit reloads the live shell on all screens. A new singleton needs a restart. Before deleting a QML file, remove its last use first. |

## 18. Not verified while planning

- Every performance number of section 9: they are estimates until P0.
- Whether Hyprland stops frame callbacks for covered layer surfaces.
- Whether Hyprland's Lua has `io.popen` (no longer needed).
- The terms of Golly's and LifeWiki's pattern files.
- `IdleMonitor`'s exact properties in Quickshell 0.3.2: the type is in the binary, its API was not read.
- Behaviour on a real battery discharge.

## 19. Ideas not in this plan

Only if the owner wants them later:
- **Conway's birthday.** On 26 December, a glider gun appears in the world (an easter egg, listed in `EASTER_EGGS.md`
  once built).
- **Music.** While the music visualiser runs, bass hits sprinkle a little soup (cava is already running then).
- **Quick settings.** A Rinne play/pause switch among the toggles.
- **Export.** Save the world as an RLE or a PNG from the editor.
