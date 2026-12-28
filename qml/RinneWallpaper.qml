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
// `still`: the lock's, where the world stands as it was, or goes on behind it (a setting); `paused` there: not seen yet
// (what the unlocking takes over with).
// On the bare desktop (the setting, on by default; The Line's wallpaper takes the clicks where no window and no tile is):
//   left drag   draw, as in the editor (a drag that starts on a live cell erases)
//   right       the compass (drawn over the windows by the overlay): held, release on a pattern to arm it; the wheel
//               slides its ruler meanwhile (the press keeps the pointer here, so the overlay hears of it by
//               RinneEditor.compassScroll)
//   with a pattern armed, its ghost follows the pointer: left click stamps it, the wheel turns it, the middle button
//   flips it, a right click drops it. (No keyboard here: nothing depends on a modifier.)
Item {
    id: root

    property var shell
    property string screenName
    property bool paused: false
    property bool still: false
    readonly property bool ready: true
    readonly property bool draws: RinneConfig.desktopDraw && !still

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

    RinneView {
        anchors.fill: parent
        screen: root.screenName
        drawing: !root.paused && (root.still ? RinneConfig.lockPlay : root.allowed && !(root.shell?.locked ?? false))
        gap: RinneConfig.gap
        grid: RinneConfig.grid
        backgroundColor: "#000000"
        aliveColor: RinneConfig.look.alive
        bornColor: RinneConfig.look.born
        trailColor: RinneConfig.look.trail
        gridColor: RinneConfig.look.grid
    }

    MouseArea {
        id: mouse

        property point cell

        anchors.fill: parent
        enabled: root.draws
        hoverEnabled: RinneEditor.armed !== null
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton

        onPressed: m => {
            cell = Rinne.cellAt(root.screenName, m.x, m.y);
            if (m.button === Qt.RightButton) {
                if (RinneEditor.armed)
                    RinneEditor.armed = null;
                else
                    RinneEditor.compassOpen(root.screenName, m.x, m.y, true, true);
            } else if (m.button === Qt.MiddleButton) {
                if (RinneEditor.armed)
                    RinneEditor.flip();
            } else if (RinneEditor.armed) {
                RinneEditor.stamp(root.screenName, cell.x, cell.y);
            } else {
                RinneEditor.strokeStart(root.screenName, cell.x, cell.y, false);
            }
        }
        onPositionChanged: m => {
            cell = Rinne.cellAt(root.screenName, m.x, m.y);
            if (RinneEditor.compassHeld && RinneEditor.compass?.screen === root.screenName)
                RinneEditor.compassPointer = Qt.point(m.x, m.y);
            else if (pressedButtons & Qt.LeftButton && !RinneEditor.armed)
                RinneEditor.strokeTo(cell.x, cell.y);
        }
        onReleased: m => {
            if (m.button === Qt.RightButton)
                RinneEditor.compassUp();
            else
                RinneEditor.strokeEnd();
        }
        // the press taken away (another surface took the pointer): as a release
        onCanceled: {
            RinneEditor.compassUp();
            RinneEditor.strokeEnd();
        }
        onWheel: w => {
            const n = RinneEditor.notches(w);
            if (n === 0)
                return;
            if (RinneEditor.compass?.screen === root.screenName)
                RinneEditor.compassScroll(-n);
            else if (RinneEditor.armed)
                RinneEditor.turn(-n);
        }
    }

    // the armed pattern, centred on the pointer's cell
    PatternImage {
        visible: mouse.containsMouse && RinneEditor.armed !== null
        pattern: RinneEditor.armed?.rle ?? ""
        symmetry: RinneEditor.symmetry
        cell: Rinne.cell
        color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.6)
        readonly property point at: Rinne.pointOf(root.screenName, mouse.cell.x - Math.floor(cols / 2), mouse.cell.y - Math.floor(rows / 2))
        x: at.x
        y: at.y
        width: cols * Rinne.cell
        height: rows * Rinne.cell
    }
}
