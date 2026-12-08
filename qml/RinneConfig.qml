pragma Singleton

import QtQuick
import Quickshell
import Quickshell.Io

// Rinne's own settings, ~/.config/the-line/addons/rinne.json (kept when the add-on is removed, harmlessly). Written by the
// shell (play / pause) and, later, by its settings page.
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
        }
    }
}
