import QtQuick
import TheLine.Rinne
import TheLine.Ui

// The pattern picker. A hairline square around the point it opens at, the eight families on its corners and edge
// midpoints (north first, clockwise: Catalogue.families), each with a 1 px spoke, its emblem (its first pattern, in 2 px
// cells) and its name. The pointer's direction picks a family beyond a 16 px dead zone: its spoke turns accent, its name
// text. Pushing past the square, or resting on a family for 350 ms, draws its ruler: a 1 px line from the family's point
// towards the side with more room, the patterns hanging under it on ticks, the accent marker over the one under the
// pointer, the sub-groups ("p2", "c/4") marked on the line where they start. Only The Line's forms: hairlines, square
// ends, the accent marker; no circle, no rounded corner.
//   pointer   where the pointer is (item px); the owner moves it
//   release() the pattern under the marker, or null (the dead zone, off the ruler)
Item {
    id: root

    property real cx
    property real cy
    property point pointer
    property bool shown: false

    readonly property int size: Theme.u(192)
    readonly property real half: size / 2
    readonly property var families: Catalogue.families
    // The square stays inside the item, with room for the names.
    readonly property real ox: Math.round(Math.max(half + Theme.u(150), Math.min(width - half - Theme.u(150), cx)))
    readonly property real oy: Math.round(Math.max(half + Theme.u(70), Math.min(height - half - Theme.u(70), cy)))
    readonly property var dirs: [[0, -1], [1, -1], [1, 0], [1, 1], [0, 1], [-1, 1], [-1, 0], [-1, -1]]

    // the family pointed at, -1 in the dead zone
    readonly property int family: {
        const dx = pointer.x - ox, dy = pointer.y - oy;
        if (Math.hypot(dx, dy) < 16)
            return -1;
        const angle = (Math.atan2(dx, -dy) * 180 / Math.PI + 360) % 360;
        return Math.round(angle / 45) % 8;
    }
    readonly property real reachOut: Math.max(Math.abs(pointer.x - ox), Math.abs(pointer.y - oy))
    readonly property bool outside: reachOut > half
    // Back near the centre: a family can be picked again (an open ruler stays while the pointer travels to it).
    readonly property bool near: reachOut < half / 2

    // The ruler: the family whose patterns are out, and the one under the marker.
    property int rulerFamily: -1
    readonly property var patterns: rulerFamily >= 0 ? (families[rulerFamily]?.patterns ?? []) : []
    readonly property point anchor: rulerFamily >= 0
        ? Qt.point(ox + dirs[rulerFamily][0] * half, oy + dirs[rulerFamily][1] * half) : Qt.point(ox, oy)
    // The family's own side (east, west, the corners), or for north and south the side with more room; the other side
    // when that one holds fewer than three patterns.
    readonly property int preferred: rulerFamily < 0 ? 1 : dirs[rulerFamily][0] !== 0 ? dirs[rulerFamily][0] : anchor.x > width / 2 ? -1 : 1
    function slotsOn(s) {
        const start = ox + s * (half + Theme.u(28));
        return Math.floor((s > 0 ? width - Theme.u(24) - start : start - Theme.u(24)) / pitch);
    }
    readonly property int side: slotsOn(preferred) >= 3 ? preferred : -preferred
    readonly property real startX: ox + side * (half + Theme.u(28))
    readonly property int pitch: Theme.u(96)
    readonly property int thumbW: Theme.u(72)
    readonly property int thumbH: Theme.u(48)
    readonly property int hang: Theme.u(14)
    readonly property int room: Math.max(1, Math.floor((side > 0 ? width - Theme.u(24) - startX : startX - Theme.u(24)) / pitch))
    property int first: 0
    readonly property real along: (pointer.x - startX) * side
    readonly property int slot: Math.min(room - 1, Math.floor(Math.max(0, along) / pitch))
    readonly property int index: patterns.length === 0 ? -1 : Math.min(patterns.length - 1, first + slot)
    readonly property bool onRuler: rulerFamily >= 0 && (pointer.x - startX) * side > -Theme.u(28)
        && pointer.y > anchor.y - Theme.u(30) && pointer.y < anchor.y + hang + thumbH + Theme.u(36)

    function release() {
        return onRuler && index >= 0 ? patterns[index] : null;
    }

    // the wheel: one pattern along (`by` +1 or -1)
    function scroll(by) {
        if (patterns.length > 0)
            first = Math.max(0, Math.min(Math.max(0, patterns.length - room), first + by));
    }

    onShownChanged: {
        rulerFamily = -1;
        first = 0;
    }
    onFamilyChanged: {
        if (rulerFamily >= 0 && !near)
            return;
        rulerFamily = -1;
        rest.restart();
    }
    onNearChanged: if (near) rulerFamily = -1
    onOutsideChanged: if (outside && family >= 0 && rulerFamily < 0) rulerFamily = family
    onRulerFamilyChanged: first = 0

    // The pointer resting on the last slot shown (or the first, with more before it): the ruler slides along.
    Timer {
        readonly property int way: root.slot >= root.room - 1 && root.first + root.room < root.patterns.length ? 1
            : root.slot === 0 && root.first > 0 && root.along < root.pitch / 3 ? -1 : 0
        running: root.shown && root.onRuler && way !== 0
        interval: Anim.reduce ? 120 : 260
        repeat: true
        onTriggered: root.scroll(way)
    }

    Timer {
        id: rest
        interval: Anim.reduce ? 0 : 350
        onTriggered: if (root.family >= 0 && root.rulerFamily < 0) root.rulerFamily = root.family
    }

    visible: shown

    // Spokes draw out from the centre.
    property real reach: shown ? 1 : 0
    Behavior on reach {
        NumberAnimation { duration: Anim.panel; easing.type: Anim.easing }
    }

    // the screen behind it darkened, so the names read over any world
    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: 0.6 * root.reach
    }

    // the square, its centre
    Rectangle {
        x: root.ox - root.half
        y: root.oy - root.half
        width: root.size
        height: root.size
        color: "transparent"
        border.width: 1
        border.color: Theme.border
        opacity: root.reach
    }
    Rectangle {
        x: root.ox - 3
        y: root.oy - 3
        width: 6
        height: 6
        color: Theme.borderStrong
    }

    Repeater {
        model: root.families

        Item {
            id: point

            required property var modelData
            required property int index
            readonly property var dir: root.dirs[index]
            readonly property bool chosen: root.rulerFamily >= 0 ? root.rulerFamily === index : root.family === index
            readonly property real length: root.half * Math.hypot(dir[0], dir[1])
            readonly property real px: root.ox + dir[0] * root.half
            readonly property real py: root.oy + dir[1] * root.half
            readonly property var emblem: modelData.patterns[0] ?? null

            // the spoke, from the centre to the point
            Rectangle {
                x: root.ox
                y: root.oy
                width: point.length * root.reach
                height: 1
                antialiasing: true
                color: point.chosen ? Theme.accent : Theme.border
                transformOrigin: Item.TopLeft
                rotation: Math.atan2(point.dir[1], point.dir[0]) * 180 / Math.PI
            }

            // the emblem, just outside the point, and the name beyond it
            PatternImage {
                id: mark
                readonly property int box: Theme.u(28)
                x: point.px + point.dir[0] * Theme.u(22) - box / 2
                y: point.py + point.dir[1] * Theme.u(22) - box / 2
                width: box
                height: box
                cell: 2
                pattern: point.emblem?.rle ?? ""
                color: point.chosen ? Theme.text : Theme.muted
                opacity: root.reach
            }
            Text {
                readonly property real ax: point.px + point.dir[0] * Theme.u(42)
                readonly property real ay: point.py + point.dir[1] * Theme.u(42)
                x: point.dir[0] > 0 ? ax : point.dir[0] < 0 ? ax - implicitWidth : ax - implicitWidth / 2
                y: point.dir[1] > 0 ? ay - implicitHeight / 2 + Theme.u(4) : point.dir[1] < 0 ? ay - implicitHeight / 2 - Theme.u(4) : ay - implicitHeight / 2
                textFormat: Text.PlainText
                text: point.modelData.name + (point.modelData.patterns.length === 0 ? "  ·  none yet" : "")
                font.family: Theme.fontMono
                font.pixelSize: Theme.u(11)
                color: point.chosen ? Theme.text : Theme.muted
                opacity: root.reach
            }
        }
    }

    // The ruler.
    Item {
        id: ruler
        visible: root.rulerFamily >= 0
        readonly property real lineY: root.anchor.y
        readonly property real end: root.side > 0 ? root.width - Theme.u(24) : Theme.u(24)

        property real draw: visible ? 1 : 0
        Behavior on draw {
            NumberAnimation { duration: Math.round(Anim.panel * 1.6); easing.type: Anim.easing }
        }

        // the line, drawn from the family's point
        Rectangle {
            x: root.side > 0 ? root.anchor.x : root.anchor.x - width
            y: ruler.lineY
            width: Math.abs(ruler.end - root.anchor.x) * ruler.draw
            height: 1
            color: Theme.borderStrong
        }

        Repeater {
            model: root.patterns.slice(root.first, root.first + root.room)

            Item {
                id: slot

                required property var modelData
                required property int index
                readonly property int at: root.first + index
                readonly property bool under: at === root.index
                readonly property bool groupStart: (modelData.group ?? "") !== "" && (at === 0 || root.patterns[at - 1].group !== modelData.group)
                readonly property real centre: root.startX + root.side * (index * root.pitch + root.pitch / 2)

                x: centre - root.thumbW / 2
                y: ruler.lineY
                width: root.thumbW
                height: root.hang + root.thumbH + Theme.u(24)
                opacity: ruler.draw >= 1 ? 1 : 0
                Behavior on opacity {
                    SequentialAnimation {
                        PauseAnimation { duration: ruler.draw >= 1 ? Anim.itemStart + Math.min(8, slot.index) * Anim.stagger : 0 }
                        NumberAnimation { duration: Anim.base }
                    }
                }

                // a sub-group starts here: its label on the line
                Text {
                    visible: slot.groupStart
                    x: root.thumbW / 2 - implicitWidth / 2
                    y: -implicitHeight - Theme.u(4)
                    textFormat: Text.PlainText
                    text: slot.modelData.group ?? ""
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.u(9)
                    color: Theme.muted
                }

                // the tick it hangs from (accent under the marker)
                Rectangle {
                    x: root.thumbW / 2
                    width: 1
                    height: root.hang
                    color: slot.under ? Theme.accent : Theme.borderStrong
                }
                Rectangle {
                    y: root.hang
                    width: root.thumbW
                    height: root.thumbH
                    color: Theme.surface
                    border.width: 1
                    border.color: slot.under ? Theme.accent : Theme.border

                    PatternImage {
                        anchors.fill: parent
                        anchors.margins: Theme.u(5)
                        pattern: slot.modelData.rle
                        color: slot.under ? Theme.text : Theme.muted
                    }
                }
                Text {
                    y: root.hang + root.thumbH + Theme.u(5)
                    width: root.thumbW
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: slot.modelData.name
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.u(9)
                    color: slot.under ? Theme.text : Theme.muted
                }
            }
        }

        // the marker over the one under the pointer: the 14 x 3 accent bar of the workspace marker
        Rectangle {
            visible: root.index >= 0
            x: root.startX + root.side * ((root.index - root.first) * root.pitch + root.pitch / 2) - 7
            y: ruler.lineY - 1
            width: 14
            height: 3
            color: Theme.accent
        }
    }
}
