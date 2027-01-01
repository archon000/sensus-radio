// the one line worth knowing
import QtQuick 2.0

Rectangle {
    visible: app.line.text !== ""
    height: 60; radius: 18; color: app.line.warn ? "#e8ffd98a" : "#2a000000"
    property color ink: app.line.warn ? "#2a1d00" : "#ffffff"
    Ic { id: i; x: 18; name: app.line.warn ? "" : app.line.icon; size: 30; anchors.verticalCenter: parent.verticalCenter }
    Rectangle { visible: app.line.warn === true; x: 16; width: 34; height: 34; radius: 17; color: "#2a1d00"; anchors.verticalCenter: parent.verticalCenter; Ic { anchors.centerIn: parent; size: 24; name: app.line.warn ? app.line.icon : "" } }
    T { x: 62; width: parent.width - 78; color: parent.ink; font.bold: app.line.warn === true; anchors.verticalCenter: parent.verticalCenter; text: app.line.text }
}
