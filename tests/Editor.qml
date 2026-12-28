import QtQuick
import Quickshell
import TheLine.Rinne
import TheLine.Rinne.Addon

// The editor's overlay on one screen "A" of 1920 x 1080, with a stand-in for The Line's interface (tst_editor.cpp).
Item {
    id: root

    property var said: []   // what the clock tile was asked to show
    readonly property alias overlay: overlay
    readonly property Item compass: overlay.compass

    width: 1920
    height: 1080

    QtObject {
        id: line

        property bool locked: false
        property bool onBattery: false

        signal keysLost
        signal toastShown(string screen)

        function readout(name, text, level) {
            root.said = root.said.concat([text]);
        }
    }

    Component.onCompleted: {
        Quickshell.screens = [{ name: "A", x: 0, y: 0, width: 1920, height: 1080 }];
        Rinne.screens = [{ name: "A", x: 0, y: 0, width: 1920, height: 1080 }];
        RinneEditor.shell = line;
    }

    RinneOverlay {
        id: overlay
        anchors.fill: parent
        shell: line
        screenName: "A"
    }
}
