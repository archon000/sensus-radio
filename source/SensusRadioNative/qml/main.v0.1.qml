import QtQuick 2.0

Item {
    id: plane
    width: 768
    height: 1024

    property int safeX: 0
    property int safeY: 0
    property int safeWidth: 0
    property int safeHeight: 0
    property int touchY: 0
    property int layoutState: 0

    signal fullScreenAsked()

    property var stations: [
        "US | XITE 60s & 70s Groove",
        "US | XITE 80s Flashback",
        "US | XITE 90s Throwback"
    ]

    property int selected: 0

    Rectangle {
        id: panel

        x: plane.safeX
        y: plane.safeY
        width: plane.safeWidth > 0 ? plane.safeWidth : plane.width
        height: plane.safeHeight > 0 ? plane.safeHeight : plane.height

        color: "#101923"

        Column {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 18

            Text {
                text: "Sensus Radio"
                color: "white"
                font.pixelSize: 38
                font.bold: true
            }

            Rectangle {
                width: parent.width
                height: 130
                radius: 12
                color: "#203448"

                Column {
                    anchors.centerIn: parent
                    spacing: 12

                    Text {
                        text: "Selected station"
                        color: "#a9c5d8"
                        font.pixelSize: 20
                    }

                    Text {
                        text: plane.stations[plane.selected]
                        color: "white"
                        font.pixelSize: 25
                        font.bold: true
                    }
                }
            }

            Row {
                spacing: 15

                Rectangle {
                    width: 150
                    height: 65
                    radius: 10
                    color: "#345875"

                    Text {
                        anchors.centerIn: parent
                        text: "Previous"
                        color: "white"
                        font.pixelSize: 22
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            plane.selected =
                                (plane.selected + plane.stations.length - 1)
                                % plane.stations.length
                        }
                    }
                }

                Rectangle {
                    width: 150
                    height: 65
                    radius: 10
                    color: "#345875"

                    Text {
                        anchors.centerIn: parent
                        text: "Next"
                        color: "white"
                        font.pixelSize: 22
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            plane.selected =
                                (plane.selected + 1)
                                % plane.stations.length
                        }
                    }
                }
            }

            Text {
                text: "Download speed: Not measured"
                color: "#c7d9e6"
                font.pixelSize: 21
            }

            Text {
                text: "Audio buffer: Not measured"
                color: "#c7d9e6"
                font.pixelSize: 21
            }

            Text {
                text: "Stations"
                color: "white"
                font.pixelSize: 28
                font.bold: true
            }

            ListView {
                width: parent.width
                height: Math.max(120, panel.height - y - 30)
                clip: true
                spacing: 8

                model: plane.stations
                currentIndex: plane.selected

                delegate: Rectangle {
                    width: ListView.view.width
                    height: 62
                    radius: 8

                    color: index === plane.selected
                           ? "#23658a" : "#253746"

                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        color: "white"
                        font.pixelSize: 21
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: plane.selected = index
                    }
                }
            }
        }
    }
}

