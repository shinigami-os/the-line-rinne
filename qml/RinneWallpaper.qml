import QtQuick
import TheLine.Rinne
import TheLine.Ui
import Quickshell.Hyprland

// A screen's wallpaper (hook "wallpaper"): its part of the world, drawn while it may, keeping its last frame otherwise.
// It draws when nothing covers it (`paused`: a fullscreen window) and "when it plays" allows it:
//   always   always
//   visible  no tiled and no maximized window on its workspace (floating ones don't count): the default
//   empty    no window at all on its workspace
//   focused  its workspace and the focused screen's are both empty
// `still`: the lock's frozen world, one frame and nothing after.
Item {
    id: root

    property var shell
    property string screenName
    property bool paused: false
    property bool still: false
    readonly property bool ready: true

    readonly property var windows: Hyprland.monitors.values.find(m => m.name === root.screenName)?.activeWorkspace?.toplevels?.values ?? []
    readonly property bool allowed: {
        const when = RinneConfig.when;
        if (when === "always")
            return true;
        if (when === "empty")
            return windows.length === 0;
        if (when === "focused")
            return windows.length === 0 && (Hyprland.focusedMonitor?.activeWorkspace?.toplevels?.values?.length ?? 1) === 0;
        // (a window not read yet counts as tiled)
        return windows.every(t => (t.lastIpcObject?.floating ?? false) && (t.lastIpcObject?.fullscreen ?? 0) === 0);
    }

    // The colour modes (black and white by default). The background is black in all of them.
    readonly property var look: ({
        "mono": { alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" },
        "greys": { alive: Theme.muted, born: Theme.text, trail: Theme.borderStrong, grid: Theme.surface },
        "accent": { alive: Theme.accent, born: Theme.accentSoft, trail: Qt.darker(Theme.accent, 2.2), grid: Theme.surface }
    })[RinneConfig.colors] ?? ({ alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" })

    RinneView {
        anchors.fill: parent
        screen: root.screenName
        drawing: !root.paused && !root.still && root.allowed
        gap: RinneConfig.gap
        grid: RinneConfig.grid
        backgroundColor: "#000000"
        aliveColor: root.look.alive
        bornColor: root.look.born
        trailColor: root.look.trail
        gridColor: root.look.grid
    }
}
