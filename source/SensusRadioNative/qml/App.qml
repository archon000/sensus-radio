// the app: asks the service, keeps what the screens show, and says which screen that is
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: app
    property string base: "http://127.0.0.1:47130/api/"
    property bool tile: false                     // the half screen
    property bool onScreen: true
    signal fullScreenAsked()

    property var st: null                         // the service's state, null until it answers
    property var places: []                       // of the state, but only new when something in it is: a list made anew jumps to its top
    property var m: null                          // the weather, from Wx.build
    property var line: ({ icon: "", text: "" })
    property var raw: null
    property int stamp: 0
    property double now: 0
    property int silent: 0                        // how often the service did not answer
    property string page: ""                      // "" the weather; places, search, settings, day
    property int dayShown: 0
    property bool refreshing: false
    property int tries: 0
    property string toast: ""

    property var place: chosen()
    property bool isCar: place !== null && place.id === 1
    property var sky: m ? m.sky : ["#24507e", "#457ba6"]
    property bool starry: m !== null && !m.now.day && m.now.code >= 0 && m.now.code <= 1 && !m.low
    property bool old: raw !== null && raw.at > 0 && now - raw.at > 7200

    // the units: as chosen here, or as in the car's own settings, or metric
    property bool fahrenheit: pick("temp", "f", "temp")
    property bool half: pick("clock", "12", "clock")
    property string speedUnit: !st ? "km/h" : st.settings.wind === "ms" ? "m/s" : pick("wind", "mph", "speed") ? "mph" : "km/h"
    property bool inches: st !== null && st.settings.rain === "in"
    function pick(key, value, unit) { return st !== null && (st.settings[key] === value || (st.settings[key] === "auto" && st.unit !== null && st.unit[unit] === 1)) }

    function deg(c) { var v = Math.round(fahrenheit ? c * 1.8 + 32 : c); return (v === 0 ? 0 : v) + "°" }
    function windValue(kmh) { return Math.round(speedUnit === "mph" ? kmh / 1.609344 : speedUnit === "m/s" ? kmh / 3.6 : kmh) }
    function speed(kmh) { return windValue(kmh) + " " + speedUnit }
    function rain(mm) { if (inches) { var i = mm / 25.4; return (i > 0 && i < 0.01 ? "0.01" : i.toFixed(2)) + " in" } return (mm > 0 && mm < 10 ? mm.toFixed(1) : Math.round(mm)) + " mm" }
    function distance(v) { if (speedUnit === "mph") { var mi = v / 1609.344; return (mi < 10 ? mi.toFixed(1) : Math.round(mi)) + " mi" } return v < 1000 ? Math.round(v / 100) * 100 + " m" : Math.round(v / 1000) + " km" }
    function local(t) { return new Date((t + (m ? m.zone : 0)) * 1000) }      // read with the UTC functions: the time at the place, not in the car
    function two(n) { return n < 10 ? "0" + n : "" + n }
    function clock(t) { var d = local(t), h = d.getUTCHours(); return half ? (h % 12 || 12) + ":" + two(d.getUTCMinutes()) + (h < 12 ? " am" : " pm") : two(h) + ":" + two(d.getUTCMinutes()) }
    function hour(t) { var h = local(t).getUTCHours(); return half ? (h % 12 || 12) + (h < 12 ? " am" : " pm") : two(h) }
    function dayName(t, long_) {
        var n = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"][local(t).getUTCDay()]
        return m && m.days.length && t === m.days[0].t ? "Today" : long_ ? n : n.slice(0, 3)
    }
    function date(t) { var d = local(t); return d.getUTCDate() + " " + ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"][d.getUTCMonth()] }
    function age() {
        if (!raw || !raw.at) return ""
        var a = now - raw.at
        return a < 90 ? "Updated just now" : a < 3600 ? "Updated " + Math.round(a / 60) + " min ago" : a < 172800 ? "Updated " + Math.round(a / 3600) + " h ago" : "Updated " + Math.round(a / 86400) + " days ago"
    }

    function chosen() { if (st) for (var i = 0; i < st.places.length; i++) if (st.places[i].id === st.selected) return st.places[i]; return null }

    // ---- the service

    function request(method, path, done) {
        var xhr = new XMLHttpRequest()
        xhr.onreadystatechange = function () {
            if (xhr.readyState !== 4) return
            var o = null
            try { o = JSON.parse(xhr.responseText) } catch (e) { o = null }
            if (done) done(o)
        }
        xhr.open(method, base + path)
        xhr.send()
    }
    function send(path, done) {
        request("POST", path, function (r) { if (r && !r.ok) app.say(r.error); poll(); if (done) done(r) })
    }
    function poll() {
        request("GET", "state", function (s) {
            if (!s) { silent++; return }
            silent = 0
            var minute = Math.floor(now / 60)
            now = s.now
            if (JSON.stringify(s.places) !== JSON.stringify(places)) places = s.places
            st = s
            if (s.stamp !== stamp) fetch(s.stamp)
            else if (Math.floor(s.now / 60) !== minute) rebuild()
            if (refreshing && s.tries !== tries) { refreshing = false; if (s.error !== "") say(reason()) }
        })
    }
    function fetch(want) {
        request("GET", "forecast", function (f) {
            if (!f) return
            raw = f; stamp = f.stamp
            rebuild()
        })
    }
    function rebuild() {
        var o = raw && place && raw.id === place.id ? Wx.build(raw.data, raw.air, raw.at, now) : null
        m = o
        line = o ? Wx.line(o, now, { clock: clock, speed: speed, distance: distance }) : { icon: "", text: "" }
        if (!o && page === "day") page = ""
    }
    onFahrenheitChanged: rebuild()
    onHalfChanged: rebuild()
    onSpeedUnitChanged: rebuild()

    // why there is no newer forecast, in few words
    function reason() {
        if (!st || st.error === "") return ""
        if (st.error.indexOf("clock") >= 0) return "The secure connection failed. Is the car's date right?"
        if (st.error.indexOf("answer") >= 0) return st.error
        return "No connection to the weather service"
    }
    function refresh() { if (refreshing || !st) return; refreshing = true; tries = st.tries; send("refresh", function (r) { if (!r || !r.ok) refreshing = false }) }
    function say(text) { toast = text; toastTime.restart() }
    function openDay(i) { dayShown = i; page = "day" }

    Timer { interval: app.st && app.st.busy === "" && app.m && !app.refreshing ? 3000 : 1000; repeat: true; triggeredOnStart: true; running: app.onScreen; onTriggered: app.poll() }
    Timer { id: toastTime; interval: 5000; onTriggered: app.toast = "" }

    // ---- the screens

    Loader { anchors.fill: parent; visible: app.page === ""; source: !app.st ? "" : !app.place || !app.m ? "Welcome.qml" : app.tile ? "Half.qml" : "Full.qml" }
    Loader { anchors.fill: parent; source: app.page === "places" ? "Places.qml" : app.page === "search" ? "Search.qml" : app.page === "settings" ? "Settings.qml" : app.page === "day" ? "Day.qml" : "" }

    T {
        visible: !app.st; anchors.centerIn: parent; width: parent.width - 80; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
        text: app.silent < 15 ? "Starting..." : "The app's service does not answer. Close the app and open it again."
    }
    Rectangle {
        visible: app.toast !== ""; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 20
        width: Math.min(parent.width - 40, said.implicitWidth + 56); height: said.height + 32; radius: 16; color: "#f0101820"
        T { id: said; anchors.centerIn: parent; width: Math.min(implicitWidth, app.width - 96); wrapMode: Text.Wrap; maximumLineCount: 3; horizontalAlignment: Text.AlignHCenter; text: app.toast }
        MouseArea { anchors.fill: parent; onClicked: app.toast = "" }
    }
}
