// hours side by side: the time, the picture, the temperature as a curve, the chance of rain
import QtQuick 2.0
import "Wx.js" as Wx

Item {
    id: hrs
    property int from: 0                          // the first, an index into app.m.hours
    property int columns: 12
    property int step: 2
    property bool nowFirst: true                  // the first column is now
    property int picSize: 46
    property var list: app.m ? app.m.hours.slice(from, from + (columns - 1) * step + 1) : []
    property real colW: width / columns
    property int top_: 32 + picSize + 38          // the highest point of the curve
    property int deep: Math.max(10, height - top_ - 42)      // the room of the curve
    property var line: curve()
    property bool wet: { for (var i = 0; i < list.length; i++) if (list[i].prob >= 10) return true; return false }

    function curve() {
        var v = [], i, lo = 99, hi = -99
        if (list.length < 2) return { pts: [], lo: 0, k: 0 }
        for (i = 0; i < list.length; i++) { v.push(i === 0 && nowFirst && app.m ? app.m.now.temp : list[i].temp); lo = Math.min(lo, v[i]); hi = Math.max(hi, v[i]) }
        if (hi - lo < 4) { var mid = (hi + lo) / 2; hi = mid + 2; lo = mid - 2 }
        return { pts: Wx.smooth(v, 2), hi: hi, k: deep / (hi - lo), v: v }
    }
    function py(t) { return top_ + (line.hi - t) * line.k }

    Repeater {
        model: Math.max(0, hrs.line.pts.length - 1)
        Rectangle {
            property real a: hrs.line.pts[index] === undefined ? 0 : hrs.line.pts[index]
            property real b: hrs.line.pts[index + 1] === undefined ? 0 : hrs.line.pts[index + 1]
            property real dx: hrs.colW / hrs.step / 2
            property real dy: (a - b) * hrs.line.k
            property real len: Math.sqrt(dx * dx + dy * dy)
            width: len + 3; height: 5; radius: 2.5; antialiasing: true; smooth: true
            x: hrs.colW / 2 + (index + 0.5) * dx - width / 2; y: hrs.py((a + b) / 2) - height / 2
            rotation: Math.atan2(dy, dx) * 57.29578; color: Wx.colour((a + b) / 2)
        }
    }
    Repeater {
        model: Math.min(hrs.columns, Math.ceil(hrs.list.length / hrs.step))
        Item {
            property var h: hrs.list[index * hrs.step] || hrs.list[0]
            property bool first: index === 0 && hrs.nowFirst
            property int prob: Wx.chance(hrs.list, index * hrs.step, hrs.step)
            property real t: first && app.m ? app.m.now.temp : h.temp
            x: index * hrs.colW; width: hrs.colW; height: hrs.height
            T { anchors.horizontalCenter: parent.horizontalCenter; kind: "small"; font.pixelSize: app.half && hrs.colW < 70 ? 18 : 20; font.bold: parent.first; text: parent.first ? "Now" : app.hour(parent.h.t) }
            Pic { anchors.horizontalCenter: parent.horizontalCenter; y: 28; size: hrs.picSize; code: parent.first && app.m ? app.m.now.code : parent.h.code; day: parent.first && app.m ? app.m.now.day : parent.h.day }
            T { anchors.horizontalCenter: parent.horizontalCenter; anchors.horizontalCenterOffset: 4; y: hrs.py(parent.t) - 38; font.pixelSize: 24; font.bold: true; text: app.deg(parent.t) }
            Rectangle { x: parent.width / 2 - 6; y: hrs.py(parent.t) - 6; width: 12; height: 12; radius: 6; color: "#ffffff" }
            T { visible: parent.prob >= 10; anchors.horizontalCenter: parent.horizontalCenter; y: hrs.height - 28; kind: "small"; color: "#a8dcff"; font.bold: parent.prob >= 50; text: parent.prob + "%" }
        }
    }
}
