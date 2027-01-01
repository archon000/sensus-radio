// rain or snow in the next three hours, by quarters of an hour
import QtQuick 2.0
import "Wx.js" as Wx

Card {
    id: soon
    title: (app.m ? Wx.falls(app.m.now.code, app.m.now.temp) : "Rain") + " in the next 3 hours"
    room_: 116
    property var list: app.m ? app.m.soon : []
    property real most: { var w = 1; for (var i = 0; i < list.length; i++) w = Math.max(w, list[i].mm); return w }      // 1 mm in 15 min: heavy rain fills the height
    Rectangle { x: 20; y: 80; width: parent.width - 40; height: 2; color: "#50ffffff" }
    Repeater {
        model: soon.list
        Item {
            property real w: (soon.width - 40) / 12
            x: 20 + index * w; width: w; height: 116
            Rectangle { visible: modelData.mm > 0; x: 5; width: parent.width - 10; height: Math.max(5, 72 * Math.sqrt(modelData.mm / soon.most)); y: 80 - height; radius: 5; color: "#8fd0ff" }
            T { visible: index % 4 === 0; kind: "small"; y: 86; text: index === 0 ? "Now" : app.clock(modelData.t) }
        }
    }
}
