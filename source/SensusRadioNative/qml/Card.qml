// a darker pane on the sky with a heading
import QtQuick 2.0

Rectangle {
    property string title: ""
    default property alias inside: room.children
    property int room_: 0                         // the height of what is inside
    width: parent ? parent.width : 0; height: room_ + (title === "" ? 0 : 44); radius: 20; color: "#2a000000"
    T { visible: parent.title !== ""; x: 20; y: 12; kind: "small"; font.bold: true; text: parent.title }
    Item { id: room; y: parent.title === "" ? 0 : 44; width: parent.width; height: parent.room_ }
}
