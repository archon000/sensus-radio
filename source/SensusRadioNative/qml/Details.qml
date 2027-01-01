// the details of now, three in a row
import QtQuick 2.0
import "Wx.js" as Wx

Grid {
    id: g
    columns: 3; spacing: 12
    property real w: (width - 24) / 3
    property var n: app.m ? app.m.now : null
    property var d: app.m ? app.m.days[0] : null
    property var air: app.m ? Wx.air(app.m) : null
    Fact { width: g.w; icon: "air"; title: "Wind"; value: g.n ? app.speed(g.n.wind) : ""; more: g.n ? "Gusts " + app.windValue(g.n.gust) + ", from " + Wx.compass(g.n.dir) : ""; turn: g.n ? (g.n.dir + 180) % 360 : -1 }
    Fact { width: g.w; icon: "water_drop"; title: "Today"; value: g.d ? (g.d.snow > 0 ? (app.inches ? (g.d.snow / 2.54).toFixed(1) + " in" : g.d.snow.toFixed(1) + " cm") : app.rain(g.d.mm)) : ""
           more: g.d ? (g.d.snow > 0 ? "of snow" : g.d.mm > 0 ? "of rain" : "No rain") : "" }
    Fact { width: g.w; icon: "wb_twilight"; title: "Sun"; value: g.d && g.d.rise ? (app.now < g.d.rise ? app.clock(g.d.rise) : app.clock(g.d.set)) : "-"
           more: g.d && g.d.rise ? (app.now < g.d.rise ? "Sunrise, sets " + app.clock(g.d.set) : "Sunset, rose " + app.clock(g.d.rise)) : "" }
    Fact { width: g.w; icon: "opacity"; title: "Humidity"; value: g.n && g.n.hum >= 0 ? g.n.hum + "%" : "-"; more: g.n && g.n.hum >= 0 ? "Dew point " + app.deg(dew(g.n.temp, g.n.hum)) : ""
           function dew(t, h) { var a = Math.log(Math.max(1, h) / 100) + 17.625 * t / (243.04 + t); return 243.04 * a / (17.625 - a) } }
    Fact { width: g.w; icon: "visibility"; title: "Visibility"; value: g.n && g.n.vis >= 0 ? app.distance(g.n.vis) : "-"; more: !g.n || g.n.vis < 0 ? "" : g.n.vis < 1000 ? "Fog" : g.n.vis < 4000 ? "Poor" : g.n.vis < 10000 ? "Moderate" : "Good" }
    Fact { width: g.w; icon: "wb_sunny"; title: "UV index"; value: g.n ? "" + Math.round(g.n.uv) : ""; more: g.d && g.n ? Wx.uv(g.n.uv) + ", max " + Math.round(g.d.uv) : "" }
    Fact { width: g.w; icon: "compress"; title: "Pressure"; value: g.n && g.n.press > 0 ? Math.round(g.n.press) + " hPa" : "-"; more: !g.n || g.n.press <= 0 ? "" : g.n.press < 1000 ? "Low" : g.n.press > 1020 ? "High" : "Normal" }
    Fact { width: g.w; icon: "cloud_queue"; title: "Clouds"; value: g.n && g.n.cloud >= 0 ? g.n.cloud + "%" : "-"; more: "of the sky" }
    Fact { width: g.w; icon: "eco"; title: "Air quality"; value: g.air ? g.air.words : "-"; more: g.air ? "European index " + g.air.value : "Not known here" }
}
