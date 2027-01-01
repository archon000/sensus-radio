// one of the details: what it is, its value, a word about it
import QtQuick 2.0

Rectangle {
    id: f
    property string icon: ""
    property string title: ""
    property string value: ""
    property string more: ""
    property int turn: -1                         // the way the wind blows; -1: no arrow
    height: 132; radius: 20; color: "#2a000000"
    Ic { x: 16; y: 14; size: 26; opacity: 0.85; name: f.icon }
    T { x: 50; y: 14; width: parent.width - 60; kind: "small"; text: f.title }
    T { x: 18; y: 46; width: parent.width - (f.turn >= 0 ? 78 : 30); font.pixelSize: 32; font.bold: true; text: f.value }
    T { x: 18; y: 92; width: parent.width - 30; kind: "small"; text: f.more }
    Ic { visible: f.turn >= 0; x: parent.width - 58; y: 46; size: 40; name: "navigation"; rotation: f.turn }
}
