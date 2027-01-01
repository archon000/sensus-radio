// the places, each with its weather now
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: pg
    property var seen: ({})                       // by id: the weather there
    property int stamp: -1
    property bool editing: false
    property bool hasCar: { for (var i = 0; app.st && i < app.st.places.length; i++) if (app.st.places[i].id === 1) return true; return false }
    Component.onCompleted: { app.request("POST", "overview", null); look() }
    function look() {
        app.request("GET", "overview", function (o) {
            var s = {}, i, c, d
            if (!o || o.stamp === pg.stamp) return
            pg.stamp = o.stamp
            for (i = 0; i < o.ids.length; i++) {
                c = o.data[i] ? o.data[i].current : null; d = o.data[i] ? o.data[i].daily : null
                if (c && typeof c.temperature_2m === "number") s[o.ids[i]] = { temp: c.temperature_2m, code: c.weather_code, day: c.is_day === 1, hi: d ? Math.max(c.temperature_2m, Wx.at(d.temperature_2m_max, 0, c.temperature_2m)) : null, lo: d ? Math.min(c.temperature_2m, Wx.at(d.temperature_2m_min, 0, c.temperature_2m)) : null }
            }
            pg.seen = s
        })
    }
    Timer { interval: 1000; repeat: true; running: app.onScreen; onTriggered: pg.look() }

    Head { id: head; title: "Places"; onBack: app.page = "" }
    Btn { objectName: "edit"; visible: app.st !== null && app.st.places.length > 0; anchors.right: parent.right; anchors.rightMargin: 14; y: (head.height - height) / 2; height: 60; label: pg.editing ? "Done" : "Edit"; onClicked: pg.editing = !pg.editing }
    ListView {
        id: list
        x: 16; y: head.height; width: parent.width - 32; height: parent.height - y; clip: true; boundsBehavior: Flickable.StopAtBounds
        model: app.places
        spacing: 10
        footer: Column {
            width: list.width; spacing: 10
            Item { width: 1; height: 1 }
            Btn { objectName: "find"; width: list.width; height: 76; icon: "search"; label: "Find a place"; onClicked: app.page = "search" }
            Btn { objectName: "car"; visible: !pg.hasCar; width: list.width; height: 76; icon: "my_location"; label: "Where the car is"; onClicked: app.send("add/car", function (r) { if (r && r.ok) app.page = "" }) }
            Item { width: 1; height: 10 }
        }
        delegate: Rectangle {
            property var w: pg.seen[modelData.id] || null
            property bool chosen: app.st !== null && modelData.id === app.st.selected
            width: list.width; height: 92; radius: 20; color: touch.pressed ? "#48ffffff" : chosen ? "#40ffffff" : "#2a000000"
            Ic { x: 18; size: 32; name: modelData.id === 1 ? "my_location" : "place"; anchors.verticalCenter: parent.verticalCenter }
            T { x: 64; y: 14; kind: "head"; font.pixelSize: 27; width: parent.width - 64 - 250; text: modelData.name }
            T { x: 64; y: 51; kind: "small"; width: parent.width - 64 - 250; text: modelData.sub !== "" ? modelData.sub : modelData.id === 1 ? "Follows the car" : "" }
            Pic { visible: !pg.editing && parent.w !== null; x: parent.width - 236; size: 64; code: parent.w ? parent.w.code : -1; day: parent.w ? parent.w.day : true; anchors.verticalCenter: parent.verticalCenter }
            T { visible: !pg.editing && parent.w !== null; x: parent.width - 166; width: 84; horizontalAlignment: Text.AlignRight; font.pixelSize: 38; anchors.verticalCenter: parent.verticalCenter; text: parent.w ? app.deg(parent.w.temp) : "" }
            Column {
                visible: !pg.editing && parent.w !== null && parent.w.hi !== null; x: parent.width - 74; anchors.verticalCenter: parent.verticalCenter
                T { kind: "small"; color: "#ffffff"; font.bold: true; text: parent.visible ? app.deg(parent.parent.w.hi) : "" }
                T { kind: "small"; text: parent.visible ? app.deg(parent.parent.w.lo) : "" }
            }
            MouseArea { id: touch; objectName: "at:" + modelData.id; anchors.fill: parent; enabled: !pg.editing; onClicked: { app.send("select?id=" + modelData.id); app.page = "" } }
            Btn { objectName: "remove:" + modelData.id; visible: pg.editing; anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; icon: "delete"; label: "Remove"; onClicked: app.send("remove?id=" + modelData.id) }
        }
    }
}
