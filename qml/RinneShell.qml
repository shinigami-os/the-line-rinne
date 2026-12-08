import QtQuick
import TheLine.Rinne
import Quickshell
import Quickshell.Io
import Quickshell.Hyprland

// One per shell (hook "shell"): the worlds over the screens that show Rinne, their settings, play and pause, the key,
// the IPC target `rinne` and the launcher's tools. `shell` is The Line's add-on interface.
Scope {
    id: root

    property var shell

    // the world runs while it plays, the session is unlocked, and the battery allows it
    readonly property bool running: RinneConfig.playing && !(shell?.locked ?? false)
        && !(RinneConfig.battery === "pause" && (shell?.onBattery ?? false))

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
            return Quickshell.screens.filter(s => names.includes(s.name))
                .map(s => ({ name: s.name, x: s.x, y: s.y, width: s.width, height: s.height }));
        }
    }
    Binding { target: Rinne; property: "cell"; restoreMode: Binding.RestoreNone; value: RinneConfig.cell }
    Binding { target: Rinne; property: "speed"; restoreMode: Binding.RestoreNone; value: RinneConfig.battery === "slow" && (root.shell?.onBattery ?? false) ? Math.max(1, Math.round(RinneConfig.speed / 2)) : RinneConfig.speed }
    Binding { target: Rinne; property: "trail"; restoreMode: Binding.RestoreNone; value: RinneConfig.trail }
    Binding { target: Rinne; property: "rule"; restoreMode: Binding.RestoreNone; value: RinneConfig.rule }
    Binding { target: Rinne; property: "playing"; restoreMode: Binding.RestoreNone; value: root.running }

    // The worlds stop when the last shell object holding them goes (the add-on let go of). The bindings restore nothing
    // when this one is destroyed: in a shell reload, the new one has already set them.
    Component.onCompleted: Rinne.hold(root)

    Connections {
        target: Rinne

        function onWorldsMade() {
            Rinne.soup(RinneConfig.density);
        }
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
    }

    // The launcher's tools (`bind` is the key's description, so the launcher shows where the key is now).
    readonly property var tools: [
        { id: "rinne", name: "Rinne", about: "the living wallpaper, playing or paused", bind: "Rinne: play / pause",
          keywords: "game of life conway cells wallpaper play pause", toggle: () => RinneConfig.playing, run: s => root.toggle() },
        { id: "rinneSoup", name: "Rinne: random soup", about: "the world filled again", keywords: "game of life random fill",
          run: s => Rinne.soup(RinneConfig.density) },
        { id: "rinneClear", name: "Rinne: clear", about: "an empty world", keywords: "game of life empty",
          run: s => Rinne.clear() }
    ]
}
