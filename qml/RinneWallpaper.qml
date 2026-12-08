import QtQuick
import TheLine.Rinne
import TheLine.Ui

// A screen's wallpaper (hook "wallpaper"): its part of the world, drawn while it may (`paused` stops it, keeping the
// last frame). `still`: the lock's frozen world, one frame and nothing after.
Item {
    id: root

    property var shell
    property string screenName
    property bool paused: false
    property bool still: false
    readonly property bool ready: true

    // The colour modes (black and white by default). The background is black in all of them.
    readonly property var look: ({
        "mono": { alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" },
        "greys": { alive: Theme.muted, born: Theme.text, trail: Theme.borderStrong, grid: Theme.surface },
        "accent": { alive: Theme.muted, born: Theme.accent, trail: Theme.borderStrong, grid: Theme.surface }
    })[RinneConfig.colors] ?? ({ alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" })

    RinneView {
        anchors.fill: parent
        screen: root.screenName
        drawing: !root.paused && !root.still
        gap: RinneConfig.gap
        grid: RinneConfig.grid
        backgroundColor: "#000000"
        aliveColor: root.look.alive
        bornColor: root.look.born
        trailColor: root.look.trail
        gridColor: root.look.grid
    }
}
