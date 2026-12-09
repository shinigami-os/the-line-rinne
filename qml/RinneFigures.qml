import QtQuick
import TheLine.Rinne
import TheLine.Ui

// Rinne's figures in the performance dashboard (SUPER+P; the manifest's `dashboard`), under the machine's: for each
// world, its screens, then its generation, its live cells, the generations a second it really makes, the last step's
// time, and the frames a second its screens drew. Read on Time's tick, and only while the dashboard is open.
Column {
    id: root

    property var shell
    property bool shown: false
    property var worlds: []

    spacing: 6

    function read() {
        worlds = Rinne.figures();
    }

    onShownChanged: if (shown) read()

    Connections {
        target: Time
        enabled: root.shown

        function onTick() {
            root.read();
        }
    }

    Item {
        width: root.width
        height: 16

        Text {
            x: 4
            textFormat: Text.PlainText
            text: "RINNE"
            font.family: Theme.fontUi
            font.pixelSize: 11
            font.weight: Font.DemiBold
            font.letterSpacing: 0.9
            color: Theme.muted
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 4
            textFormat: Text.PlainText
            text: Rinne.playing ? "playing  ·  " + Rinne.speed + " gen/s asked" : "paused"
            font.family: Theme.fontMono
            font.pixelSize: 11
            color: Theme.muted
        }
    }

    Repeater {
        model: root.worlds

        Column {
            id: world

            required property var modelData
            readonly property var fps: modelData.framesPerSecond ?? {}

            width: root.width
            spacing: 4

            Text {
                x: 4
                textFormat: Text.PlainText
                text: world.modelData.screens.join(" + ") + (world.modelData.running ? "" : "   resting: no screen draws it")
                font.family: Theme.fontMono
                font.pixelSize: 10
                color: Theme.muted
            }

            Row {
                x: 4

                Repeater {
                    model: [
                        { label: "generation", value: String(world.modelData.generation) },
                        { label: "cells", value: String(world.modelData.population) },
                        { label: "gen/s", value: Number(world.modelData.generationsPerSecond).toFixed(1) },
                        { label: "step", value: Number(world.modelData.stepMs).toFixed(2) + " ms" },
                        { label: "frames/s", value: world.modelData.screens.map(s => Math.round(world.fps[s] ?? 0)).join(" · ") }
                    ]

                    Column {
                        required property var modelData

                        width: (root.width - 8) / 5
                        spacing: 1

                        Text {
                            textFormat: Text.PlainText
                            text: parent.modelData.value
                            font.family: Theme.fontMono
                            font.pixelSize: 12
                            color: Theme.text
                        }
                        Text {
                            textFormat: Text.PlainText
                            text: parent.modelData.label
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            color: Theme.muted
                        }
                    }
                }
            }
        }
    }
}
