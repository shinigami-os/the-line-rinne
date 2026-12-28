import QtQuick
import TheLine.Rinne
import TheLine.Ui

// The pattern picker. A hairline square around the point it opens at, the eight families on its corners and edge
// midpoints (north first, clockwise: Catalogue.families), each with a 1 px spoke, its emblem (its first classic, else its
// first pattern, in 2 px cells at most) and its name. Inside the square the pointer's direction picks a family (beyond a 16 px dead zone); pushing out
// of the square, or resting 250 ms, draws its ruler. Every ruler lies outside the square, so the pointer reaches it
// without crossing the square: east and west run outward from their point, the corners outward from theirs, north and
// south hang above and below the square from a short stem. The patterns hang under the line on ticks, the accent marker
// over the one under the pointer, the sub-groups ("p2", "c/4") marked where they start; the line is as long as its
// patterns, and carries the family's name over its start (and which of them show, when not all do). A pattern bigger
// than the world (`world`, either way round) is dimmed, with its size. Only the slots in view, and one on each side,
// are built: a family holds a few hundred patterns. While a ruler is out the families' names and emblems step back (the
// spokes stay, the chosen one lit). Back inside the square, or resting 250 ms on another family outside, changes the
// family.
// What is typed (`query`) narrows the ruler out to what it matches, the closest first; with no ruler out, or nothing like
// it in that family, the matches of every family hang on it (on the south one when none is out), labelled by family.
// The pattern marked has a card under it: its name in full, its size and what is said about it.
// Only The Line's forms: hairlines, square ends, the accent marker; no circle, no rounded corner.
//   pointer   where the pointer is (item px); the owner moves it
//   world     the size of the world in cells (0 x 0: unknown)
//   hovered   the pointer is on this screen (off it, `pointer` stays where it left, and the ruler stops sliding)
//   release() the pattern under the pointer, or null (the dead zone, off the ruler)
//   chosen()  the pattern marked, by the pointer or by the keys (typing, along()), or null
Item {
    id: root

    property real cx
    property real cy
    property point pointer
    property size world: Qt.size(0, 0)
    property bool hovered: true
    property bool shown: false
    property string query: ""
    readonly property alias card: card   // for the tests

    readonly property int size: Theme.u(192)
    readonly property real half: size / 2
    readonly property var families: Catalogue.families
    readonly property var dirs: [[0, -1], [1, -1], [1, 0], [1, 1], [0, 1], [-1, 1], [-1, 0], [-1, -1]]
    readonly property int pitch: Theme.u(96)
    readonly property int thumbW: Theme.u(72)
    readonly property int thumbH: Theme.u(48)
    readonly property int hang: Theme.u(14)
    readonly property int nameH: Theme.u(18)
    readonly property int block: hang + thumbH + nameH   // a ruler's height under its line
    // The square stays inside the item, with room for the names and the north and south rulers.
    readonly property real ox: Math.round(Math.max(half + Theme.u(150), Math.min(width - half - Theme.u(150), cx)))
    readonly property real oy: Math.round(Math.max(half + block + Theme.u(50), Math.min(height - half - block - Theme.u(50), cy)))

    // the family the pointer points at, -1 in the dead zone; inside the square or out of it
    readonly property int family: {
        const dx = pointer.x - ox, dy = pointer.y - oy;
        if (Math.hypot(dx, dy) < 16)
            return -1;
        return Math.round(((Math.atan2(dx, -dy) * 180 / Math.PI + 360) % 360) / 45) % 8;
    }
    readonly property bool outside: Math.max(Math.abs(pointer.x - ox), Math.abs(pointer.y - oy)) > half

    // ------------------------------------------------------------------ the ruler: of `rulerFamily`, or of a search
    property int rulerFamily: -1
    property int first: 0
    readonly property var patterns: query !== "" ? Catalogue.search(query, families[rulerFamily]?.id ?? "")
        : rulerFamily >= 0 ? (families[rulerFamily]?.patterns ?? []) : []
    readonly property bool everywhere: query !== "" && (rulerFamily < 0 || patterns.length === 0
        || patterns[0].family !== families[rulerFamily].id)
    readonly property int inAll: query !== "" && !everywhere ? Catalogue.search(query).length : 0
    // the point it hangs from, -1 when none is out
    readonly property int place: rulerFamily >= 0 ? rulerFamily : query !== "" ? 4 : -1
    readonly property bool vertical: place >= 0 && dirs[place][0] === 0
    readonly property point at: place >= 0 ? Qt.point(ox + dirs[place][0] * half, oy + dirs[place][1] * half) : Qt.point(ox, oy)
    readonly property real lineY: place === 0 ? oy - half - Theme.u(18) - block
        : place === 4 ? oy + half + Theme.u(36) : at.y
    function startOn(s) {
        return vertical ? at.x - s * pitch / 2 : at.x + s * Theme.u(16);
    }
    function slotsOn(s) {
        return Math.floor((s > 0 ? width - Theme.u(24) - startOn(s) : startOn(s) - Theme.u(24)) / pitch);
    }
    // the family's own side (east, west, corners), for north and south the one with more room; the other side when that
    // one holds fewer than three
    readonly property int preferred: place < 0 ? 1 : !vertical ? dirs[place][0] : at.x > width / 2 ? -1 : 1
    readonly property int side: slotsOn(preferred) >= 3 ? preferred : -preferred
    readonly property real startX: startOn(side)
    readonly property int room: Math.max(1, slotsOn(side))
    readonly property int count: Math.max(0, Math.min(room, patterns.length - first))
    readonly property real along: (pointer.x - startX) * side
    readonly property int slot: Math.max(0, Math.min(count - 1, Math.floor(along / pitch)))
    readonly property bool onRuler: place >= 0 && count > 0 && along > -Theme.u(28) && along < count * pitch + Theme.u(28)
        && pointer.y > lineY - Theme.u(30) && pointer.y < lineY + block + Theme.u(20)
    // The pattern marked, -1 for none: the one under the pointer, or the one the keys are on, whichever moved last.
    property bool byKeys: false
    property int mark: 0
    readonly property int index: count === 0 ? -1 : byKeys ? Math.min(mark, patterns.length - 1) : onRuler ? first + slot : -1

    function release() {
        return onRuler ? patterns[first + slot] : null;
    }
    function chosen() {
        return index >= 0 ? patterns[index] : null;
    }

    // the wheel: one pattern along (`by` +1 or -1)
    function scroll(by) {
        if (patterns.length === 0)
            return;
        first = Math.max(0, Math.min(Math.max(0, patterns.length - room), first + by));
        mark = Math.max(first, Math.min(first + room - 1, mark));
    }

    // the arrow keys: the mark one to the right on the screen (`by` +1), or to the left (-1), kept in view
    function step(by) {
        if (patterns.length === 0)
            return;
        mark = Math.max(0, Math.min(patterns.length - 1, index >= 0 ? index + by * side : first));
        byKeys = true;
        first = Math.max(mark - room + 1, Math.min(first, mark));
    }

    onQueryChanged: byKeys = query !== ""
    onPatternsChanged: first = mark = 0

    // what stands over a slot where it changes: its sub-group, or its family when they are mixed
    function labelOf(p) {
        return everywhere ? (families.find(f => f.id === p?.family)?.name ?? "").split(" & ")[0] : p?.group ?? "";
    }

    // Which family is out. Inside the square: the one pointed at, once the pointer rests or pushes out. Outside, off the
    // ruler: pushing out opens the pointed family; resting on another one changes to it.
    property int pending: -1
    function track() {
        if (!shown || onRuler) {
            pending = -1;
            byKeys = byKeys && !onRuler;
            if (onRuler)
                mark = first + slot;
            return;
        }
        byKeys = byKeys || query !== "";   // off the ruler, a search keeps its mark
        if (!outside) {
            if (family !== rulerFamily)
                rulerFamily = -1;
            if (family !== pending) {
                pending = family;
                rest.restart();
            }
            return;
        }
        if (rulerFamily < 0 && query === "") {
            rulerFamily = family;
            pending = -1;
        } else if (family >= 0 && family !== rulerFamily && family !== pending) {
            pending = family;
            rest.restart();
        }
    }
    // (once the bindings that read the pointer have caught up: `family` and `outside` are read in there)
    onPointerChanged: Qt.callLater(track)

    Timer {
        id: rest
        interval: Anim.reduce ? 0 : 250
        onTriggered: {
            if (root.pending >= 0 && !root.onRuler)
                root.rulerFamily = root.pending;
            root.pending = -1;
        }
    }

    onShownChanged: {
        rulerFamily = -1;
        pending = -1;
        first = 0;
    }
    onPlaceChanged: {
        hung = 0;
        hanging.stop();
        if (place >= 0) {
            draw.restart();
            hangAfter.restart();
        }
    }

    // The pointer resting on the last slot shown (or the first, with more before it): the ruler slides along, faster
    // the longer it rests.
    Timer {
        readonly property int way: root.slot >= root.room - 1 && root.first + root.room < root.patterns.length ? 1
            : root.slot === 0 && root.first > 0 && root.along < root.pitch / 3 ? -1 : 0
        property int steps: 0
        running: root.shown && root.hovered && root.onRuler && way !== 0
        interval: Anim.reduce ? 120 : steps < 3 ? 260 : steps < 10 ? 130 : 60
        repeat: true
        onRunningChanged: steps = 0
        onTriggered: {
            root.scroll(way);
            ++steps;
        }
    }

    visible: shown || opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity {
        NumberAnimation { duration: root.shown ? 0 : Anim.exitFade }
    }

    // Everything comes in from the centre: the square, then the spokes, then the families one after another.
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

    // the square, opening from its centre, and its centre
    Rectangle {
        readonly property real s: root.size * (0.85 + 0.15 * root.reach)
        x: root.ox - s / 2
        y: root.oy - s / 2
        width: s
        height: s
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
            readonly property bool chosen: root.everywhere ? root.patterns.some(p => p.family === modelData.id)
                : root.rulerFamily >= 0 ? root.rulerFamily === index : root.family === index
            readonly property real length: root.half * Math.hypot(dir[0], dir[1])
            readonly property real px: root.ox + dir[0] * root.half
            readonly property real py: root.oy + dir[1] * root.half
            readonly property var emblem: modelData.patterns.find(p => p.id.startsWith("classics/")) ?? modelData.patterns[0] ?? null

            // arrives after the spokes, one family after another round the compass
            property bool arrived: false
            Timer {
                running: root.shown
                interval: Anim.itemStart + point.index * Anim.stagger
                onTriggered: point.arrived = true
            }
            Connections {
                target: root

                function onShownChanged() {
                    if (!root.shown)
                        point.arrived = false;
                }
            }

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

                Behavior on color {
                    ColorAnimation { duration: Anim.hover }
                }
            }

            // the emblem, just outside the point, and the name beyond it (stepping back while a ruler is out)
            Item {
                opacity: point.arrived && root.place < 0 ? 1 : 0
                transform: Translate {
                    x: point.arrived ? 0 : -point.dir[0] * 6
                    y: point.arrived ? 0 : -point.dir[1] * 6

                    Behavior on x {
                        NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
                    }
                }
                Behavior on opacity {
                    NumberAnimation { duration: Anim.base }
                }

                PatternImage {
                    readonly property int box: Theme.u(28)
                    x: point.px + point.dir[0] * Theme.u(22) - box / 2
                    y: point.py + point.dir[1] * Theme.u(22) - box / 2
                    width: box
                    height: box
                    cell: Math.min(2, box / Math.max(1, cols, rows))
                    pattern: point.emblem?.rle ?? ""
                    color: point.chosen ? Theme.text : Theme.muted
                }
                Text {
                    readonly property real ax: point.px + point.dir[0] * Theme.u(42)
                    readonly property real ay: point.py + point.dir[1] * Theme.u(42)
                    x: point.dir[0] > 0 ? ax : point.dir[0] < 0 ? ax - implicitWidth : ax - implicitWidth / 2
                    y: ay - implicitHeight / 2 + point.dir[1] * Theme.u(4)
                    textFormat: Text.PlainText
                    text: point.modelData.name + (point.modelData.patterns.length === 0 ? "  ·  none yet" : "")
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.u(11)
                    color: point.chosen ? Theme.text : Theme.muted
                    style: Text.Outline   // (the names stay readable over the cells)
                    styleColor: "#000000"

                    Behavior on color {
                        ColorAnimation { duration: Anim.hover }
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------------ the ruler
    // It draws from the family's point (north and south: their stem first), then its patterns hang in one by one.
    property real drawn: 0
    NumberAnimation {
        id: draw
        target: root
        property: "drawn"
        from: 0
        to: 1
        duration: Math.round(Anim.panel * 1.4)
        easing.type: Anim.easing
    }

    // how many slots hang, one after another once the line is mostly drawn (all of them past 10)
    property int hung: 0
    Timer {
        id: hangAfter
        interval: Math.round(Anim.panel * 0.9)
        onTriggered: hanging.start()
    }
    Timer {
        id: hanging
        interval: Math.max(1, Anim.stagger)
        repeat: true
        onTriggered: {
            if (++root.hung > 10)
                stop();
        }
    }

    Item {
        id: ruler
        visible: root.place >= 0 && (root.count > 0 || root.query !== "")

        // north and south: the stem from the point to the line, drawn first
        readonly property real stem: root.vertical ? Math.min(1, root.drawn / 0.3) : 1
        readonly property real run: root.vertical ? Math.max(0, (root.drawn - 0.3) / 0.7) : root.drawn
        Rectangle {
            visible: root.vertical
            readonly property real full: Math.abs(root.at.y - root.lineY)
            x: root.at.x
            y: root.place === 0 ? root.at.y - full * ruler.stem : root.at.y
            width: 1
            height: full * ruler.stem
            color: Theme.borderStrong
        }

        // the family's name over the ruler's start, as the lanes of SUPER+T carry theirs; what is typed; how many
        Row {
            x: root.side > 0 ? root.at.x : root.at.x - width
            y: root.lineY - Theme.u(30)
            spacing: Theme.u(10)
            opacity: ruler.run

            component Part: Text {
                textFormat: Text.PlainText
                font.family: Theme.fontMono
                font.pixelSize: Theme.u(9)
                font.letterSpacing: 1
                color: Theme.muted
                style: Text.Outline
                styleColor: "#000000"
            }

            Part {
                text: root.everywhere ? "EVERY FAMILY" : (root.families[root.rulerFamily]?.name ?? "").toUpperCase()
            }
            Part {
                visible: root.query !== ""
                text: "›  " + root.query + "▏"
                color: Theme.text
            }
            Part {
                text: "·  " + (root.patterns.length === 0 ? "none"
                    : (root.count < root.patterns.length ? (root.first + 1) + "–" + (root.first + root.count) + " of " : "")
                        + root.patterns.length)
                    + (root.inAll > root.patterns.length ? "  ·  " + root.inAll + " in every family" : "")
            }
        }

        // the line, from the point to the last pattern shown
        Rectangle {
            readonly property real end: root.startX + root.side * (root.count * root.pitch - root.pitch / 2)
            readonly property real full: root.count > 0 ? Math.abs(end - root.at.x) : 0
            readonly property real grown: full * ruler.run
            x: root.side > 0 ? root.at.x : root.at.x - grown
            y: root.lineY
            width: grown
            height: 1
            color: Theme.borderStrong
        }

        Repeater {
            model: root.patterns

            Item {
                id: slot

                required property var modelData
                required property int index
                readonly property bool inView: index >= root.first && index < root.first + root.count
                readonly property bool under: index === root.index
                readonly property string label: root.labelOf(modelData)
                // a sub-group starts here, or is already under way at the first slot shown
                readonly property bool groupStart: label !== ""
                    && (index === 0 || index === root.first || root.labelOf(root.patterns[index - 1]) !== label)
                readonly property real centre: root.startX + root.side * ((index - root.first) * root.pitch + root.pitch / 2)
                readonly property bool hung: index - root.first < root.hung || root.hung > 10
                readonly property int w: modelData.width ?? 0
                readonly property int h: modelData.height ?? 0
                readonly property bool tooBig: root.world.width > 0
                    && !(w <= root.world.width && h <= root.world.height) && !(h <= root.world.width && w <= root.world.height)

                x: centre - root.thumbW / 2
                y: root.lineY
                width: root.thumbW
                height: root.block
                visible: inView
                Behavior on x {
                    NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
                }

                Loader {
                    active: slot.index >= root.first - 1 && slot.index <= root.first + root.count
                    anchors.fill: parent
                    opacity: slot.hung ? 1 : 0
                    Behavior on opacity {
                        NumberAnimation { duration: Anim.base }
                    }
                    transform: Translate {
                        y: slot.hung ? 0 : -6

                        Behavior on y {
                            NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
                        }
                    }

                    sourceComponent: Item {
                        // its sub-group's label on the line
                        Text {
                            visible: slot.groupStart
                            x: root.thumbW / 2 - implicitWidth / 2
                            y: -implicitHeight - Theme.u(4)
                            textFormat: Text.PlainText
                            text: slot.label
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.u(9)
                            color: Theme.muted
                            style: Text.Outline
                            styleColor: "#000000"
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

                            Behavior on border.color {
                                ColorAnimation { duration: Anim.hover }
                            }

                            PatternImage {
                                anchors.fill: parent
                                anchors.margins: Theme.u(5)
                                opacity: slot.tooBig ? 0.35 : 1
                                pattern: slot.modelData.rle
                                color: slot.under ? Theme.text : Theme.muted
                            }
                            // bigger than the world: its size
                            Text {
                                visible: slot.tooBig
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: Theme.u(3)
                                textFormat: Text.PlainText
                                text: slot.w + "×" + slot.h
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.u(8)
                                color: Theme.text
                            }
                        }
                        Text {
                            y: root.hang + root.thumbH + Theme.u(4)
                            width: root.thumbW
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: slot.modelData.name
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.u(9)
                            color: slot.under ? Theme.text : Theme.muted
                            style: Text.Outline
                            styleColor: "#000000"
                            opacity: slot.tooBig ? 0.5 : 1
                        }
                    }
                }
            }
        }

        // the marker over the one marked: the 14 x 3 accent bar of the workspace marker, sliding along
        readonly property real markX: root.startX + root.side * ((Math.max(0, root.index) - root.first) * root.pitch + root.pitch / 2)
        Rectangle {
            visible: root.index >= 0
            x: ruler.markX - 7
            y: root.lineY - 1
            width: 14
            height: 3
            color: Theme.accent

            Behavior on x {
                NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
            }
        }

        // The card of the one marked: outside the ruler (over the north one, under the others), on its other side when
        // the screen's edge is too near.
        Rectangle {
            id: card

            readonly property var pattern: root.index >= 0 ? root.patterns[root.index] ?? null : null
            readonly property string about: pattern?.about ?? ""
            readonly property int pad: Theme.u(9)
            readonly property real over: root.lineY - Theme.u(38) - height
            readonly property real below: root.lineY + root.block + Theme.u(10)
            readonly property bool roomBelow: below + height <= root.height - Theme.u(8)

            visible: pattern !== null && ruler.run > 0.9
            x: Math.max(Theme.u(24), Math.min(root.width - width - Theme.u(24),
                ruler.markX - (root.side > 0 ? root.thumbW / 2 : width - root.thumbW / 2)))
            y: root.place === 0 ? (over >= Theme.u(8) ? over : below) : roomBelow ? below : over
            width: Math.max(name.implicitWidth, facts.implicitWidth, said.visible ? said.width : 0) + 2 * pad
            height: lines.height + 2 * pad
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            Behavior on x {
                NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
            }

            Column {
                id: lines
                x: card.pad
                y: card.pad
                spacing: Theme.u(4)

                Text {
                    id: name
                    textFormat: Text.PlainText
                    text: card.pattern?.name ?? ""
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.u(11)
                    color: Theme.text
                }
                Text {
                    id: facts
                    textFormat: Text.PlainText
                    text: [(card.pattern?.width ?? 0) + " × " + (card.pattern?.height ?? 0) + " cells", card.pattern?.group ?? ""]
                        .filter(t => t !== "").join("  ·  ")
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.u(9)
                    color: Theme.muted
                }
                Text {
                    id: said
                    visible: card.about !== ""
                    width: Math.min(Theme.u(340), whole.implicitWidth)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: card.about
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.u(10)
                    color: Theme.muted
                }
            }
            // its length on one line
            Text {
                id: whole
                visible: false
                textFormat: Text.PlainText
                text: card.about
                font: said.font
            }
        }
    }
}
