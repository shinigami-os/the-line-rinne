import QtQuick
import TheLine.Rinne
import TheLine.Ui

// The editor on one screen (hook "overlay", on the line's surface, under the tiles): the world drawn opaque over the
// windows, with its grid, the ghost of the armed pattern, the selection, and one line of hints. Every click of the
// screen is the editor's while it is open here; the keyboard comes through the shell's one grab over its screens.
//   left drag   draw (a drag that starts on a live cell erases); with SHIFT it erases, with CTRL it selects
//   left click  with a pattern armed: stamp it (it stays armed)
//   right       the compass: held, release on a pattern to arm it; clicked, it stays open and a click picks
//   middle click flip the armed pattern    wheel  turn it (with the compass open: slide its ruler)
// The compass also opens here from the bare desktop (RinneWallpaper's right button), over the windows.
// The idle corruption (PLAN 12.4) is drawn here too, under everything else, and takes no input: the pointer and the
// keys still reach the windows, and that input is what ends it.
Item {
    id: root

    property var shell
    property string screenName

    readonly property bool here: RinneEditor.open && RinneEditor.screens.includes(screenName)
    readonly property bool compassHere: RinneEditor.compass?.screen === screenName
    // (not while the right button is held on the bare desktop: taking the clicks, or the keyboard through the shell's
    // grab, would move the pointer here in the middle of the press, and its release would be lost)
    readonly property bool heldOnDesktop: RinneEditor.compassHeld && RinneEditor.compassFromDesktop
    readonly property bool wantsInput: here || (compassHere && !heldOnDesktop)
    readonly property bool wantsKeys: here || (compassHere && !heldOnDesktop)
    readonly property real cell: Rinne.cell
    readonly property var pointerHere: RinneEditor.pointer?.screen === screenName ? RinneEditor.pointer : null

    // (the corruption's count, not its view's `visible`: that one reads false while this item is hidden)
    visible: here || compassHere || blockCount > 0

    onHereChanged: if (here) keys.forceActiveFocus()
    onCompassHereChanged: {
        if (!compassHere)
            return;
        keys.forceActiveFocus();
        // opened in the screen's middle (x < 0): the pointer starts there, in the dead zone
        if (RinneEditor.compass.x < 0)
            RinneEditor.compassPointer = Qt.point(width / 2, height / 2);
    }

    Connections {
        target: root.shell ?? null

        function onKeysLost() {
            RinneEditor.close();
        }
    }

    // ------------------------------------------------------------------ the idle corruption
    // Blocks of the world break through the windows: grid-aligned, wide and short (4 to 48 cells by 1 to 6), hard edges,
    // one in ten showing the world some cells away (a tear). Their cover grows as (t / 45)^3, up to 70 % of the screen at
    // the dim; at the dim the picture holds; on any input they go, the last first, in 250 ms (at once with reduced
    // motion, or when the lock or the editor comes).
    readonly property bool corrupting: RinneEditor.corruptSince > 0 && !here && !compassHere && Rinne.groupOf(screenName) >= 0
    property var blocks: []      // [x, y, w, h], in the order they came
    property int blockCount: 0
    property var cover: null     // one byte per cell of the screen: shown by some block
    property int covered: 0
    property int cols: 0
    property int rows: 0
    property int unwindStep: 1

    function resetCorruption() {
        blocks = [];
        blockCount = 0;
        cover = null;
        covered = 0;
        corrupt.clearMask();
    }

    function addBlock() {
        const w = 4 + Math.floor(Math.random() * 45), h = 1 + Math.floor(Math.random() * 6);
        const x = Math.floor(Math.random() * Math.max(1, cols - w + 1));
        const y = Math.floor(Math.random() * Math.max(1, rows - h + 1));
        corrupt.setBlock(x, y, w, h, Math.random() < 0.1 ? 1 + Math.floor(Math.random() * 8) : 0);
        for (let r = y; r < Math.min(rows, y + h); r++) {
            for (let c = x; c < Math.min(cols, x + w); c++) {
                if (!cover[r * cols + c]) {
                    cover[r * cols + c] = 1;
                    covered++;
                }
            }
        }
        blocks.push([x, y, w, h]);
    }

    onCorruptingChanged: {
        if (corrupting) {
            const last = Rinne.cellAt(screenName, width - 1, height - 1);
            resetCorruption();
            cols = Math.max(1, last.x + 1);
            rows = Math.max(1, last.y + 1);
            cover = new Uint8Array(cols * rows);
        } else if (!RinneEditor.corruptEnding || Anim.reduce) {
            resetCorruption();
        } else {
            unwindStep = Math.max(1, Math.ceil(blocks.length * 16 / 250));
        }
    }

    Timer {
        interval: 100
        repeat: true
        running: root.corrupting && !RinneEditor.corruptFrozen
        onTriggered: {
            const t = Math.min(45, (Date.now() - RinneEditor.corruptSince) / 1000);
            const target = 0.7 * Math.pow(t / 45, 3) * root.cols * root.rows;
            for (let n = 0; n < 60 && root.covered < target; n++)
                root.addBlock();
            root.blockCount = root.blocks.length;
        }
    }
    Timer {
        interval: 16
        repeat: true
        running: !root.corrupting && root.blockCount > 0
        onTriggered: {
            for (let i = 0; i < root.unwindStep && root.blocks.length > 0; i++) {
                const b = root.blocks.pop();
                corrupt.setBlock(b[0], b[1], b[2], b[3], -1);
            }
            root.blockCount = root.blocks.length;
            if (root.blockCount === 0)
                root.resetCorruption();
        }
    }

    RinneView {
        id: corrupt
        anchors.fill: parent
        visible: root.blockCount > 0
        masked: true
        screen: root.screenName
        drawing: root.corrupting ? !RinneEditor.corruptFrozen : root.blockCount > 0
        gap: RinneConfig.gap
        grid: RinneConfig.grid
        backgroundColor: "#000000"
        aliveColor: RinneConfig.look.alive
        bornColor: RinneConfig.look.born
        trailColor: RinneConfig.look.trail
        gridColor: RinneConfig.look.grid
    }

    // ------------------------------------------------------------------ the editor
    Rectangle {
        anchors.fill: parent
        visible: root.here
        color: "#000000"
    }

    RinneView {
        anchors.fill: parent
        visible: root.here
        screen: root.screenName
        drawing: root.here
        gap: Math.max(1, RinneConfig.gap)
        grid: true
        backgroundColor: "#000000"
        aliveColor: RinneConfig.look.alive
        bornColor: RinneConfig.look.born
        trailColor: RinneConfig.look.trail
        gridColor: RinneConfig.look.grid
    }

    // the cell under the pointer, when nothing is armed
    Rectangle {
        visible: root.pointerHere !== null && !RinneEditor.armed
        readonly property point at: root.pointerHere ? Rinne.pointOf(root.screenName, root.pointerHere.x, root.pointerHere.y) : Qt.point(0, 0)
        x: at.x
        y: at.y
        width: root.cell
        height: root.cell
        color: "transparent"
        border.width: 1
        border.color: Theme.borderStrong
    }

    // the armed pattern, centred on the pointer's cell, where a click would stamp it
    PatternImage {
        visible: root.pointerHere !== null && RinneEditor.armed !== null
        pattern: RinneEditor.armed?.rle ?? ""
        symmetry: RinneEditor.symmetry
        cell: root.cell
        color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.6)
        readonly property point at: root.pointerHere
            ? Rinne.pointOf(root.screenName, root.pointerHere.x - Math.floor(cols / 2), root.pointerHere.y - Math.floor(rows / 2))
            : Qt.point(0, 0)
        x: at.x
        y: at.y
        width: cols * root.cell
        height: rows * root.cell
    }

    // the selection
    Rectangle {
        readonly property var sel: RinneEditor.selection?.screen === root.screenName ? RinneEditor.selection : null
        readonly property point at: sel ? Rinne.pointOf(root.screenName, sel.x, sel.y) : Qt.point(0, 0)
        visible: sel !== null
        x: at.x
        y: at.y
        width: (sel?.w ?? 0) * root.cell
        height: (sel?.h ?? 0) * root.cell
        color: "transparent"
        border.width: 1
        border.color: Theme.accent
    }

    MouseArea {
        id: mouse

        property bool selecting: false
        property point from

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        enabled: root.here || root.compassHere

        function cellOf(m) {
            return Rinne.cellAt(root.screenName, m.x, m.y);
        }

        onPositionChanged: m => {
            if (root.compassHere) {
                RinneEditor.compassPointer = Qt.point(m.x, m.y);
                return;
            }
            const c = cellOf(m);
            RinneEditor.pointer = { screen: root.screenName, x: c.x, y: c.y };
            if (!(pressedButtons & Qt.LeftButton))
                return;
            if (selecting)
                RinneEditor.selection = {
                    screen: root.screenName, x: Math.min(from.x, c.x), y: Math.min(from.y, c.y),
                    w: Math.abs(c.x - from.x) + 1, h: Math.abs(c.y - from.y) + 1
                };
            else if (!RinneEditor.armed)
                RinneEditor.strokeTo(c.x, c.y);
        }
        onExited: if (RinneEditor.pointer?.screen === root.screenName) RinneEditor.pointer = null
        onPressed: m => {
            keys.forceActiveFocus();
            if (root.compassHere) {
                RinneEditor.compassPointer = Qt.point(m.x, m.y);
                RinneEditor.compassPicked(compass.release());
                return;
            }
            const c = cellOf(m);
            if (m.button === Qt.RightButton) {
                RinneEditor.compassOpen(root.screenName, m.x, m.y, true);
            } else if (m.button === Qt.MiddleButton) {
                if (RinneEditor.armed)
                    RinneEditor.flip();
            } else if (RinneEditor.armed) {
                RinneEditor.stamp(root.screenName, c.x, c.y);
            } else if (m.modifiers & Qt.ControlModifier) {
                selecting = true;
                from = c;
                RinneEditor.selection = { screen: root.screenName, x: c.x, y: c.y, w: 1, h: 1 };
            } else {
                RinneEditor.selection = null;
                RinneEditor.strokeStart(root.screenName, c.x, c.y, (m.modifiers & Qt.ShiftModifier) !== 0);
            }
        }
        onReleased: m => {
            if (m.button === Qt.RightButton) {
                RinneEditor.compassUp();
                return;
            }
            selecting = false;
            RinneEditor.strokeEnd();
        }
        onWheel: w => {
            if (root.compassHere)
                compass.scroll(w.angleDelta.y > 0 ? -1 : 1);
            else if (RinneEditor.armed)
                RinneEditor.turn(w.angleDelta.y > 0 ? -1 : 1);
        }
    }

    Connections {
        target: RinneEditor

        function onCompassRelease() {
            if (root.compassHere)
                RinneEditor.compassPicked(compass.release());
        }
        function onCompassScroll(by) {
            if (root.compassHere)
                compass.scroll(by);
        }
    }

    Compass {
        id: compass
        anchors.fill: parent
        shown: root.compassHere
        pointer: RinneEditor.compassPointer
        world: root.compassHere ? Rinne.worldSize(root.screenName) : Qt.size(0, 0)
        // (held from the bare desktop, the press keeps the pointer on the wallpaper)
        hovered: mouse.containsMouse || root.heldOnDesktop
        cx: (RinneEditor.compass?.x ?? -1) < 0 ? width / 2 : RinneEditor.compass.x
        cy: (RinneEditor.compass?.y ?? -1) < 0 ? height / 2 : RinneEditor.compass.y
    }

    Item {
        id: keys
        Keys.onPressed: event => event.accepted = RinneEditor.key(event, root.screenName)
        Keys.onReleased: event => RinneEditor.keyUp(event)
    }

    // C held: a line fills under the hints for a second, then the world is cleared
    Rectangle {
        id: hold
        x: hints.x
        y: hints.y + hints.height + 6
        height: 1
        color: Theme.accent
        width: 0
        visible: root.here && RinneEditor.clearing && root.screenName === (RinneEditor.pointer?.screen ?? RinneEditor.keyScreen)

        NumberAnimation on width {
            running: hold.visible
            from: 0
            to: hints.width
            duration: 1000
            onFinished: if (RinneEditor.clearing) RinneEditor.cleared()
        }
    }

    // One line of hints, bottom left, or the field being typed in.
    Text {
        id: hints
        visible: root.here
        x: 16
        y: parent.height - 36
        textFormat: Text.PlainText
        font.family: Theme.fontMono
        font.pixelSize: 11
        color: RinneEditor.typing || RinneEditor.naming ? Theme.text : Theme.muted
        text: RinneEditor.typing ? "› " + RinneEditor.text + "▏   " + RinneEditor.textStyle + " (Tab)   Enter arm   Esc"
            : RinneEditor.naming ? "save as › " + RinneEditor.name + "▏   Enter save   Esc"
            : RinneEditor.armed ? RinneEditor.armed.name + "   click stamp   R turn   F flip   Esc drop"
            : RinneEditor.selection ? RinneEditor.selection.w + " × " + RinneEditor.selection.h + " selected   Del clear   Ctrl+X cut   Ctrl+C copy   Enter pick up   M move   X soup   Ctrl+S save   Esc"
            : "Rinne   " + (RinneEditor.seenPlaying ? "playing" : "paused") + "   Space play   N step   Right patterns   1-9 favourites   T text   Ctrl drag select   Ctrl+Z undo   Esc leave"
    }
}
