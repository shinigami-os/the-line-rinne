pragma Singleton

import QtQuick

// No compositor: the test says what is on the screens.
QtObject {
    readonly property QtObject monitors: QtObject {
        property var values: []
    }
    property var focusedMonitor: null

    signal rawEvent(var event)

    function refreshToplevels() {
    }
}
