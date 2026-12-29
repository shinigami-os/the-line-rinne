# Rinne

Rinne (輪廻, the cycle of death and rebirth) is an add-on for [The Line](https://github.com/shinigami-os/the-line):
Conway's Game of Life as a living wallpaper. One world runs across linked screens, so a glider leaving one screen enters
the next. You can draw on it, stamp known patterns into it, play or pause it at any time, and go back in time. It is
built to cost less than a video wallpaper.

- **The wallpaper:** pick it for any screen in SUPER+T or Settings › Appearance; linked screens share one world (the
  space between screens of different sizes lives too), or a screen gets a world of its own. It plays only where the
  desktop shows, pauses on battery, rests behind the lock (or goes on there slowly, an option), and gets new life when it
  settles.
- **Drawing:** the left button draws on the bare desktop; SUPER+G opens the editor (keys, undo, back over the last
  generations, zoom, selection, text in the Kira font, the clipboard as RLE).
- **The compass:** the right button opens the pattern picker: eight families on a square, each a ruler of patterns
  (24 classics, 347 from the Life Lexicon and 49 for the other rules), your own (`.rle`, `.cells`) and the Kira patterns.
  Type to search them all; a card says what each one is.
- **The rules:** Life, HighLife, Day & Night, Morley, 2x2 or any `B…/S…`, and the fading ones, whose cells die in steps:
  Brian's Brain, Star Wars, Faders, Fireworks, Spirals or any `B…/S…/N`.
- **The music:** while The Line's visualiser runs (SUPER+M), each bass hit drops a small flower of cells in.
- **Its page in Settings** (Add-ons › Rinne), its figures in the dashboard (SUPER+P), a glider for each notification,
  and the idle corruption: the 30 s before the screen dims, patterns burn every screen black; any input rolls it back.

| | |
|---|---|
| ![A world on a screen, playing](media/wallpaper.png) | ![The compass: a search for c/4, the glider's card open](media/compass.png) |
| ![The editor, the P30 gun held over the grid](media/editor.png) | ![Rinne's page in Settings](media/settings-rinne.png) |
| ![The idle corruption: patterns burn over a window](media/corruption-1.png) | ![The idle corruption, nearly black](media/corruption-3.png) |

On Kira Linux: Settings › Add-ons › Rinne › Install, or `sudo flux install kira-the-line-rinne`.

## Build

Needs CMake 3.21+, a C++20 compiler and Qt 6.6+: Core, Gui with its private headers (the cell texture uses QRhi), Qml,
Quick and ShaderTools (`qsb`); Test for the tests.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    sudo cmake --install build --prefix /usr    # the QML modules into Qt's QML folder, the add-on into the-line-addons

Two QML modules: `TheLine.Rinne` (the engine and the view, C++, built in `build/TheLine/Rinne`) and
`TheLine.Rinne.Addon` (the hooks The Line loads: QML over Quickshell). The view uses QRhi, which promises no
compatibility across Qt minor releases: rebuild after a Qt upgrade. The add-on itself (`addon/`: its manifest, its keys,
its picker thumbnail) installs to `/usr/share/the-line-addons/rinne`.

To try it from this checkout without installing: link the add-on as yours, and start The Line with this build on its
QML import path (restart the shell after each rebuild):

    ln -s "$PWD/addon" ~/.local/share/the-line-addons/rinne
    QML_IMPORT_PATH="$PWD/build" qs -p /usr/share/the-line

Its settings are `~/.config/the-line/addons/rinne.json` (written by its page in Settings; the shell reads it again at
once), its worlds are saved in `~/.cache/the-line/rinne/`, and the shell answers
`qs -p /usr/share/the-line ipc call rinne <play|pause|toggle|step|clear|random|save|editor|compass SCREEN|speed N|stamp PATTERN SCREEN X Y|idleTest>`,
where PATTERN is a catalogue name or id ("Copperhead", "classics/glider") or an RLE text. `idleTest` runs the idle
corruption now, as if the dim came in 30 s (stay still: a movement rolls it back).

Its keys: SUPER+G opens the editor, SUPER+SHIFT+G plays or pauses; the cheat sheet (SUPER+F1) has a "Rinne" tab with
the editor's keys and the desktop's mouse. The patterns: `addon/patterns/<source>/index.json` and its RLE files (24
classics written by hand, 347 patterns from the Lexicon, and 49 for the other rules, found by trying random ones), the
Kira patterns built from the font, and yours (`.rle` or `.cells`) in `~/.local/share/the-line/rinne/yours`.
`tools/import-patterns.py` makes `addon/patterns/lexicon/` from the copy of the Lexicon in Golly's source
(`Help/Lexicon`); it is run by hand and its output committed.

## Tests

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTHELINERINNE_TESTS=ON
    cmake --build build && ctest --test-dir build --output-on-failure

With the address and undefined-behaviour sanitizers:

    cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DTHELINERINNE_TESTS=ON -DTHELINERINNE_SANITIZE=ON
    cmake --build build-asan && ctest --test-dir build-asan --output-on-failure

## Bench

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTHELINERINNE_BENCH=ON && cmake --build build
    build/rinne-bench          # ms per generation: three screens at 8 px cells and at 4 px, soups and a settled world
    build/rinne-bench lines    # what a 1-cell line of each length from 2 to 80 becomes
    QSG_RENDER_LOOP=basic build/rinne-probe --cell 8 --rate 10 --seconds 60   # frames, render time, CPU, then quits

`rinne-probe` shows the module's own view over its whole window. Without `--seconds` it runs until closed, and its keys
compare the colour modes and the settings, each change showing its value for a moment: L the colours, G the grid,
P the gap, T the trail, +/- the cell size, [ ] the speed, Space play or pause, N one generation, S a new soup, C clear,
H the keys, Q quit. `--density 0` starts with an empty world.

## Credits

- **The Life Lexicon**, Release 29, compiled by Stephen A. Silver (1997 to 2006), updated by Dave Greene and David Bell
  (2016 to 2018), is where the named patterns come from. It is © Stephen Silver, 1997-2018, and "may be freely copied,
  modified and distributed under the terms of the Creative Commons Attribution-ShareAlike 3.0 Unported licence (CC BY-SA
  3.0), as long as due credit is given". The patterns taken from it live in `addon/patterns/lexicon/` under that same
  licence (its own `LICENSE` file there, the credit in each file), apart from the code. The Lexicon:
  <https://conwaylife.com/ref/lexicon/lex.htm>.
- The Game of Life is John Horton Conway's (1970).

## Licence

The code, the Kira patterns drawn with Rinne's own font and the patterns of the other rules are GPL-3.0-or-later
(`LICENSE`). The patterns in `addon/patterns/lexicon/` are CC BY-SA 3.0.
