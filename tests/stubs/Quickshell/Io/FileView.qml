import QtQuick

// A file that is never read or written: the adapter keeps its defaults, and what is set in it.
QtObject {
    property string path: ""
    property bool watchChanges: false
    property bool printErrors: true
    property QtObject adapter

    signal fileChanged

    function reload() {
    }
    function writeAdapter() {
    }
}
