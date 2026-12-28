import QtQuick

// The kit's Time is made with two of them.
QtObject {
    enum Precision { Hours, Minutes, Seconds }

    property int precision: SystemClock.Seconds
    property bool enabled: true
    property date date: new Date()
}
