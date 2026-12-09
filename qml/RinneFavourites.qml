import QtQuick
import TheLine.Rinne
import TheLine.Ui

// Settings › Rinne › Favourites: keys 1 to 9 of the editor, each a pattern of the catalogue. ↑↓ a key; Enter opens a
// field under it that finds patterns by name (↑↓ among them, Enter takes one, Esc leaves it as it was); Delete empties
// the key. A row of the settings app (kind "addon").
Item {
    id: favs

    property var setting
    property bool active: false
    property int cursor: 0
    property bool editing: false
    property string query: ""
    property int match: 0

    signal picked
    signal refocus

    readonly property var ids: RinneConfig.favourites ?? []
    readonly property var everything: Catalogue.families.reduce((all, f) => all.concat(f.patterns.map(p => ({ id: p.id, name: p.name, family: f.name }))), [])
    readonly property var matches: {
        const q = query.trim().toLowerCase();
        if (q === "")
            return [];
        const starts = everything.filter(p => p.name.toLowerCase().startsWith(q));
        const holds = everything.filter(p => !p.name.toLowerCase().startsWith(q) && p.name.toLowerCase().includes(q));
        return starts.concat(holds).slice(0, 6);
    }
    readonly property int openH: editing ? 40 + matches.length * 28 : 0
    // the settings view keeps the key, and the field open under it, in view
    readonly property real cursorY: active ? cursor * 34 : -1
    readonly property real cursorH: 34 + openH

    implicitHeight: 9 * 34 + openH

    function setKey(i, id) {
        const list = [];
        for (let n = 0; n < 9; n++)
            list.push(n === i ? id : (ids[n] ?? ""));
        RinneConfig.set("favourites", list);
    }

    function start() {
        query = "";
        match = 0;
        editing = true;
    }

    function stop() {
        editing = false;
        refocus();
    }

    function take(p) {
        if (p)
            setKey(cursor, p.id);
        stop();
    }

    function key(event) {
        const k = event.key;
        if (k === Qt.Key_Up && cursor > 0) {
            cursor--;
            return true;
        }
        if (k === Qt.Key_Down && cursor < 8) {
            cursor++;
            return true;
        }
        if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Space) {
            start();
            return true;
        }
        if (k === Qt.Key_Delete || k === Qt.Key_Backspace) {
            setKey(cursor, "");
            return true;
        }
        return false;
    }

    onActiveChanged: if (!active && editing) stop()

    Column {
        width: parent.width

        Repeater {
            model: 9

            Column {
                id: line

                required property int index
                readonly property var pattern: Catalogue.pattern(favs.ids[index] ?? "")
                readonly property bool under: favs.active && favs.cursor === index

                width: favs.width

                Item {
                    width: favs.width
                    height: 34

                    Rectangle {
                        anchors.fill: parent
                        color: line.under ? Theme.surface : "transparent"

                        Behavior on color {
                            ColorAnimation { duration: Anim.hover }
                        }
                    }
                    Text {
                        x: 12
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: String(line.index + 1)
                        font.family: Theme.fontMono
                        font.pixelSize: 12
                        color: Theme.accent
                    }
                    Text {
                        x: 36
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: line.pattern.name ?? "nothing"
                        font.family: Theme.fontUi
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: line.pattern.name ? Theme.text : Theme.muted
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: line.under && !favs.editing ? "↵ change  ·  Del empty" : (line.pattern.group ?? "")
                        font.family: Theme.fontMono
                        font.pixelSize: 10
                        color: Theme.muted
                    }

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        onTapped: {
                            favs.picked();
                            favs.cursor = line.index;
                            favs.start();
                        }
                    }
                }

                // the field, under the key being changed: patterns found by name
                Loader {
                    active: favs.editing && favs.cursor === line.index
                    width: favs.width
                    onLoaded: item.focusInput()

                    sourceComponent: Column {
                        function focusInput() {
                            field.focusInput();
                        }

                        width: favs.width

                        SearchField {
                            id: field

                            width: favs.width
                            height: 40
                            placeholder: "A pattern for " + (favs.cursor + 1) + ": its name"
                            onTextChanged: {
                                favs.query = text;
                                favs.match = 0;
                            }
                            onMoved: (dx, dy) => {
                                if (dy !== 0 && favs.matches.length > 0)
                                    favs.match = (favs.match + dy + favs.matches.length) % favs.matches.length;
                            }
                            onAccepted: favs.take(favs.matches[favs.match])
                            onCancelled: favs.stop()
                        }

                        Repeater {
                            model: favs.matches

                            Item {
                                id: found

                                required property var modelData
                                required property int index

                                width: favs.width
                                height: 28

                                Rectangle {
                                    anchors.fill: parent
                                    color: found.index === favs.match ? Theme.surface : "transparent"
                                }
                                Text {
                                    x: 36
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: found.modelData.name
                                    font.family: Theme.fontUi
                                    font.pixelSize: 12
                                    color: found.index === favs.match ? Theme.text : Theme.muted
                                }
                                Text {
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: found.modelData.family
                                    font.family: Theme.fontMono
                                    font.pixelSize: 10
                                    color: Theme.muted
                                }
                                TapHandler {
                                    onTapped: favs.take(found.modelData)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
