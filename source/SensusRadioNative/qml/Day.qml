// one day: its hours and what it brings
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: pg
    property var d: app.m ? app.m.days[Math.min(app.dayShown, app.m.days.length - 1)] : null
    property int from: first()
    property bool today: d !== null && d.t === app.m.days[0].t
    function first() { if (app.m && d) for (var i = 0; i < app.m.hours.length; i++) if (app.m.hours[i].t >= d.t) return i; return 0 }
    function hoursLeft() { return app.m ? Math.min(24, app.m.hours.length - from) : 0 }

    Head { id: head; title: pg.d ? app.dayName(pg.d.t, true) : ""; sub: pg.d ? app.date(pg.d.t) : ""; onBack: app.page = "" }
    Row {
        anchors.right: parent.right; anchors.rightMargin: 12; y: (head.height - 72) / 2
        Btn { objectName: "before"; kind: "icon"; icon: "chevron_left"; iconSize: 46; on: app.dayShown > 0; onClicked: app.dayShown-- }
        Btn { objectName: "after"; kind: "icon"; icon: "chevron_right"; iconSize: 46; on: app.m !== null && app.dayShown < app.m.days.length - 1; onClicked: app.dayShown++ }
    }
    Column {
        visible: pg.d !== null
        x: app.tile ? 12 : 20; width: parent.width - 2 * x; y: head.height + (app.tile ? 0 : 6); spacing: app.tile ? 8 : 14
        Item {
            width: parent.width; height: app.tile ? 92 : 142
            Pic { x: 6; y: app.tile ? -8 : -6; size: app.tile ? 104 : 158; code: pg.d ? pg.d.code : -1 }
            T { x: app.tile ? 122 : 210; y: app.tile ? 6 : 18; kind: "title"; font.pixelSize: app.tile ? 28 : 36; width: parent.width - x; text: pg.d ? Wx.words(pg.d.code, true) : "" }
            Row {
                x: app.tile ? 122 : 210; y: app.tile ? 46 : 72; spacing: 22
                T { font.pixelSize: app.tile ? 26 : 34; font.bold: true; text: pg.d ? "High " + app.deg(pg.d.hi) : "" }
                T { font.pixelSize: app.tile ? 26 : 34; color: "#d8ffffff"; text: pg.d ? "Low " + app.deg(pg.d.lo) : "" }
                T { visible: app.tile && pg.d !== null && pg.d.mm > 0; font.pixelSize: 26; color: "#a8dcff"; text: pg.d ? app.rain(pg.d.mm) : "" }
            }
        }
        Card {
            title: app.tile ? "" : "Hour by hour"; room_: app.tile ? 214 : 246
            Hours { x: 6; y: app.tile ? 10 : 0; width: parent.width - 12; height: app.tile ? 200 : 238; from: pg.from; nowFirst: false; step: 2; columns: Math.min(12, Math.max(2, Math.ceil(pg.hoursLeft() / 2))) }
        }
        Grid {
            visible: !app.tile; columns: 3; spacing: 12; width: parent.width
            property real w: (width - 24) / 3
            Fact { width: parent.w; icon: "water_drop"; title: pg.d && pg.d.snow > 0 ? "Snow" : "Rain"; value: !pg.d ? "" : pg.d.snow > 0 ? (app.inches ? (pg.d.snow / 2.54).toFixed(1) + " in" : pg.d.snow.toFixed(1) + " cm") : app.rain(pg.d.mm); more: pg.d && pg.d.prob >= 0 ? "Chance " + pg.d.prob + "%" : "" }
            Fact { width: parent.w; icon: "air"; title: "Wind"; value: pg.d ? app.speed(pg.d.wind) : ""; more: pg.d ? "Gusts " + app.windValue(pg.d.gust) + ", from " + Wx.compass(pg.d.dir) : ""; turn: pg.d ? (pg.d.dir + 180) % 360 : -1 }
            Fact { width: parent.w; icon: "wb_sunny"; title: "UV index"; value: pg.d ? "" + Math.round(pg.d.uv) : ""; more: pg.d ? Wx.uv(pg.d.uv) : "" }
            Fact { width: parent.w; icon: "wb_twilight"; title: "Sunrise"; value: pg.d && pg.d.rise ? app.clock(pg.d.rise) : "-" }
            Fact { width: parent.w; icon: "wb_twilight"; title: "Sunset"; value: pg.d && pg.d.set ? app.clock(pg.d.set) : "-" }
            Fact { width: parent.w; icon: "wb_sunny"; title: "Daylight"; value: pg.d && pg.d.set > pg.d.rise ? Math.floor((pg.d.set - pg.d.rise) / 3600) + " h " + Math.floor((pg.d.set - pg.d.rise) % 3600 / 60) + " min" : "-" }
        }
    }
}
