import QtQuick
import Quickshell
import TheLine.Ui

// Settings › Rinne › Linked worlds: the screens drawn where they are (hairline rectangles, as in Displays), the shared
// world's box around the linked ones with its hidden space shaded (the cells no screen shows: they live too). A click,
// or ←→ then Enter, gives a Rinne screen a world of its own, or links it again. Screens that show a picture are muted.
// A row of the settings app (kind "addon"): `setting.settings` is RinneSettings, whose `shell` says where Rinne shows.
Item {
    id: map

    property var setting
    property bool active: false
    property int cursor: 0

    signal picked

    readonly property var shell: setting?.settings?.shell ?? null
    readonly property var rinne: shell ? shell.wallpaperScreens("rinne") : []
    readonly property var screens: Quickshell.screens.map(s => ({ name: s.name, x: s.x, y: s.y, w: s.width, h: s.height }))
    readonly property var own: RinneConfig.ownWorld ?? []
    readonly property var linked: screens.filter(s => rinne.includes(s.name) && !own.includes(s.name))
    readonly property var picks: screens.filter(s => rinne.includes(s.name))   // what the keyboard walks
    readonly property var all: bounds(screens)
    readonly property var world: bounds(linked)
    readonly property real k: all.w > 0 ? Math.min(width / all.w, 150 / all.h) : 0

    implicitHeight: all.h * k + 34

    function bounds(list) {
        if (list.length === 0)
            return { x: 0, y: 0, w: 0, h: 0 };
        const x0 = Math.min(...list.map(s => s.x)), y0 = Math.min(...list.map(s => s.y));
        const x1 = Math.max(...list.map(s => s.x + s.w)), y1 = Math.max(...list.map(s => s.y + s.h));
        return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
    }

    function toggle(name) {
        if (!rinne.includes(name))
            return;
        RinneConfig.set("ownWorld", own.includes(name) ? own.filter(n => n !== name) : own.concat(name));
    }

    function key(event) {
        const k = event.key;
        if ((k === Qt.Key_Left || k === Qt.Key_Right) && picks.length > 0) {
            cursor = (cursor + (k === Qt.Key_Left ? -1 : 1) + picks.length) % picks.length;
            return true;
        }
        if ((k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Space) && picks.length > 0) {
            toggle(picks[Math.min(cursor, picks.length - 1)].name);
            return true;
        }
        return false;
    }

    // the shared world, its hidden space shaded
    Rectangle {
        visible: map.linked.length > 0
        x: (map.world.x - map.all.x) * map.k
        y: (map.world.y - map.all.y) * map.k
        width: map.world.w * map.k
        height: map.world.h * map.k
        color: Theme.surface2
        border.width: 1
        border.color: Theme.borderStrong
    }

    Repeater {
        model: map.screens

        Rectangle {
            id: screen

            required property var modelData
            readonly property bool shows: map.rinne.includes(modelData.name)
            readonly property bool alone: shows && map.own.includes(modelData.name)
            readonly property bool under: map.active && map.picks[Math.min(map.cursor, map.picks.length - 1)]?.name === modelData.name

            x: (modelData.x - map.all.x) * map.k
            y: (modelData.y - map.all.y) * map.k
            width: modelData.w * map.k
            height: modelData.h * map.k
            color: Theme.bg
            border.width: 1
            border.color: under ? Theme.accent : alone ? Theme.text : shows ? Theme.borderStrong : Theme.border

            Behavior on border.color {
                ColorAnimation { duration: Anim.hover }
            }

            Column {
                anchors.centerIn: parent
                spacing: 2

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: screen.modelData.name
                    font.family: Theme.fontMono
                    font.pixelSize: 10
                    color: screen.shows ? Theme.text : Theme.muted
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: !screen.shows ? "its picture" : screen.alone ? "own world" : "linked"
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    color: screen.alone ? Theme.accent : Theme.muted
                }
            }

            HoverHandler {
                cursorShape: screen.shows ? Qt.PointingHandCursor : Qt.ArrowCursor
            }
            TapHandler {
                onTapped: {
                    map.picked();
                    map.cursor = Math.max(0, map.picks.findIndex(s => s.name === screen.modelData.name));
                    map.toggle(screen.modelData.name);
                }
            }
        }
    }

    Text {
        y: map.all.h * map.k + 12
        textFormat: Text.PlainText
        text: map.picks.length === 0 ? "Rinne shows on no screen"
            : map.linked.length + " linked" + (map.own.filter(n => map.rinne.includes(n)).length > 0
                ? "  ·  own world: " + map.own.filter(n => map.rinne.includes(n)).join(", ") : "")
            + (map.active ? "      ←→ a screen  ·  ↵ own world or linked" : "")
        font.family: Theme.fontMono
        font.pixelSize: 10
        color: Theme.muted
    }
}
