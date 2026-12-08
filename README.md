# Rinne

Rinne (輪廻, the cycle of death and rebirth) is an add-on for [The Line](https://github.com/shinigami-os/the-line):
Conway's Game of Life as a living wallpaper. One world runs across linked screens, so a glider leaving one screen enters
the next. You can draw on it, stamp known patterns into it, and play or pause it at any time. It is built to cost less
than a video wallpaper.

Work in progress: the engine is done; the drawing, the shell hooks and the settings follow. `PLAN.md` has the whole
plan, every decision and the measured numbers.

## Build

Needs CMake 3.21+, a C++20 compiler and Qt 6.5+ (Core; Test for the tests; Gui and Quick for the probe window).

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build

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
    QSG_RENDER_LOOP=basic build/rinne-probe --cell 8 --rate 10 --seconds 60   # a window: frames, render time, CPU

## Credits

- **The Life Lexicon**, Release 29, compiled by Stephen A. Silver (1997 to 2006), updated by Dave Greene and David Bell
  (2016 to 2018), is where the named patterns come from. It is © Stephen Silver, 1997-2018, and "may be freely copied,
  modified and distributed under the terms of the Creative Commons Attribution-ShareAlike 3.0 Unported licence (CC BY-SA
  3.0), as long as due credit is given". The patterns taken from it live in `patterns/lexicon/` under that same licence
  (its own `LICENSE` file there), apart from the code. The Lexicon: <https://conwaylife.com/ref/lexicon/lex.htm>.
- The Game of Life is John Horton Conway's (1970).

## Licence

The code, and the Kira patterns drawn with Rinne's own font, are GPL-3.0-or-later (`LICENSE`). The patterns in
`patterns/lexicon/` are CC BY-SA 3.0.
