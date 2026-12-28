pragma Singleton

import QtQuick

// Runs nothing and names no real folder: a test must not touch the files of whoever runs it.
QtObject {
    property var screens: []
    property var ran: []   // what execDetached was asked to run

    function env(name) {
        return name === "HOME" ? "/nonexistent" : "";
    }

    function execDetached(command) {
        ran = ran.concat([command]);
    }
}
