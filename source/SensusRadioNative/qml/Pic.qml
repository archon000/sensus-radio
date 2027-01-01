// the picture of a weather
import QtQuick 2.0
import "Wx.js" as Wx

Image {
    property int code: -1
    property bool day: true
    property int size: 48
    property string name: Wx.picture(code, day)
    width: size; height: size; smooth: true
    source: name === "" ? "" : "wx/" + name + (size > 72 ? "-256.png" : "-64.png")
}
