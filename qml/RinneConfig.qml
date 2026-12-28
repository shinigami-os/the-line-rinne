pragma Singleton

import QtQuick
import TheLine.Ui
import Quickshell
import Quickshell.Io

// Rinne's own settings, ~/.config/the-line/addons/rinne.json (kept when the add-on is removed, harmlessly). Written by the
// shell (play / pause) and by its settings page.
Singleton {
    id: root

    readonly property bool playing: adapter.playing
    readonly property int speed: adapter.speed
    readonly property int cell: adapter.cell
    readonly property int gap: adapter.gap
    readonly property bool grid: adapter.grid
    readonly property string colors: adapter.colors
    readonly property int trail: adapter.trail
    readonly property string rule: adapter.rule
    readonly property real density: adapter.density
    readonly property string battery: adapter.battery
    readonly property string when: adapter.when
    readonly property bool lockPlay: adapter.lockPlay
    readonly property string start: adapter.start
    readonly property string settled: adapter.settled
    readonly property int settledDelay: adapter.settledDelay
    readonly property var ownWorld: adapter.ownWorld
    readonly property bool desktopDraw: adapter.desktopDraw
    readonly property bool editPause: adapter.editPause
    readonly property var favourites: adapter.favourites
    readonly property bool notifGliders: adapter.notifGliders
    readonly property bool corruption: adapter.corruption
    readonly property bool music: adapter.music

    // The colour modes (black and white by default); the background is black in all of them.
    readonly property var look: ({
        "mono": { alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" },
        "greys": { alive: Theme.muted, born: Theme.text, trail: Theme.borderStrong, grid: Theme.surface },
        "accent": { alive: Theme.accent, born: Theme.accentSoft, trail: Qt.darker(Theme.accent, 2.2), grid: Theme.surface }
    })[colors] ?? ({ alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" })

    function set(key, value) {
        if (adapter[key] === value)
            return;
        adapter[key] = value;
        file.writeAdapter();
    }

    // FileView does not make the folder.
    Component.onCompleted: Quickshell.execDetached(["mkdir", "-p", Quickshell.env("HOME") + "/.config/the-line/addons"])

    FileView {
        id: file
        path: Quickshell.env("HOME") + "/.config/the-line/addons/rinne.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()

        adapter: JsonAdapter {
            id: adapter
            property bool playing: true
            property int speed: 10          // generations per second, 1 .. 30
            property int cell: 8            // logical px, 4 .. 32
            property int gap: 1             // device px, 0 .. 2
            property bool grid: false
            property string colors: "mono"  // mono (black and white), greys, accent
            property int trail: 0           // generations, 0 .. 15
            property string rule: "B3/S23"
            property real density: 0.3      // of a random soup
            property string battery: "pause"   // pause, slow, keep
            property string when: "visible"    // a screen draws: always, visible (no tiled or maximized window), empty, focused
            property bool lockPlay: false      // the worlds go on, slowly, behind the lock screen
            property string start: "last"      // last, random, empty
            property string settled: "add"     // add (a methuselah), keep
            property int settledDelay: 30      // seconds, 10 .. 120
            property var ownWorld: []          // screens with a world of their own
            property bool desktopDraw: true    // the left button draws on the bare desktop
            property bool editPause: true      // the editor holds the world still while it is open
            property bool notifGliders: true   // a toast sends a glider in under the line
            property bool corruption: true     // the 30 s before the idle dim: patterns burn the screens black
            property bool music: true          // while the visualiser runs, a bass hit drops a small soup in
            // keys 1 to 9 in the editor (catalogue ids)
            property var favourites: ["classics/glider", "classics/lwss", "classics/pulsar", "classics/pentadecathlon",
                "classics/gosper-glider-gun", "classics/r-pentomino", "classics/acorn", "classics/eater-1", "classics/block"]
        }
    }
}
