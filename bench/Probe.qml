// The probe's window: one RinneView over the whole window, which stands for one screen. The keys below compare the colour
// modes and the settings; each change shows its value for a moment (H lists the keys).
import QtQuick
import TheLine.Rinne

Window {
    id: root

    property int cell: 8
    property int rate: 10
    property real density: 0.3
    property int generations: 0   // read and reset by the probe every second
    property int look: 0
    property int gap: 1
    property bool grid: false
    property int trail: 0
    readonly property var trails: [0, 2, 4, 8, 15]

    // The colour modes offered in the page: black and white by default, then the theme's greys, then the accent.
    readonly property var looks: [
        { name: "Black and white", alive: "#FFFFFF", born: "#FFFFFF", trail: "#808080", grid: "#262626" },
        { name: "Greys (alive muted, born text, trail borderStrong)",
          alive: "#9C968C", born: "#ECE8E1", trail: "#5A544C", grid: "#1B1A18" },
        { name: "Accent (alive accent, born accentSoft, trail the accent darker)",
          alive: "#9A5CFF", born: "#B88DFF", trail: "#46297A", grid: "#1B1A18" }
    ]

    width: 1280
    height: 720
    visible: true
    color: "#000000"
    title: "rinne-probe"

    // A value just changed by a key: shown for a moment, as the shell will show it in the clock tile.
    function show(text) {
        popup.text = text;
        popupTimer.restart();
    }

    Binding { target: Rinne; property: "screens"; value: [{ name: "probe", x: 0, y: 0, width: root.width, height: root.height }] }
    Binding { target: Rinne; property: "cell"; value: root.cell }
    Binding { target: Rinne; property: "speed"; value: root.rate }
    Binding { target: Rinne; property: "trail"; value: root.trail }
    Component.onCompleted: {
        Rinne.playing = true;
        show("H: the keys");
    }

    Connections {
        target: Rinne
        function onLayoutChanged() { Rinne.soup(root.density) }
        function onPublished() { root.generations++ }
    }

    RinneView {
        anchors.fill: parent
        screen: "probe"
        gap: root.gap
        grid: root.grid
        gridColor: root.looks[root.look].grid
        backgroundColor: root.color
        aliveColor: root.looks[root.look].alive
        bornColor: root.looks[root.look].born
        trailColor: root.looks[root.look].trail
    }

    Rectangle {
        visible: popupTimer.running || keys.visible
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 48
        width: Math.max(popup.implicitWidth, keys.visible ? keys.implicitWidth : 0) + 32
        height: popup.implicitHeight + (keys.visible ? keys.implicitHeight + 12 : 0) + 20
        color: "#1B1A18"
        border.color: "#3A3631"

        Text {
            id: popup
            x: 16
            y: 10
            color: "#ECE8E1"
            font.pixelSize: 15
        }

        Text {
            id: keys
            property bool shown: false
            visible: shown
            x: 16
            y: popup.y + popup.implicitHeight + 12
            color: "#B8B1A6"
            font.pixelSize: 13
            text: "L colours   G grid   P gap   T trail   +/- cell   [ ] speed"
                + "\nSpace play/pause   N one generation   S new soup   C clear   H keys   Q quit"
        }

        Timer {
            id: popupTimer
            interval: 1500
        }
    }

    Item {
        focus: true
        Keys.onPressed: event => {
            switch (event.key) {
            case Qt.Key_L: root.look = (root.look + 1) % root.looks.length; root.show("Colours: " + root.looks[root.look].name); break
            case Qt.Key_G: root.grid = !root.grid; root.show("Grid: " + (root.grid ? "on" : "off")); break
            case Qt.Key_P: root.gap = (root.gap + 1) % 3; root.show("Gap: " + root.gap + " px"); break
            case Qt.Key_T: root.trail = root.trails[(root.trails.indexOf(root.trail) + 1) % root.trails.length]; root.show("Trail: " + (root.trail ? root.trail + " generations" : "none")); break
            case Qt.Key_Plus: case Qt.Key_Equal: root.cell = Math.min(32, root.cell + 2); root.show("Cell: " + root.cell + " px"); break
            case Qt.Key_Minus: root.cell = Math.max(4, root.cell - 2); root.show("Cell: " + root.cell + " px"); break
            case Qt.Key_BracketLeft: root.rate = Math.max(1, root.rate - 1); root.show("Speed: " + root.rate + " generations/s"); break
            case Qt.Key_BracketRight: root.rate = Math.min(30, root.rate + 1); root.show("Speed: " + root.rate + " generations/s"); break
            case Qt.Key_Space: Rinne.playing = !Rinne.playing; root.show(Rinne.playing ? "Playing" : "Paused"); break
            case Qt.Key_N: Rinne.step(); break
            case Qt.Key_S: Rinne.soup(root.density || 0.3); break
            case Qt.Key_C: Rinne.clear(); break
            case Qt.Key_H: keys.shown = !keys.shown; root.show("Keys"); break
            case Qt.Key_Q: case Qt.Key_Escape: Qt.quit(); break
            default: return
            }
            event.accepted = true
        }
    }
}
