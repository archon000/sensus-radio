// the weather in full screen: now, the next hours, the days, the details. Scrolls downwards only, as a sideways swipe
// belongs to the unit.
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: full
    property var n: app.m ? app.m.now : null
    PlaceButton { x: 10; y: 8; most: parent.width - 180 }
    Row {
        anchors.right: parent.right; anchors.rightMargin: 12; y: 8
        Btn { objectName: "refresh"; kind: "icon"; icon: "refresh"; busy: app.refreshing || (app.st !== null && app.st.busy === "forecast"); onClicked: app.refresh() }
        Btn { objectName: "settings"; kind: "icon"; icon: "settings"; onClicked: app.page = "settings" }
    }
    Flickable {
        id: scroll
        objectName: "scroll"
        y: 84; width: parent.width; height: parent.height - 84; clip: true
        contentWidth: width; contentHeight: page.height + 24; flickableDirection: Flickable.VerticalFlick; boundsBehavior: Flickable.StopAtBounds
        Column {
            id: page
            x: 20; width: parent.width - 40; spacing: 14

            Item {                                 // now
                width: parent.width; height: 214
                Image { visible: full.n !== null && full.n.day && full.n.code >= 0 && full.n.code <= 2; source: "wx/glow.png"; x: -30; y: -46; width: 320; height: 320; smooth: true }
                Pic { x: 14; y: -8; size: 226; code: full.n ? full.n.code : -1; day: full.n ? full.n.day : true }
                Text { id: big; x: 268; y: -14; color: "#ffffff"; font.pixelSize: 136; font.weight: Font.Light; text: full.n ? app.deg(full.n.temp) : "" }
                Column {
                    anchors.right: parent.right; y: 34; spacing: 4
                    Row { spacing: 4; Ic { name: "arrow_upward"; size: 28; anchors.verticalCenter: parent.verticalCenter } T { font.pixelSize: 30; font.bold: true; text: app.m ? app.deg(app.m.days[0].hi) : "" } }
                    Row { spacing: 4; Ic { name: "arrow_upward"; size: 28; rotation: 180; opacity: 0.75; anchors.verticalCenter: parent.verticalCenter } T { font.pixelSize: 30; color: "#d8ffffff"; text: app.m ? app.deg(app.m.days[0].lo) : "" } }
                }
                T { x: 272; y: 136; kind: "title"; width: parent.width - 272; text: full.n ? Wx.words(full.n.code, full.n.day) : "" }
                T { x: 272; y: 176; width: parent.width - 272; color: "#d8ffffff"; text: full.n ? "Feels like " + app.deg(full.n.feels) : "" }
            }
            Line { width: parent.width }
            Soon { visible: app.m !== null && app.m.wetSoon; width: parent.width }
            Card {
                title: "Next 24 hours"; room_: 232
                Hours { x: 6; width: parent.width - 12; height: 224; from: app.m ? app.m.from : 0; columns: 12; step: 2 }
            }
            Card {
                title: app.m ? "Next " + app.m.days.length + " days" : ""; room_: app.m ? app.m.days.length * 64 + 8 : 0
                Column {
                    width: parent.width
                    Repeater { model: app.m ? app.m.days : []; DayRow { day: modelData; width: parent ? parent.width : 0; onClicked: app.openDay(index) } }
                }
            }
            Details { width: parent.width }
            T { width: parent.width; horizontalAlignment: Text.AlignHCenter; kind: "small"; text: "Weather data by Open-Meteo.com (CC BY 4.0)" }
        }
    }
    Rectangle {                                    // where in the page one is
        visible: scroll.moving && scroll.contentHeight > scroll.height; anchors.right: parent.right; anchors.rightMargin: 4; width: 6; radius: 3; color: "#80ffffff"
        height: scroll.height * scroll.height / Math.max(1, scroll.contentHeight); y: scroll.y + scroll.contentY / Math.max(1, scroll.contentHeight) * scroll.height
    }
}
