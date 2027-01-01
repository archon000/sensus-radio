// the name of the place and how old the forecast is; leads to the places
import QtQuick 2.0

Item {
    property int most: 400
    width: Math.min(most, Math.max(name.implicitWidth, when.implicitWidth) + 92); height: 72
    Rectangle { anchors.fill: parent; radius: 16; color: "#48ffffff"; visible: touch.pressed }
    Ic { x: 10; name: app.isCar ? "my_location" : "place"; size: 34; anchors.verticalCenter: parent.verticalCenter }
    T { id: name; kind: "title"; font.pixelSize: 30; x: 54; y: 5; width: Math.min(implicitWidth, parent.most - 92); text: app.place ? app.place.name : "" }
    Ic { x: 54 + name.width + 2; y: 13; name: "chevron_right"; size: 30 }
    T { id: when; kind: "small"; x: 54; y: 42; color: app.old ? "#ffd98a" : "#d8ffffff"; width: Math.min(implicitWidth, parent.most - 60)
        text: app.st && !app.st.online ? "Offline: turned off in the settings" : app.st && app.st.error !== "" && app.raw && app.raw.at > 0 && app.now - app.raw.at > 1200 ? app.age() + ", no connection" : app.age() }
    MouseArea { id: touch; objectName: "place"; anchors.fill: parent; onClicked: app.page = "places" }
}
