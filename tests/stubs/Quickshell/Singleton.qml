import QtQuick

// Stands in for Quickshell's Singleton: the real one is part of the quickshell program, not a QML module.
QtObject {
    default property list<QtObject> data
}
