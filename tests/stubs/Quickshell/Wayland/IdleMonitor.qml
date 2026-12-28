import QtQuick

// Nobody is ever idle.
QtObject {
    property bool enabled: true
    property real timeout: 0
    property bool respectInhibitors: true
    property bool isIdle: false
}
