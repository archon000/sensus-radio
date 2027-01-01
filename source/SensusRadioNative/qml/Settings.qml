import QtQuick 2.0

Item {
    id: pg
    Head { id: head; title: "Settings"; onBack: app.page = "" }
    Flickable {
        y: head.height; width: parent.width; height: parent.height - y; clip: true; boundsBehavior: Flickable.StopAtBounds
        contentWidth: width; contentHeight: col.height + 30; flickableDirection: Flickable.VerticalFlick
        Column {
            id: col
            x: 24; width: parent.width - 48; spacing: 12
            Choice { key: "temp"; title: "Temperature"; values: ["auto", "c", "f"]; names: ["As the car", "°C", "°F"] }
            Choice { key: "wind"; title: "Wind and distance"; values: ["auto", "kmh", "ms", "mph"]; names: ["As the car", "km/h", "m/s", "mph"] }
            Choice { key: "clock"; title: "Clock"; values: ["auto", "24", "12"]; names: ["As the car", "24 h", "12 h"] }
            Choice { key: "rain"; title: "Rain"; values: ["mm", "in"]; names: ["mm", "inches"] }
            Item {
                width: parent.width; height: 96
                T { x: 4; y: 8; text: "Go online" }
                T { x: 4; y: 42; kind: "small"; width: parent.width - 200; wrapMode: Text.Wrap; text: "Uses the car's internet connection" }
                Rectangle {
                    property bool on: app.st !== null && app.st.online
                    anchors.right: parent.right; y: 16; width: 116; height: 60; radius: 30; color: on ? "#ffffff" : "#40000000"; border.width: 2; border.color: "#b0ffffff"
                    Rectangle { width: 44; height: 44; radius: 22; y: 8; x: parent.on ? parent.width - 52 : 8; color: parent.on ? "#1f6db3" : "#ffffff"; Behavior on x { NumberAnimation { duration: 120 } } }
                    MouseArea { objectName: "online"; anchors.fill: parent; onClicked: app.send("online?on=" + (parent.on ? 0 : 1)) }
                }
            }
            T { visible: app.st !== null && app.st.error !== ""; width: parent.width; kind: "small"; wrapMode: Text.Wrap; color: "#ffe3a6"; text: app.st ? "Last problem: " + app.st.error : "" }
            T {
                width: parent.width; kind: "small"; wrapMode: Text.Wrap; lineHeight: 1.15
                text: "Weather " + (app.st ? app.st.version : "") + "\nForecasts: Open-Meteo.com (CC BY 4.0), free for non-commercial use. It gets the position of the place shown, rounded to about 1 km, and nothing else about you or the car.\nPlace names: GeoNames (CC BY 4.0). Weather pictures: Meteocons by Bas Milius (MIT)."
            }
        }
    }
}
