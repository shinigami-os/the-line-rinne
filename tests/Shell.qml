import QtQuick
import Quickshell
import Quickshell.Hyprland
import TheLine.Rinne
import TheLine.Rinne.Addon

// What The Line makes of the add-on for one screen "A" of 1920 x 1080 (tst_shell.cpp): the shell object, the wallpaper,
// while it is locked the lock's still form and the hidden one that takes over from it, and the overlay.
Item {
    id: root

    readonly property alias line: line
    readonly property Item desktop: wallpaper.children[0]   // their RinneView
    readonly property Item lock: locked.children[0]
    readonly property Item curtain: hidden.children[0]
    readonly property alias overlay: overlay

    width: 1920
    height: 1080

    QtObject {
        id: line

        property bool locked: false
        property bool onBattery: false
        property string primaryScreen: "A"
        property int idleDim: 0
        property int idleLock: 0
        property var bars: []

        signal keysLost
        signal toastShown(string screen)

        function readout(name, text, level) {
        }
        function wallpaperScreens(id) {
            return ["A"];
        }
    }

    Component.onCompleted: {
        Quickshell.screens = [{ name: "A", x: 0, y: 0, width: 1920, height: 1080 }];
        Hyprland.monitors.values = [{ name: "A", activeWorkspace: { toplevels: { values: [] } } }];
        RinneConfig.set("start", "empty");
    }

    RinneShell {
        shell: line
    }

    RinneWallpaper {
        id: wallpaper
        anchors.fill: parent
        shell: line
        screenName: "A"
    }
    RinneWallpaper {
        id: locked
        anchors.fill: parent
        shell: line
        screenName: "A"
        still: true
        paused: !line.locked
    }
    RinneWallpaper {
        id: hidden
        anchors.fill: parent
        shell: line
        screenName: "A"
        still: true
        paused: true
    }

    RinneOverlay {
        id: overlay
        anchors.fill: parent
        shell: line
        screenName: "A"
    }
}
