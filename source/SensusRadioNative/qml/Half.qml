// the weather in the half screen, 748 x 397: all of it at a glance and nothing to scroll
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: half
    property var n: app.m ? app.m.now : null
    PlaceButton { x: 10; y: 2; most: parent.width - 100 }
    Btn { objectName: "full"; anchors.right: parent.right; anchors.rightMargin: 12; y: 2; kind: "icon"; icon: "fullscreen"; iconSize: 44; onClicked: app.fullScreenAsked() }

    Pic { x: 14; y: 68; size: 140; code: half.n ? half.n.code : -1; day: half.n ? half.n.day : true }
    Text { id: big; x: 168; y: 72; color: "#ffffff"; font.pixelSize: 96; font.weight: Font.Light; text: half.n ? app.deg(half.n.temp) : "" }
    Column {
        x: big.x + Math.max(176, big.width + 14); width: parent.width - x - 20; y: 82; spacing: 5
        T { kind: "title"; font.pixelSize: 29; width: parent.width; text: half.n ? Wx.words(half.n.code, half.n.day) : "" }
        T { width: parent.width; font.pixelSize: 22; color: "#d8ffffff"; text: half.n ? "Feels " + app.deg(half.n.feels) + "   High " + app.deg(app.m.days[0].hi) + "   Low " + app.deg(app.m.days[0].lo) : "" }
        Row {
            spacing: 8; width: parent.width
            Rectangle { visible: app.line.warn === true; width: 28; height: 28; radius: 14; color: "#ffd98a"; anchors.verticalCenter: parent.verticalCenter; T { anchors.centerIn: parent; text: "!"; color: "#2a1d00"; font.bold: true; font.pixelSize: 22 } }
            T { width: parent.width - (app.line.warn ? 36 : 0); font.pixelSize: 22; font.bold: app.line.warn === true; color: app.line.warn ? "#ffe3a6" : "#ffffff"; wrapMode: Text.Wrap; maximumLineCount: 2; lineHeight: 0.95
                text: app.line.text !== "" ? app.line.text : half.n ? "Wind " + app.speed(half.n.wind) : "" }
        }
    }
    Rectangle {
        x: 12; y: 212; width: parent.width - 24; height: parent.height - y - 12; radius: 20; color: "#2a000000"
        Column {
            x: 8; anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Repeater {
                model: ["Hours", "Days"]
                Rectangle {
                    width: 90; height: 74; radius: 14; color: (index === 1) === strip.days ? "#48ffffff" : tap.pressed ? "#30ffffff" : "transparent"
                    T { anchors.centerIn: parent; font.pixelSize: 23; font.bold: (index === 1) === strip.days; text: modelData }
                    MouseArea { id: tap; objectName: "strip:" + modelData; anchors.fill: parent; onClicked: strip.days = index === 1 }
                }
            }
        }
        Item {
            id: strip
            property bool days: false
            x: 104; width: parent.width - 108; height: parent.height
            Repeater {
                model: strip.days || !app.m ? 0 : 8
                Item {
                    property var h: app.m ? app.m.hours[Math.min(app.m.hours.length - 1, app.m.from + index * 2)] : null
                    property bool first: index === 0
                    property int prob: app.m ? Wx.chance(app.m.hours, app.m.from + index * 2, 2) : -1
                    x: index * strip.width / 8; width: strip.width / 8; height: strip.height
                    T { anchors.horizontalCenter: parent.horizontalCenter; y: 12; kind: "small"; font.bold: parent.first; text: parent.first ? "Now" : app.hour(parent.h.t) }
                    Pic { anchors.horizontalCenter: parent.horizontalCenter; y: 38; size: 54; code: parent.first ? app.m.now.code : parent.h.code; day: parent.first ? app.m.now.day : parent.h.day }
                    T { anchors.horizontalCenter: parent.horizontalCenter; anchors.horizontalCenterOffset: 4; y: 94; font.pixelSize: 26; font.bold: true; text: app.deg(parent.first ? app.m.now.temp : parent.h.temp) }
                    T { visible: parent.prob >= 10; anchors.horizontalCenter: parent.horizontalCenter; y: 130; kind: "small"; color: "#a8dcff"; font.bold: parent.prob >= 50; text: parent.prob + "%" }
                }
            }
            Repeater {
                model: strip.days && app.m ? Math.min(5, app.m.days.length) : 0
                Item {
                    property var d: app.m ? app.m.days[index] : null
                    x: index * strip.width / 5; width: strip.width / 5; height: strip.height
                    Rectangle { anchors.fill: parent; anchors.margins: 4; radius: 14; color: "#30ffffff"; visible: press.pressed }
                    T { anchors.horizontalCenter: parent.horizontalCenter; y: 12; kind: "small"; font.bold: index === 0; text: app.dayName(parent.d.t, false) }
                    Pic { anchors.horizontalCenter: parent.horizontalCenter; y: 38; size: 54; code: parent.d.code }
                    Row { anchors.horizontalCenter: parent.horizontalCenter; y: 94; spacing: 6; T { font.pixelSize: 24; font.bold: true; text: app.deg(parent.parent.d.hi) } T { font.pixelSize: 24; color: "#d8ffffff"; text: app.deg(parent.parent.d.lo) } }
                    T { visible: parent.d.prob >= 10; anchors.horizontalCenter: parent.horizontalCenter; y: 130; kind: "small"; color: "#a8dcff"; font.bold: parent.d.prob >= 50; text: parent.d.prob + "%" }
                    MouseArea { id: press; objectName: "day:" + index; anchors.fill: parent; onClicked: app.openDay(index) }
                }
            }
        }
    }
}
