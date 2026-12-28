import QtQuick
import TheLine.Rinne
import Quickshell
import Quickshell.Io
import Quickshell.Hyprland
import Quickshell.Wayland

// One per shell (hook "shell"): the worlds over the screens that show Rinne (a mirrored screen has no picture of its
// own and is left out), their settings, play and pause, the key, the IPC target `rinne` and the launcher's tools.
// `shell` is The Line's add-on interface. Each screen's wallpaper decides whether it draws (RinneWallpaper); a world
// runs while it plays and one of its screens draws.
Scope {
    id: root

    property var shell

    readonly property bool locked: shell?.locked ?? false
    readonly property bool onBattery: shell?.onBattery ?? false
    // the worlds run while they play and the battery allows it; behind the lock only when asked to
    readonly property bool running: RinneConfig.playing && !RinneEditor.holding && (!locked || RinneConfig.lockPlay)
        && !(RinneConfig.battery === "pause" && onBattery)
    // half as fast on battery (when it is "slow"), and slow behind the lock: it is looked at from afar, blurred
    readonly property int speed: {
        const n = RinneConfig.battery === "slow" && onBattery ? Math.max(1, Math.round(RinneConfig.speed / 2)) : RinneConfig.speed;
        return locked ? Math.min(n, 3) : n;
    }

    function toggle() {
        RinneConfig.set("playing", !RinneConfig.playing);
        shell?.readout("Rinne", RinneConfig.playing ? "playing" : "paused", -1);
    }

    function setSpeed(n) {
        RinneConfig.set("speed", Math.max(1, Math.min(30, n)));
        shell?.readout("Rinne speed", RinneConfig.speed + " generations/s", RinneConfig.speed / 30);
    }

    Binding {
        target: Rinne
        property: "screens"
        restoreMode: Binding.RestoreNone
        value: {
            const names = root.shell?.wallpaperScreens("rinne") ?? [];
            const mirrored = Hyprland.monitors.values.filter(m => (m.lastIpcObject?.mirrorOf ?? "none") !== "none").map(m => m.name);
            return Quickshell.screens.filter(s => names.includes(s.name) && !mirrored.includes(s.name))
                .map(s => ({ name: s.name, x: s.x, y: s.y, width: s.width, height: s.height }));
        }
    }
    Binding { target: Rinne; property: "cell"; restoreMode: Binding.RestoreNone; value: RinneConfig.cell }
    Binding { target: Rinne; property: "speed"; restoreMode: Binding.RestoreNone; value: root.speed }
    Binding { target: Rinne; property: "trail"; restoreMode: Binding.RestoreNone; value: RinneConfig.trail }
    Binding { target: Rinne; property: "rule"; restoreMode: Binding.RestoreNone; value: RinneConfig.rule }
    Binding { target: Rinne; property: "playing"; restoreMode: Binding.RestoreNone; value: root.running }
    Binding { target: Rinne; property: "ownWorld"; restoreMode: Binding.RestoreNone; value: RinneConfig.ownWorld }
    Binding { target: Rinne; property: "start"; restoreMode: Binding.RestoreNone; value: RinneConfig.start }
    Binding { target: Rinne; property: "density"; restoreMode: Binding.RestoreNone; value: RinneConfig.density }
    Binding { target: Rinne; property: "settled"; restoreMode: Binding.RestoreNone; value: RinneConfig.settled }
    Binding { target: Rinne; property: "settledDelay"; restoreMode: Binding.RestoreNone; value: Math.max(10, Math.min(120, RinneConfig.settledDelay)) }
    Binding { target: Rinne; property: "primaryScreen"; restoreMode: Binding.RestoreNone; value: root.shell?.primaryScreen ?? "" }
    Binding { target: Rinne; property: "editing"; restoreMode: Binding.RestoreNone; value: RinneEditor.open }
    // the compass lists the patterns of the world's rule
    Binding { target: Catalogue; property: "rule"; restoreMode: Binding.RestoreNone; value: Rinne.rule }
    Binding { target: Rinne; property: "stateDir"; restoreMode: Binding.RestoreNone; value: Quickshell.env("HOME") + "/.cache/the-line/rinne" }

    // The worlds stop when the last shell object holding them goes (the add-on let go of). The bindings restore nothing
    // when this one is destroyed: in a shell reload, the new one has already set them.
    Component.onCompleted: {
        RinneEditor.shell = root.shell;
        Rinne.hold(root);
        Hyprland.refreshToplevels();
    }

    // Floating or tiling a window changes what "where the desktop shows" sees (the shell reads the windows again on
    // the other events already).
    Connections {
        target: Hyprland

        function onRawEvent(event) {
            if (event.name === "changefloatingmode")
                refresh.restart();
        }
    }
    Timer {
        id: refresh
        interval: 120
        onTriggered: Hyprland.refreshToplevels()
    }

    // ------------------------------------------------------------------ a glider for each toast
    // The rule's own small spaceship (none known: nothing comes). It enters under the line at the screen's middle, where
    // the toast grows, heading down, and to one side when it is a diagonal one. Only into a world that plays (a still
    // world would keep it frozen there).
    Connections {
        target: root.shell ?? null

        function onToastShown(screen) {
            if (!RinneConfig.notifGliders || !root.running || Rinne.groupOf(screen) < 0)
                return;
            const s = Quickshell.screens.find(q => q.name === screen);
            if (!s || Catalogue.ship === "")
                return;
            const c = Rinne.cellAt(screen, s.width / 2 + (Math.random() - 0.5) * 160, 2);
            Rinne.drop(Catalogue.ship, screen, c.x - 1, Math.max(0, c.y), Math.random() < 0.5 ? 4 : 0);
        }
    }

    // ------------------------------------------------------------------ the music
    // While The Line's visualiser runs, each bass hit drops a small soup in (Rinne.hear finds them in its bars). Not into
    // what is being edited.
    Connections {
        target: root.shell ?? null
        enabled: RinneConfig.music && root.running && !RinneEditor.open

        function onBarsChanged() {
            Rinne.hear(root.shell.bars);
        }
    }

    // ------------------------------------------------------------------ the idle corruption
    // The 30 s before the idle dim (before the lock when there is no dim; never when neither comes), on every screen while
    // one shows Rinne, patterns burn the screen black; any input rolls it back. An idle inhibitor (a video, Keep awake)
    // holds it off, as it holds off the dim. At the end the black holds; the lock ends it.
    readonly property int idleBefore: (shell?.idleDim ?? 0) > 0 ? shell.idleDim * 60 : (shell?.idleLock ?? 0) * 60
    property bool idleTesting: false   // IPC idleTest: no dim follows, so it ends by itself

    IdleMonitor {
        enabled: RinneConfig.corruption && root.idleBefore > RinneEditor.corruptSeconds && Rinne.screens.length > 0
        timeout: Math.max(1, root.idleBefore - RinneEditor.corruptSeconds)
        respectInhibitors: true
        onIsIdleChanged: {
            if (isIdle)
                RinneEditor.corruptStart();
            else
                RinneEditor.corruptStop(false);
        }
    }
    // the test's input: once still for a second, the first movement ends it
    IdleMonitor {
        id: touch
        enabled: root.idleTesting
        timeout: 1
        respectInhibitors: false
        onIsIdleChanged: if (!isIdle && root.idleTesting) root.endTest()
    }
    Timer {
        interval: RinneEditor.corruptSeconds * 1000 + 5000
        running: root.idleTesting
        onTriggered: root.endTest()
    }
    Connections {
        target: root.shell ?? null

        function onLockedChanged() {
            if (root.shell.locked)
                RinneEditor.corruptStop(true);
        }
    }

    function endTest() {
        idleTesting = false;
        RinneEditor.corruptStop(false);
    }

    GlobalShortcut {
        appid: "the-line"
        name: "rinneEditor"
        description: "Rinne: open the editor"
        onPressed: RinneEditor.toggle(Hyprland.focusedMonitor?.name ?? "")
    }
    GlobalShortcut {
        appid: "the-line"
        name: "rinneToggle"
        description: "Rinne: play / pause"
        onPressed: root.toggle()
    }

    IpcHandler {
        target: "rinne"

        function play(): void {
            RinneConfig.set("playing", true);
        }
        function pause(): void {
            RinneConfig.set("playing", false);
        }
        function toggle(): void {
            root.toggle();
        }
        function step(): void {
            Rinne.step();
        }
        function clear(): void {
            Rinne.clear();
        }
        function random(): void {
            Rinne.soup(RinneConfig.density);
        }
        function speed(n: int): void {
            root.setSpeed(n);
        }
        // a pattern added to a screen's world, its top-left at that screen's cell (x, y): a catalogue id or name
        // ("classics/glider", "Copperhead"), or an RLE text (\n for a new line)
        function stamp(pattern: string, screen: string, x: int, y: int): bool {
            const known = Catalogue.pattern(pattern);
            return Rinne.stamp(known.rle ?? pattern.replace(/\\n/g, "\n"), screen, x, y);
        }
        function save(): void {
            Rinne.save();
        }
        function editor(): void {
            RinneEditor.toggle(Hyprland.focusedMonitor?.name ?? "");
        }
        // the pattern picker in the middle of a screen
        function compass(screen: string): void {
            RinneEditor.compassOpen(screen, -1, -1);
        }
        // The idle corruption now, as if the dim came in 30 s (to judge it): stay still; a movement rolls it back, as in
        // real; it rolls back by itself 5 s after the screen is black.
        function idleTest(): void {
            root.idleTesting = true;
            RinneEditor.corruptStart();
        }
    }

    // The cheat sheet's "Rinne" tab: the editor's keys and the bare desktop's mouse.
    readonly property var sheet: [{
        name: "Rinne",
        groups: [
            { group: "Editor (Super+G)", rows: [
                { keys: [["Left drag"]], text: "Draw (from a live cell: erase)" },
                { keys: [["Shift", "Left drag"]], text: "Erase" },
                { keys: [["Ctrl", "Left drag"]], text: "Select a rectangle" },
                { keys: [["Right held"], ["Right click"]], text: "The compass: pick a pattern" },
                { keys: [["/"]], text: "The compass, to search it" },
                { keys: [["1 – 9"]], text: "Arm a favourite pattern" },
                { keys: [["0"]], text: "Arm the last pattern again" },
                { keys: [["Left click"]], text: "Stamp the armed pattern" },
                { keys: [["R"], ["Shift", "R"], ["Scroll"]], text: "Turn it" },
                { keys: [["F"], ["Middle click"]], text: "Flip it" },
                { keys: [["Space"]], text: "Play / pause" },
                { keys: [["N"], ["→"]], text: "One generation (held: on)" },
                { keys: [["←"]], text: "One generation back (held: back, faster and faster)" },
                { keys: [["+"], ["−"]], text: "Faster / slower" },
                { keys: [["X"]], text: "A random soup under the pointer" },
                { keys: [["T"]], text: "Type a text (Tab: sign or burning)" },
                { keys: [["C"]], text: "Held 1 s: clear the world" },
                { keys: [["Ctrl", "Delete"]], text: "Wipe this screen" },
                { keys: [["Scroll"], ["Ctrl", "Scroll"]], text: "Zoom at the pointer (Ctrl: with a pattern armed too)" },
                { keys: [["Middle drag"], ["Two fingers"]], text: "Move over the world" },
                { keys: [["Z"]], text: "The whole world, and back" },
                { keys: [["Ctrl", "Z"], ["Ctrl", "Shift", "Z"]], text: "Undo / redo" },
                { keys: [["Ctrl", "V"]], text: "Arm the clipboard's RLE (kept in Yours)" },
                { keys: [["Esc"]], text: "Drop the pattern or the selection; again: leave" }
            ] },
            { group: "A selection (Ctrl + Left drag)", rows: [
                { keys: [["Delete"], ["Backspace"]], text: "Clear it" },
                { keys: [["Ctrl", "X"]], text: "Cut it (copied as RLE)" },
                { keys: [["Ctrl", "C"]], text: "Copy it as RLE" },
                { keys: [["Enter"]], text: "Pick up a copy, to stamp elsewhere" },
                { keys: [["M"]], text: "Move it (picked up, cleared where it was)" },
                { keys: [["X"]], text: "Fill it with a random soup" },
                { keys: [["Ctrl", "S"]], text: "Save it to Yours" }
            ] },
            { group: "In the compass", rows: [
                { keys: [["Type"]], text: "Search: a name, a group (p3, c/4), a word about it" },
                { keys: [["Scroll"], ["←"], ["→"]], text: "Along the ruler" },
                { keys: [["Enter"], ["Left click"]], text: "Pick the marked pattern" },
                { keys: [["Esc"]], text: "Clear the search; again: close" }
            ] },
            { group: "On the bare desktop", rows: [
                { keys: [["Left drag"]], text: "Draw (from a live cell: erase)" },
                { keys: [["Right held"], ["Right click"]], text: "The compass: pick a pattern" },
                { keys: [["Left click"]], text: "Stamp the armed pattern" },
                { keys: [["Scroll"]], text: "Turn it" },
                { keys: [["Middle click"]], text: "Flip it" },
                { keys: [["Right click"]], text: "Drop it" }
            ] }
        ]
    }]

    // The launcher's tools (`bind` is the key's description, so the launcher shows where the key is now).
    readonly property var tools: [
        { id: "rinneEditor", name: "Rinne editor", about: "draw, stamp patterns, play step by step", bind: "Rinne: open the editor",
          keywords: "game of life conway cells draw pattern edit", run: s => RinneEditor.toggle(s) },
        { id: "rinne", name: "Rinne", about: "the living wallpaper, playing or paused", bind: "Rinne: play / pause",
          keywords: "game of life conway cells wallpaper play pause", toggle: () => RinneConfig.playing, run: s => root.toggle() },
        { id: "rinneSoup", name: "Rinne: random soup", about: "the world filled again", keywords: "game of life random fill",
          run: s => Rinne.soup(RinneConfig.density) },
        { id: "rinneClear", name: "Rinne: clear", about: "an empty world", keywords: "game of life empty",
          run: s => Rinne.clear() }
    ]
}
