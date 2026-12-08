// The probe's window: one RinneView over the whole window, which stands for one screen. The keys below compare the looks
// (the colours are The Line's theme tokens, named in each look).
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
    property int trail: 4
    property bool help: true
    readonly property var trails: [0, 2, 4, 8, 15]

    readonly property var looks: [
        { name: "accent marks births (alive muted, born accent, trail borderStrong)",
          alive: "#9C968C", born: "#9A5CFF", trail: "#5A544C" },
        { name: "quiet, no accent (alive faint, born read, trail border)",
          alive: "#77716A", born: "#B8B1A6", trail: "#3A3631" },
        { name: "accent everywhere (alive accent, born text, trail accent at 40 %)",
          alive: "#9A5CFF", born: "#ECE8E1", trail: "#3E2566" }
    ]

    width: 1280
    height: 720
    visible: true
    color: "#000000"
    title: "rinne-probe"

    Binding { target: Rinne; property: "screens"; value: [{ name: "probe", x: 0, y: 0, width: root.width, height: root.height }] }
    Binding { target: Rinne; property: "cell"; value: root.cell }
    Binding { target: Rinne; property: "speed"; value: root.rate }
    Binding { target: Rinne; property: "trail"; value: root.trail }
    Component.onCompleted: Rinne.playing = true

    Connections {
        target: Rinne
        function onLayoutChanged() { Rinne.soup(root.density) }
        function onPublished() { root.generations++ }
    }

    RinneView {
        anchors.fill: parent
        screen: "probe"
        gap: root.gap
        backgroundColor: root.color
        aliveColor: root.looks[root.look].alive
        bornColor: root.looks[root.look].born
        trailColor: root.looks[root.look].trail
    }

    Rectangle {
        visible: root.help
        x: 16
        y: 16
        width: lines.implicitWidth + 24
        height: lines.implicitHeight + 16
        color: "#1B1A18"
        border.color: "#3A3631"

        Text {
            id: lines
            x: 12
            y: 8
            color: "#ECE8E1"
            font.pixelSize: 13
            text: "look " + (root.look + 1) + "/" + root.looks.length + ": " + root.looks[root.look].name
                + "\ncell " + root.cell + " px   gap " + root.gap + " px   trail " + root.trail
                + "   " + root.rate + " generations/s   " + (Rinne.playing ? "playing" : "paused")
                + "\n\nL look   +/- cell   G gap   T trail   [ ] speed"
                + "\nSpace play/pause   N one generation   S new soup   C clear   H hide this   Q quit"
        }
    }

    Item {
        focus: true
        Keys.onPressed: event => {
            switch (event.key) {
            case Qt.Key_L: root.look = (root.look + 1) % root.looks.length; break
            case Qt.Key_Plus: case Qt.Key_Equal: root.cell = Math.min(32, root.cell + 2); break
            case Qt.Key_Minus: root.cell = Math.max(4, root.cell - 2); break
            case Qt.Key_G: root.gap = (root.gap + 1) % 3; break
            case Qt.Key_T: root.trail = root.trails[(root.trails.indexOf(root.trail) + 1) % root.trails.length]; break
            case Qt.Key_BracketLeft: root.rate = Math.max(1, root.rate - 1); break
            case Qt.Key_BracketRight: root.rate = Math.min(30, root.rate + 1); break
            case Qt.Key_Space: Rinne.playing = !Rinne.playing; break
            case Qt.Key_N: Rinne.step(); break
            case Qt.Key_S: Rinne.soup(root.density || 0.3); break
            case Qt.Key_C: Rinne.clear(); break
            case Qt.Key_H: root.help = !root.help; break
            case Qt.Key_Q: case Qt.Key_Escape: Qt.quit(); break
            default: return
            }
            event.accepted = true
        }
    }
}
