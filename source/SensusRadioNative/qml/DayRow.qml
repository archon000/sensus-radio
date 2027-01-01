// one day in the list: from the lowest to the highest temperature on a scale that all days share
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: row
    property var day
    signal clicked()
    height: 64
    property real span: app.m ? Math.max(6, app.m.highest - app.m.lowest) : 1
    property real a: app.m ? (day.lo - app.m.lowest) / span : 0
    property real b: app.m ? (day.hi - app.m.lowest) / span : 0
    Rectangle { anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; radius: 14; color: "#30ffffff"; visible: touch.pressed }
    T { x: 20; width: 90; font.bold: app.m !== null && row.day.t === app.m.days[0].t; anchors.verticalCenter: parent.verticalCenter; text: app.dayName(row.day.t, false) }
    Pic { x: 112; size: 52; code: row.day.code; anchors.verticalCenter: parent.verticalCenter }
    T { visible: row.day.prob >= 10; x: 172; width: 66; horizontalAlignment: Text.AlignRight; kind: "small"; color: "#a8dcff"; font.bold: row.day.prob >= 50; anchors.verticalCenter: parent.verticalCenter; text: row.day.prob + "%" }
    T { x: 246; width: 62; horizontalAlignment: Text.AlignRight; color: "#d8ffffff"; anchors.verticalCenter: parent.verticalCenter; text: app.deg(row.day.lo) }
    Item {
        id: scale
        x: 326; width: parent.width - 326 - 112; height: 10; anchors.verticalCenter: parent.verticalCenter
        Rectangle { anchors.fill: parent; radius: 5; color: "#38000000" }
        Rectangle {                                // a gradient only goes downwards, so it lies on its side
            width: 10; height: Math.max(12, scale.width * (row.b - row.a)); radius: 5; rotation: -90; antialiasing: true
            x: scale.width * row.a + height / 2 - 5; y: 5 - height / 2
            gradient: Gradient { GradientStop { position: 0; color: Wx.colour(row.day.lo) } GradientStop { position: 1; color: Wx.colour(row.day.hi) } }
        }
        Rectangle { visible: app.m !== null && row.day.t === app.m.days[0].t; x: scale.width * (app.m ? (app.m.now.temp - app.m.lowest) / row.span : 0) - 8; y: -3; width: 16; height: 16; radius: 8; color: "#ffffff"; border.width: 3; border.color: "#60000000" }
    }
    T { x: parent.width - 104; width: 62; font.bold: true; anchors.verticalCenter: parent.verticalCenter; text: app.deg(row.day.hi) }
    Ic { x: parent.width - 42; size: 28; opacity: 0.7; name: "chevron_right"; anchors.verticalCenter: parent.verticalCenter }
    MouseArea { id: touch; objectName: "day:" + index; anchors.fill: parent; onClicked: row.clicked() }
}
