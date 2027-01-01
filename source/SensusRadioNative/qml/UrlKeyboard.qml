// QML keyboard adapted from the SPAStore keyboard; the IHU has no app input panel.
import QtQuick 2.0

Rectangle {
    id: keyboard
    color: "#f2131314"
    visible: false

    property real u: Math.min(width / 768, height / 830)
    property string text: ""
    property bool shift: false
    property string error: ""

    signal accepted(string text)
    signal cancelled()

    function open(initialText) {
        text = initialText
        error = ""
        shift = false
        visible = true
    }

    function refuse(message) {
        error = message
        visible = true
    }

    function press(key) {
        if (key === "DEL")
            text = text.slice(0, -1)
        else if (key === "CLEAR")
            text = ""
        else if (key === "SHIFT")
            shift = !shift
        else if (text.length < 4096) {
            text += shift && key.length === 1 ? key.toUpperCase() : key
            shift = false
        }
    }

    MouseArea {
        anchors.fill: parent
    }

    Column {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12 * keyboard.u
        x: 12 * keyboard.u
        width: parent.width - 24 * keyboard.u
        spacing: 7 * keyboard.u

        Text {
            width: parent.width
            text: "Enter the HTTPS playlist URL"
            color: "white"
            font.pixelSize: 22 * keyboard.u
        }

        Text {
            visible: keyboard.error.length > 0
            width: parent.width
            text: keyboard.error
            color: "#ffcc88"
            font.pixelSize: 17 * keyboard.u
            wrapMode: Text.WordWrap
        }

        Rectangle {
            width: parent.width
            height: 66 * keyboard.u
            radius: 10 * keyboard.u
            color: "#203448"
            border.color: "#58a6e0"
            border.width: 2

            Text {
                x: 10 * keyboard.u
                width: parent.width - 20 * keyboard.u
                anchors.verticalCenter: parent.verticalCenter
                text: keyboard.text + "|"
                color: "white"
                font.pixelSize: 20 * keyboard.u
                elide: Text.ElideLeft
            }
        }

        Row {
            width: parent.width
            spacing: 6 * keyboard.u

            Repeater {
                model: ["https://", "www.", ".com", ".org"]

                Rectangle {
                    width: (keyboard.width - 24 * keyboard.u -
                            3 * 6 * keyboard.u) / 4
                    height: 48 * keyboard.u
                    radius: 9 * keyboard.u
                    color: "#345875"

                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        color: "white"
                        font.pixelSize: 17 * keyboard.u
                    }

                    MouseArea {
                        anchors.fill: parent
                        objectName: "urlKey_" + modelData
                        onClicked: keyboard.press(modelData)
                    }
                }
            }
        }

        Repeater {
            model: [
                ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0"],
                ["q", "w", "e", "r", "t", "y", "u", "i", "o", "p"],
                ["a", "s", "d", "f", "g", "h", "j", "k", "l", "-"],
                ["SHIFT", "z", "x", "c", "v", "b", "n", "m", "_", "DEL"],
                ["/", ".", ":", "~", "?", "=", "&", "%", "+", "#"]
            ]

            Row {
                property var keys: modelData
                width: parent.width
                spacing: 5 * keyboard.u

                Repeater {
                    model: parent.keys

                    Rectangle {
                        property string keyLabel:
                            modelData === "SHIFT" || modelData === "DEL"
                            ? modelData : modelData
                        width: (keyboard.width - 24 * keyboard.u -
                                (parent.keys.length - 1) * 5 * keyboard.u) /
                               parent.keys.length
                        height: 50 * keyboard.u
                        radius: 8 * keyboard.u
                        color: modelData === "SHIFT" && keyboard.shift
                               ? "#1d7891" : "#344a5b"

                        Text {
                            anchors.centerIn: parent
                            text: keyboard.shift && modelData.length === 1
                                  ? modelData.toUpperCase() : parent.keyLabel
                            color: "white"
                            font.pixelSize: parent.keyLabel.length > 1
                                            ? 14 * keyboard.u
                                            : 22 * keyboard.u
                        }

                        MouseArea {
                            anchors.fill: parent
                            objectName: "urlKey_" + modelData
                            onClicked: keyboard.press(modelData)
                        }
                    }
                }
            }
        }

        Row {
            width: parent.width
            spacing: 10 * keyboard.u

            Rectangle {
                width: (parent.width - parent.spacing) / 2
                height: 56 * keyboard.u
                radius: 9 * keyboard.u
                color: "#344a5b"

                Text {
                    anchors.centerIn: parent
                    text: "Cancel"
                    color: "white"
                    font.pixelSize: 18 * keyboard.u
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        keyboard.visible = false
                        keyboard.cancelled()
                    }
                }
            }

            Rectangle {
                width: (parent.width - parent.spacing) / 2
                height: 56 * keyboard.u
                radius: 9 * keyboard.u
                color: keyboard.text.length > 0 ? "#1d7891" : "#52616d"

                Text {
                    anchors.centerIn: parent
                    text: "Save"
                    color: "white"
                    font.pixelSize: 18 * keyboard.u
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: keyboard.text.length > 0
                    onClicked: {
                        keyboard.visible = false
                        keyboard.accepted(keyboard.text)
                    }
                }
            }
        }
    }
}
