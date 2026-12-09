import QtQuick
import Quickshell
import TheLine.Ui

// Settings › Rinne › On which screens: every screen, then each one, lit where Rinne is the wallpaper. Enter, Space or a
// click turns it on or off there; off, the screen gets back the picture Rinne replaced (The Line keeps it).
// A row of the settings app (kind "addon"): `setting.settings` is RinneSettings, whose `shell` changes the wallpapers.
Item {
    id: list

    property var setting
    property bool active: false
    property int cursor: 0

    signal picked

    readonly property var shell: setting?.settings?.shell ?? null
    readonly property var names: Quickshell.screens.map(s => s.name)
    readonly property var on: shell ? shell.wallpaperScreens("rinne") : []
    readonly property var lines: [{ name: "Every screen", screen: "" }].concat(names.map(n => ({ name: n, screen: n })))
    readonly property real cursorY: active ? cursor * 34 : -1

    implicitHeight: lines.length * 34

    function lit(line) {
        return line.screen === "" ? names.every(n => on.includes(n)) : on.includes(line.screen);
    }

    function toggle(i) {
        const line = lines[i];
        if (shell)
            shell.showWallpaper("rinne", line.screen, !lit(line));
    }

    function key(event) {
        const k = event.key;
        if (k === Qt.Key_Up && cursor > 0) {
            cursor--;
            return true;
        }
        if (k === Qt.Key_Down && cursor < lines.length - 1) {
            cursor++;
            return true;
        }
        if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Space) {
            toggle(cursor);
            return true;
        }
        return false;
    }

    Column {
        width: parent.width

        Repeater {
            model: list.lines

            Item {
                id: line

                required property var modelData
                required property int index
                readonly property bool under: list.active && list.cursor === index
                readonly property bool lit: list.lit(modelData)

                width: list.width
                height: 34

                Rectangle {
                    anchors.fill: parent
                    color: line.under ? Theme.surface : "transparent"

                    Behavior on color {
                        ColorAnimation { duration: Anim.hover }
                    }
                }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 2
                    height: 14
                    color: Theme.accent
                    visible: line.lit
                }
                Text {
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: line.modelData.name
                    font.family: Theme.fontUi
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: Theme.text
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: line.lit ? "Rinne" : line.modelData.screen === "" ? "" : "its picture"
                    font.family: Theme.fontMono
                    font.pixelSize: 10
                    color: line.lit ? Theme.accent : Theme.muted
                }

                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: {
                        list.picked();
                        list.cursor = line.index;
                        list.toggle(line.index);
                    }
                }
            }
        }
    }
}
