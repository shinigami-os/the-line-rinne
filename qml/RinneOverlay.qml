import QtQuick
import TheLine.Rinne
import TheLine.Ui

// The editor on one screen (hook "overlay", on the line's surface, under the tiles): the world drawn opaque over the
// windows, with its grid, the ghost of the armed pattern, the selection, and one line of hints. Every click of the
// screen is the editor's while it is open here; the keyboard comes through the shell's one grab over its screens.
//   left drag   draw (a drag that starts on a live cell erases); with SHIFT it erases, with CTRL it selects
//   left click  with a pattern armed: stamp it (it stays armed)
//   right       the compass: held, release on a pattern to arm it; clicked, it stays open and a click picks
//   middle drag move over the world; clicked, it flips the armed pattern
//   wheel       zoom at the pointer; with a pattern armed turn it (CTRL zooms); with the compass open slide its ruler
//   two fingers on a touchpad move over the world
// Zoomed or moved (RinneEditor.cameras), the whole world is drawn, with its edge and the outlines of its screens.
// The compass also opens here from the bare desktop (RinneWallpaper's right button), over the windows.
// The idle corruption is drawn here too, under everything else, and takes no input: the pointer and the
// keys still reach the windows, and that input is what ends it.
Item {
    id: root

    property var shell
    property string screenName

    readonly property alias compass: compass   // for the tests

    readonly property bool here: RinneEditor.open && RinneEditor.screens.includes(screenName)
    readonly property bool compassHere: RinneEditor.compass?.screen === screenName
    // (not while the right button is held on the bare desktop: taking the clicks, or the keyboard through the shell's
    // grab, would move the pointer here in the middle of the press, and its release would be lost)
    readonly property bool heldOnDesktop: RinneEditor.compassHeld && RinneEditor.compassFromDesktop
    readonly property bool wantsInput: here || (compassHere && !heldOnDesktop)
    readonly property bool wantsKeys: here || (compassHere && !heldOnDesktop)
    readonly property var pointerHere: RinneEditor.pointer?.screen === screenName ? RinneEditor.pointer : null

    // (the corruption's state, not its view's `visible`: that one reads false while this item is hidden)
    visible: here || compassHere || burn.active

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
    // On every screen while one shows Rinne: patterns land over the windows and live by Life's rules, but a cell that dies
    // stays black, so the screen burns black by the dim (BurnView). Any input rolls it back, the last change first (at
    // once with reduced motion, or when the lock or the editor comes).
    readonly property bool corrupting: RinneEditor.corruptSince > 0 && !here && !compassHere

    onCorruptingChanged: {
        if (corrupting)
            burn.start();
        else if (RinneEditor.corruptEnding && !Anim.reduce)
            burn.rollBack();
        else
            burn.reset();
    }

    BurnView {
        id: burn
        anchors.fill: parent
        visible: active
        cell: Rinne.cell
        gap: RinneConfig.gap
        aliveColor: RinneConfig.look.alive
        duration: RinneEditor.corruptSeconds
        speed: 25
        rollBackMs: 800
    }

    // ------------------------------------------------------------------ the editor
    readonly property var camera: RinneEditor.cameras[screenName] ?? null
    readonly property point usual: Rinne.screens && Rinne.cell ? Rinne.pointOf(screenName, 0, 0) : Qt.point(0, 0)
    // The cells as they are drawn, `px` big, the screen's cell (0, 0) at (ox, oy): sliding to a new zoom, following a drag.
    property real px: camera?.px ?? Rinne.cell
    property real ox: camera?.x ?? usual.x
    property real oy: camera?.y ?? usual.y
    readonly property bool zoomed: camera !== null || px !== Rinne.cell || ox !== usual.x || oy !== usual.y

    Behavior on px {
        enabled: root.here && !mouse.moving
        NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
    }
    Behavior on ox {
        enabled: root.here && !mouse.moving
        NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
    }
    Behavior on oy {
        enabled: root.here && !mouse.moving
        NumberAnimation { duration: Anim.base; easing.type: Anim.easing }
    }

    // the cell under a pointer that did not move
    onCameraChanged: if (here && mouse.containsMouse) mouse.point(mouse.mouseX, mouse.mouseY)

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
        zoom: root.zoomed ? root.px : 0
        origin: Qt.point(root.ox, root.oy)
        gap: root.px < 4 ? 0 : Math.max(1, RinneConfig.gap)
        grid: root.px >= 6   // (smaller, it would be all there is to see)
        backgroundColor: "#000000"
        aliveColor: RinneConfig.look.alive
        bornColor: RinneConfig.look.born
        trailColor: RinneConfig.look.trail
        gridColor: RinneConfig.look.grid
    }

    // zoomed: the world's edge, and the screens on it
    Repeater {
        model: root.here && root.zoomed ? Rinne.viewsOf(root.screenName) : []

        Rectangle {
            id: view

            required property var modelData

            x: root.ox + modelData.x * root.px
            y: root.oy + modelData.y * root.px
            width: modelData.width * root.px
            height: modelData.height * root.px
            color: "transparent"
            border.width: 1
            border.color: modelData.screen === "" ? Theme.border : Theme.borderStrong

            Text {
                x: 6
                y: 5
                textFormat: Text.PlainText
                text: view.modelData.screen
                font.family: Theme.fontMono
                font.pixelSize: 10
                color: Theme.muted
            }
        }
    }

    // the cell under the pointer, when nothing is armed
    Rectangle {
        visible: root.pointerHere !== null && !RinneEditor.armed && !mouse.moving
        x: root.ox + (root.pointerHere?.x ?? 0) * root.px
        y: root.oy + (root.pointerHere?.y ?? 0) * root.px
        width: root.px
        height: root.px
        color: "transparent"
        border.width: 1
        border.color: Theme.borderStrong
    }

    // the armed pattern, centred on the pointer's cell, where a click would stamp it
    PatternImage {
        visible: root.pointerHere !== null && RinneEditor.armed !== null
        pattern: RinneEditor.armed?.rle ?? ""
        symmetry: RinneEditor.symmetry
        cell: root.px
        color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.6)
        x: root.ox + ((root.pointerHere?.x ?? 0) - Math.floor(cols / 2)) * root.px
        y: root.oy + ((root.pointerHere?.y ?? 0) - Math.floor(rows / 2)) * root.px
        width: cols * root.px
        height: rows * root.px
    }

    // the selection
    Rectangle {
        readonly property var sel: RinneEditor.selection?.screen === root.screenName ? RinneEditor.selection : null
        visible: sel !== null
        x: root.ox + (sel?.x ?? 0) * root.px
        y: root.oy + (sel?.y ?? 0) * root.px
        width: (sel?.w ?? 0) * root.px
        height: (sel?.h ?? 0) * root.px
        color: "transparent"
        border.width: 1
        border.color: Theme.accent
    }

    MouseArea {
        id: mouse

        property bool selecting: false
        property point from
        // the middle button: where it went down, and what the screen showed then; moving: it has moved, or two fingers do
        property var grip: null
        property bool moving: false

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        enabled: root.here || root.compassHere
        cursorShape: moving && grip ? Qt.ClosedHandCursor : Qt.ArrowCursor

        // The world's cell under a point, or the one nearest to it; the pointer is on none (`pointer` null) beside the world.
        function point(x, y) {
            const c = RinneEditor.cellAt(root.screenName, x, y), near = RinneEditor.nearest(root.screenName, c);
            RinneEditor.pointer = near.x === c.x && near.y === c.y ? { screen: root.screenName, x: c.x, y: c.y } : null;
            return near;
        }
        function letGo() {
            selecting = moving = false;
            grip = null;
            RinneEditor.strokeEnd();
        }

        onPositionChanged: m => {
            if (root.compassHere) {
                RinneEditor.compassPointer = Qt.point(m.x, m.y);
                return;
            }
            if (grip) {
                const dx = m.x - grip.x, dy = m.y - grip.y;
                moving = moving || Math.hypot(dx, dy) >= 4;
                if (moving)
                    RinneEditor.look(root.screenName, grip.camera.px, grip.camera.x + dx, grip.camera.y + dy);
                return;
            }
            const beside = root.pointerHere === null;
            const c = point(m.x, m.y);
            if (!(pressedButtons & Qt.LeftButton))
                return;
            if (selecting)
                RinneEditor.selection = {
                    screen: root.screenName, x: Math.min(from.x, c.x), y: Math.min(from.y, c.y),
                    w: Math.abs(c.x - from.x) + 1, h: Math.abs(c.y - from.y) + 1
                };
            else if (!RinneEditor.armed && root.pointerHere && beside)
                RinneEditor.strokeFrom(c.x, c.y);
            else if (!RinneEditor.armed && root.pointerHere)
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
            const c = point(m.x, m.y);
            if (m.button === Qt.RightButton) {
                RinneEditor.compassOpen(root.screenName, m.x, m.y, true);
            } else if (m.button === Qt.MiddleButton) {
                if (!(m.buttons & Qt.LeftButton))
                    grip = { x: m.x, y: m.y, camera: RinneEditor.cameraOf(root.screenName) };
            } else if (RinneEditor.armed) {
                if (root.pointerHere)
                    RinneEditor.stamp(root.screenName, c.x, c.y);
            } else if (m.modifiers & Qt.ControlModifier) {
                selecting = true;
                from = c;
                RinneEditor.selection = { screen: root.screenName, x: c.x, y: c.y, w: 1, h: 1 };
            } else {
                RinneEditor.selection = null;
                if (root.pointerHere)
                    RinneEditor.strokeStart(root.screenName, c.x, c.y, (m.modifiers & Qt.ShiftModifier) !== 0);
            }
        }
        onReleased: m => {
            if (m.button === Qt.RightButton) {
                RinneEditor.compassUp();
                return;
            }
            if (m.button === Qt.MiddleButton && grip && !moving && RinneEditor.armed)
                RinneEditor.flip();
            letGo();
        }
        // the press taken away (the editor closed, the lock came): as a release
        onCanceled: letGo()
        onWheel: w => {
            const ctrl = (w.modifiers & Qt.ControlModifier) !== 0;
            const fingers = w.phase !== Qt.NoScrollPhase;   // (on Wayland a wheel's notch has a pixel delta too)
            if (fingers && !ctrl && !root.compassHere && !RinneEditor.armed) {
                const c = RinneEditor.cameraOf(root.screenName);
                moving = true;
                RinneEditor.look(root.screenName, c.px, c.x + w.pixelDelta.x, c.y + w.pixelDelta.y);
                moving = grip !== null;
                return;
            }
            const n = RinneEditor.notches(w);
            if (n === 0)
                return;
            if (root.compassHere)
                compass.scroll(-n);
            else if (RinneEditor.armed && !ctrl)
                RinneEditor.turn(-n);
            else
                RinneEditor.zoom(root.screenName, n, w.x, w.y);
        }
    }

    Connections {
        target: RinneEditor

        // (let go over nothing, a search goes on: the compass stays open)
        function onCompassRelease() {
            const p = compass.release();
            if (root.compassHere && (p || RinneEditor.compassQuery === ""))
                RinneEditor.compassPicked(p);
        }
        function onCompassEnter() {
            const p = compass.chosen();
            if (root.compassHere && p)
                RinneEditor.compassPicked(p);
        }
        function onCompassStep(by) {
            if (root.compassHere)
                compass.step(by);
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
        query: root.compassHere ? RinneEditor.compassQuery : ""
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
        visible: root.here || (root.compassHere && !root.heldOnDesktop)
        x: 16
        y: parent.height - 36
        textFormat: Text.PlainText
        font.family: Theme.fontMono
        font.pixelSize: 11
        color: RinneEditor.typing || RinneEditor.naming ? Theme.text : Theme.muted
        style: Text.Outline   // (readable over the cells)
        styleColor: "#000000"
        text: root.compassHere ? "Patterns   type to search   Scroll or ← → along   Enter pick   Esc " + (RinneEditor.compassQuery !== "" ? "clear" : "close")
            : RinneEditor.typing ? "› " + RinneEditor.text + "▏   " + RinneEditor.textStyle + " (Tab)   Enter arm   Esc"
            : RinneEditor.naming ? "save as › " + RinneEditor.name + "▏   Enter save   Esc"
            : RinneEditor.armed ? RinneEditor.armed.name + "   click stamp   R turn   F flip   Esc drop"
            : RinneEditor.selection ? RinneEditor.selection.w + " × " + RinneEditor.selection.h + " selected   Del clear   Ctrl+X cut   Ctrl+C copy   Enter pick up   M move   X soup   Ctrl+S save   Esc"
            : "Rinne   " + (RinneEditor.seenPlaying ? "playing" : "paused") + "   Space play   ← → step   Right patterns   1-9 favourites   T text   Ctrl drag select   Scroll zoom   Z "
                + (root.camera ? "back" : "whole world") + "   Ctrl+Z undo   Esc leave"
    }
}
