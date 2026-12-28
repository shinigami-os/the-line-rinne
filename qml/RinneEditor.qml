pragma Singleton

import QtQuick
import TheLine.Rinne
import Quickshell
import Quickshell.Io

// The editor (SUPER+G), one for every screen it is open on: the screens of one world (the focused screen's, or every
// Rinne screen when that one isn't). Its state, its keys, and the strokes the bare desktop shares with it.
//   holding    "Pause while editing": the world held still while it is open, until Space plays it
//   armed      the pattern a click stamps ({ id, name, rle }), turned by `symmetry`
//   selection  { screen, x, y, w, h } in that screen's cells (CTRL + drag): Del clears it, CTRL+X cuts it, Enter picks up a
//              copy (armed), M moves it (picks it up and clears it), X fills it with a soup, CTRL+C copies it as RLE,
//              CTRL+S saves it to "Yours"
//   typing     the text tool (T): `text` in `textStyle` ("sign" or "burning")
//   naming     CTRL+S: the name the selection is saved to "Yours" under
//   cameras    the screens zoomed or moved over their world
Singleton {
    id: root

    property var shell
    property bool open: false
    property var screens: []
    property string keyScreen: ""
    property bool holding: false
    property var armed: null
    property int symmetry: 0
    property var lastArmed: null
    property var selection: null
    property var pointer: null     // { screen, x, y }: the cell under the pointer, on an editor screen
    property bool typing: false
    property string text: ""
    property string textStyle: "sign"
    property bool naming: false
    property string name: ""
    property bool clearing: false  // C held: the world is cleared when the hold completes
    // The idle corruption: RinneShell starts it `corruptSeconds` before the idle dim and stops it on any input;
    // every screen's overlay runs it (BurnView). `corruptEnding`: input came, it rolls back (at once with reduced motion,
    // or when the lock comes).
    readonly property int corruptSeconds: 30
    property real corruptSince: 0
    property bool corruptEnding: false

    function corruptStart() {
        corruptEnding = false;
        corruptSince = Date.now();
    }

    function corruptStop(now) {
        if (corruptSince === 0)
            return;
        corruptEnding = !now;
        corruptSince = 0;
    }

    // The pattern picker: { screen, x, y } while it is open (x < 0: the screen's middle), the pointer over it (from the
    // surface that has the pointer: the overlay, or the wallpaper while the right button is held there), and what is
    // typed in it.
    property var compass: null
    property point compassPointer
    property string compassQuery: ""
    property bool compassHeld: false
    property bool compassFromDesktop: false   // held from the wallpaper: the wallpaper keeps the pointer until release
    property real compassSince: 0
    // the right button let go after a hold: the overlay picks what is under it
    signal compassRelease()
    // the wheel turned where the compass's overlay does not get it (held from the bare desktop): one pattern along
    signal compassScroll(int by)
    // Enter: the pattern marked; the arrows: the mark one to the right (+1) or to the left (-1)
    signal compassEnter()
    signal compassStep(int by)

    // (how it is held is set first: the overlay reads it the moment `compass` is set)
    function compassOpen(screen, x, y, held, fromDesktop) {
        compassHeld = held ?? false;
        compassFromDesktop = fromDesktop ?? false;
        compassSince = Date.now();
        compassQuery = "";
        compassPointer = Qt.point(x, y);
        compass = { screen: screen, x: x, y: y };
    }

    // The right button let go: after a hold (180 ms) the pattern under the pointer is picked; after a quick click the
    // compass stays open, and a click picks.
    function compassUp() {
        if (!compass || !compassHeld)
            return;
        compassHeld = false;
        if (Date.now() - compassSince >= 180)
            compassRelease();
    }

    // A pattern picked in the compass: armed (the editor stamps it), or only named when the editor is closed.
    function compassPicked(p) {
        compass = null;
        if (p)
            arm(p);
    }

    readonly property bool seenPlaying: RinneConfig.playing && !holding

    function readout(name, text, level) {
        shell?.readout(name, text, level ?? -1);
    }

    function toggle(focused) {
        if (open)
            close();
        else
            openOn(focused);
    }

    function openOn(focused) {
        const group = Rinne.groupOf(focused);
        const all = Rinne.screens.map(s => s.name);
        const list = group >= 0 ? Rinne.screensOf(group) : all;
        if (list.length === 0) {
            readout("Rinne", "no screen shows it");
            return;
        }
        screens = list;
        keyScreen = list.includes(focused) ? focused : list[0];
        holding = RinneConfig.editPause && RinneConfig.playing;
        open = true;
    }

    function close() {
        strokeEnd();
        open = false;
        holding = false;
        cameras = ({});
        armed = null;
        selection = null;
        typing = false;
        naming = false;
        clearing = false;
        pointer = null;
        compass = null;
    }

    function arm(p) {
        if (!p || !p.rle)
            return;
        const size = Catalogue.size(p.rle);
        armed = Object.assign({}, p, { width: size.width, height: size.height });
        lastArmed = armed;
        symmetry = 0;
        readout("Rinne", p.name);
    }

    // A quarter turn (clockwise, or back), or a flip left to right, of what is armed, in the pattern's current
    // orientation: `symmetry` mirrors first (4), then turns (0 .. 3).
    function turn(by) {
        symmetry = (symmetry & 4) | ((symmetry + by + 4) & 3);
    }
    function flip() {
        symmetry = ((symmetry & 4) ^ 4) | ((4 - (symmetry & 3)) & 3);
    }

    // The world back over its last generations; held, more and more at a time. It is held still for that.
    property int backs: 0
    function goBack(screen, held) {
        if (seenPlaying)
            holding = true;
        backs = held ? backs + 1 : 0;
        if (Rinne.past(screen) > 0)
            Rinne.back(screen, Math.min(12, 1 + Math.floor(backs / 12)));
        else if (!held)
            readout("Rinne", "no earlier generation kept");
    }

    function setPlaying(on) {
        holding = false;
        RinneConfig.set("playing", on);
        readout("Rinne", on ? "playing" : "paused");
    }

    function setSpeed(n) {
        RinneConfig.set("speed", Math.max(1, Math.min(30, n)));
        readout("Rinne speed", RinneConfig.speed + " generations/s", RinneConfig.speed / 30);
    }

    // ------------------------------------------------------------------ the zoom
    // What an editor screen shows when it is not simply its part of the world, by screen: { px, x, y }, cells of `px`
    // logical px (whole ones: they stay sharp), the screen's cell (0, 0) at (x, y).
    property var cameras: ({})
    readonly property var zooms: [1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48, 64]

    Connections {
        target: Rinne

        function onLayoutChanged() {
            root.cameras = ({});
        }
    }

    function cameraOf(screen) {
        const at = Rinne.pointOf(screen, 0, 0);
        return cameras[screen] ?? { px: Rinne.cell, x: at.x, y: at.y };
    }
    function cellAt(screen, x, y) {
        const c = cameraOf(screen);
        return Qt.point(Math.floor((x - c.x) / c.px), Math.floor((y - c.y) / c.px));
    }
    // the world's cell nearest to it: zoomed out, a screen shows more than its world
    function nearest(screen, cell) {
        const w = Rinne.viewsOf(screen)[0];
        return w ? Qt.point(Math.max(w.x, Math.min(w.x + w.width - 1, cell.x)), Math.max(w.y, Math.min(w.y + w.height - 1, cell.y))) : cell;
    }

    // Looks at the world with cells of `px`, the screen's cell (0, 0) at (x, y), the world kept in view: along each axis in
    // the middle when it is smaller than the screen, to its edges otherwise. Close to how the wallpaper shows it, exactly so.
    function look(screen, px, x, y) {
        const s = Quickshell.screens.find(q => q.name === screen);
        const world = Rinne.viewsOf(screen)[0];
        if (!s || !world)
            return;
        const kept = (room, first, count, at) => {
            const length = count * px;
            const start = length <= room ? Math.round((room - length) / 2) : Math.max(room - length, Math.min(0, Math.round(at) + first * px));
            return start - first * px;
        };
        const c = { px: px, x: kept(s.width, world.x, world.width, x), y: kept(s.height, world.y, world.height, y) };
        const usual = Rinne.pointOf(screen, 0, 0);
        const next = Object.assign({}, cameras);
        if (px === Rinne.cell && Math.abs(c.x - usual.x) < px && Math.abs(c.y - usual.y) < px)
            delete next[screen];
        else
            next[screen] = c;
        cameras = next;
    }

    // the biggest cells that show all of a screen's world
    function wholeZoom(screen) {
        const s = Quickshell.screens.find(q => q.name === screen);
        const world = Rinne.worldSize(screen);
        return Math.max(1, Math.floor(Math.min((s?.width ?? 1) / world.width, (s?.height ?? 1) / world.height)));
    }

    // `by` notches nearer (or further, less than 0), what is at (x, y) staying there
    function zoom(screen, by, x, y) {
        const c = cameraOf(screen), least = Math.min(wholeZoom(screen), Rinne.cell);
        let px = c.px;
        for (let i = 0; i < Math.abs(by); ++i)
            px = by > 0 ? zooms.find(z => z > px) ?? px : Math.max(least, zooms.filter(z => z < px).pop() ?? least);
        if (px !== c.px)
            look(screen, px, x - (x - c.x) * px / c.px, y - (y - c.y) * px / c.px);
    }

    // the whole world, or back to the screen's part of it
    function toggleWhole(screen) {
        if (cameras[screen]) {
            const next = Object.assign({}, cameras);
            delete next[screen];
            cameras = next;
        } else if (wholeZoom(screen) < Rinne.cell) {
            look(screen, wholeZoom(screen), 0, 0);
        } else {
            readout("Rinne", "the whole world is on this screen");
        }
    }

    // The notches of a wheel event, up more than 0: a touchpad or a fine wheel sends them in pieces.
    property real wheelRest: 0
    function notches(event) {
        const delta = event.angleDelta.y;
        if (wheelRest * delta < 0)
            wheelRest = 0;
        wheelRest += delta;
        const n = Math.trunc(wheelRest / 120);
        wheelRest -= n * 120;
        return n;
    }

    // ------------------------------------------------------------------ strokes (the editor and the bare desktop)
    // A stroke is one step of the history; one that starts on a live cell erases (or `erase` says so).
    property string strokeScreen: ""
    property bool strokeOn: true
    property point strokeAt

    function strokeStart(screen, x, y, erase) {
        strokeScreen = screen;
        strokeOn = !(erase || Rinne.aliveAt(screen, x, y));
        Rinne.beginEdit(screen);
        strokeFrom(x, y);
    }
    // it starts there, or goes on from there after a way beside the world
    function strokeFrom(x, y) {
        strokeAt = Qt.point(x, y);
        if (strokeScreen !== "")
            Rinne.stroke(strokeScreen, x, y, x, y, strokeOn);
    }
    function strokeTo(x, y) {
        if (strokeScreen === "" || (x === strokeAt.x && y === strokeAt.y))
            return;
        Rinne.stroke(strokeScreen, strokeAt.x, strokeAt.y, x, y, strokeOn);
        strokeAt = Qt.point(x, y);
    }
    function strokeEnd() {
        if (strokeScreen !== "")
            Rinne.endEdit(strokeScreen);
        strokeScreen = "";
    }

    // The armed pattern, centred on cell (x, y) of `screen`.
    function stamp(screen, x, y) {
        if (!armed)
            return;
        const turned = (symmetry & 1) === 1;
        const w = turned ? armed.height : armed.width, h = turned ? armed.width : armed.height;
        Rinne.stamp(armed.rle, screen, x - Math.floor(w / 2), y - Math.floor(h / 2), symmetry, true);
    }

    // ------------------------------------------------------------------ the selection
    function selectionRle() {
        return selection ? Rinne.copy(selection.screen, selection.x, selection.y, selection.w, selection.h) : "";
    }
    // its cells cleared, as one step of the history (an empty pattern of its size, stamped over it)
    function clearSelection() {
        Rinne.stamp("x = " + selection.w + ", y = " + selection.h + "\n!", selection.screen, selection.x, selection.y, 0, true);
    }
    function copySelection() {
        const rle = selectionRle();
        if (rle !== "")
            Quickshell.execDetached(["wl-copy", "--", rle]);
        return rle;
    }
    // picked up as the armed pattern; `move` clears where it was
    function pickUp(move) {
        const rle = selectionRle();
        if (rle === "") {
            readout("Rinne", "nothing alive in the selection");
            return;
        }
        if (move)
            clearSelection();
        selection = null;
        arm({ id: "", name: move ? "Moving the selection" : "The selection", rle: rle });
    }

    // ------------------------------------------------------------------ keys
    // Returns whether the key was the editor's.
    function key(event, screen) {
        const k = event.key;
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        const where = pointer?.screen ?? keyScreen;
        if (typing || naming)
            return field(event);
        if (compass)
            return compassKey(event);
        if (k === Qt.Key_Escape) {
            if (armed || selection)
                armed = selection = null;
            else
                close();
            return true;
        }
        if (ctrl) {
            if (k === Qt.Key_Delete) {
                wipeScreen(where);
                return true;
            }
            if (k === Qt.Key_Z) {
                if (shift)
                    Rinne.redo(where);
                else
                    Rinne.undo(where);
                return true;
            }
            if (k === Qt.Key_C && selection) {
                if (copySelection() !== "")
                    readout("Rinne", "copied as RLE");
                return true;
            }
            if (k === Qt.Key_X && selection) {
                copySelection();
                clearSelection();
                selection = null;
                readout("Rinne", "cut (Ctrl+V arms it, Ctrl+Z puts it back)");
                return true;
            }
            if (k === Qt.Key_V) {
                paste.running = true;
                return true;
            }
            if (k === Qt.Key_S && selection) {
                naming = true;
                name = "";
                return true;
            }
            return false;
        }
        if (event.isAutoRepeat && k !== Qt.Key_N && k !== Qt.Key_Right && k !== Qt.Key_Left && k !== Qt.Key_Plus
            && k !== Qt.Key_Minus && k !== Qt.Key_Equal)
            return true;
        if (k === Qt.Key_Space) {
            setPlaying(!seenPlaying);
            return true;
        }
        if (selection && (k === Qt.Key_Delete || k === Qt.Key_Backspace)) {
            clearSelection();
            selection = null;
            return true;
        }
        if (selection && (k === Qt.Key_Return || k === Qt.Key_Enter)) {
            pickUp(false);
            return true;
        }
        if (selection && k === Qt.Key_M) {
            pickUp(true);
            return true;
        }
        if (k === Qt.Key_N || k === Qt.Key_Right) {
            if (!seenPlaying)
                Rinne.stepWorld(where);
            return true;
        }
        if (k === Qt.Key_Left) {
            goBack(where, event.isAutoRepeat);
            return true;
        }
        if (k === Qt.Key_Plus || k === Qt.Key_Equal) {
            setSpeed(RinneConfig.speed + 1);
            return true;
        }
        if (k === Qt.Key_Minus) {
            setSpeed(RinneConfig.speed - 1);
            return true;
        }
        if (k >= Qt.Key_1 && k <= Qt.Key_9) {
            arm(Catalogue.pattern(RinneConfig.favourites[k - Qt.Key_1] ?? ""));
            return true;
        }
        if (k === Qt.Key_0) {
            arm(lastArmed);
            return true;
        }
        if (k === Qt.Key_R) {
            if (armed)
                turn(shift ? -1 : 1);
            return true;
        }
        if (k === Qt.Key_F) {
            if (armed)
                flip();
            return true;
        }
        if (k === Qt.Key_X) {
            if (selection)
                Rinne.soupAt(selection.screen, selection.x, selection.y, selection.w, selection.h);
            else if (pointer)
                Rinne.soupAt(pointer.screen, pointer.x - 16, pointer.y - 16, 32, 32);
            return true;
        }
        if (k === Qt.Key_Z) {
            toggleWhole(where);
            return true;
        }
        if (k === Qt.Key_T) {
            typing = true;
            text = "";
            return true;
        }
        if (event.text === "/") {
            compassOpen(where, -1, -1);
            return true;
        }
        if (k === Qt.Key_C) {
            clearing = true;
            return true;
        }
        return false;
    }

    function keyUp(event) {
        if (event.key === Qt.Key_C && !event.isAutoRepeat)
            clearing = false;
    }

    // Ctrl+Del: every cell the screen shows, dead (the cells of its world beyond it stay); Ctrl+Z puts them back.
    function wipeScreen(screen) {
        const s = Quickshell.screens.find(q => q.name === screen);
        const world = Rinne.viewsOf(screen)[0];
        if (!s || !world)
            return;
        const first = cellAt(screen, 0, 0), last = cellAt(screen, s.width - 1, s.height - 1);
        const x = Math.max(first.x, world.x), y = Math.max(first.y, world.y);
        const w = Math.min(last.x, world.x + world.width - 1) - x + 1, h = Math.min(last.y, world.y + world.height - 1) - y + 1;
        Rinne.stamp("x = " + w + ", y = " + h + "\n!", screen, x, y, 0, true);
        readout("Rinne", screen + " wiped (Ctrl+Z puts it back)");
    }

    // C held for a second: the world is cleared (undo brings it back).
    function cleared() {
        clearing = false;
        Rinne.clearWorld(pointer?.screen ?? keyScreen);
        readout("Rinne", "cleared (Ctrl+Z undoes it)");
    }

    // The compass has the keyboard: what is typed searches the patterns (Esc clears it, then closes the compass).
    function compassKey(event) {
        const k = event.key;
        if (k === Qt.Key_Escape) {
            if (compassQuery !== "")
                compassQuery = "";
            else
                compass = null;
        } else if (k === Qt.Key_Return || k === Qt.Key_Enter) {
            compassEnter();
        } else if (k === Qt.Key_Left || k === Qt.Key_Right) {
            compassStep(k === Qt.Key_Right ? 1 : -1);
        } else if (k === Qt.Key_Backspace) {
            compassQuery = compassQuery.slice(0, -1);
        } else if (!(event.modifiers & Qt.ControlModifier) && event.text !== "" && event.text.charCodeAt(0) >= 32
                   && k !== Qt.Key_Delete && !(event.text === " " && compassQuery === "")) {
            compassQuery += event.text;
        }
        return true;
    }

    // The text tool's field and the name field: Tab (text) switches the style, Enter arms or saves, Esc leaves.
    function field(event) {
        const k = event.key;
        if (k === Qt.Key_Escape) {
            typing = naming = false;
            return true;
        }
        if (k === Qt.Key_Tab && typing) {
            textStyle = textStyle === "sign" ? "burning" : "sign";
            return true;
        }
        if (k === Qt.Key_Return || k === Qt.Key_Enter) {
            if (typing) {
                const rle = Catalogue.text(text, textStyle);
                typing = false;
                if (rle !== "")
                    arm({ id: "", name: text, rle: rle });
            } else {
                const rle = Rinne.copy(selection.screen, selection.x, selection.y, selection.w, selection.h);
                const id = rle !== "" ? Catalogue.saveYours(name, rle) : "";
                naming = false;
                readout("Rinne", id !== "" ? "saved to Yours" : "nothing to save");
            }
            return true;
        }
        if (k === Qt.Key_Backspace) {
            if (typing)
                text = text.slice(0, -1);
            else
                name = name.slice(0, -1);
            return true;
        }
        if (event.text !== "" && event.text.charCodeAt(0) >= 32) {
            if (typing)
                text += event.text;
            else
                name += event.text;
        }
        return true;
    }

    // CTRL+V: the clipboard's text, if it is a pattern, armed (and kept in "Yours").
    Process {
        id: paste
        command: ["wl-paste", "--no-newline"]
        stdout: StdioCollector {
            onStreamFinished: {
                const id = Catalogue.saveYours("Pasted", text);
                if (id !== "")
                    root.arm(Catalogue.pattern(id));
                else
                    root.readout("Rinne", "the clipboard holds no pattern");
            }
        }
    }
}
