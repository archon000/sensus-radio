// what is shown while there is no weather: the question before going online, choosing the first place, waiting, or what is wrong
import QtQuick 2.0

Item {
    id: w
    property string need: !app.st ? "" : !app.st.asked ? "online" : !app.place ? "place" : !app.place.known ? "position" : !app.st.online ? "off" : app.st.error !== "" ? "error" : "wait"
    property string gps: app.st ? app.st.gps : "off"

    PlaceButton { visible: app.place !== null && w.need !== "online"; x: 10; y: app.tile ? 2 : 8; most: parent.width - 100 }
    Btn { objectName: "settings"; visible: !app.tile; anchors.right: parent.right; anchors.rightMargin: 12; y: 8; kind: "icon"; icon: "settings"; onClicked: app.page = "settings" }
    Btn { objectName: "full"; visible: app.tile; anchors.right: parent.right; anchors.rightMargin: 12; y: 2; kind: "icon"; icon: "fullscreen"; iconSize: 44; onClicked: app.fullScreenAsked() }

    Column {
        anchors.horizontalCenter: parent.horizontalCenter; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: app.tile ? 14 : 0
        width: parent.width - 96; spacing: app.tile ? 14 : 26
        Pic { visible: !app.tile; anchors.horizontalCenter: parent.horizontalCenter; size: 220; code: w.need === "error" || w.need === "off" ? 3 : 2 }
        T {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; kind: "title"; font.pixelSize: app.tile ? 30 : 38
            text: w.need === "online" ? "The weather for your drive" : w.need === "place" ? "Which place?" : w.need === "position" ? (w.gps === "missing" || w.gps === "none" ? "No position from the car" : "Waiting for the car's position") : w.need === "off" ? "The app is offline"
                : w.need === "error" ? "No weather yet" : "Getting the forecast..."
        }
        T {
            visible: text !== ""; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; font.pixelSize: app.tile ? 22 : 26; color: "#e4ffffff"
            text: w.need === "online" ? "To show it, the app goes online with the car's internet connection. It tells the weather service Open-Meteo only the position of the place shown, rounded to about 1 km."
                : w.need === "place" ? "Search by name, or let it follow the car. You can add more later."
                : w.need === "position" ? (w.gps === "missing" ? "This unit does not give it to apps. Search for a place instead." : w.gps === "none" ? "It may come when the car sees the sky. You can also search for a place." : "This can take a moment.")
                : w.need === "off" ? "Going online is turned off, so there is no forecast."
                : w.need === "error" ? app.reason().replace(/\.$/, "") + ". It is tried again by itself." : ""
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter; spacing: 16
            Btn { objectName: "allow"; visible: w.need === "online" || w.need === "off"; kind: "fill"; label: "Go online"; onClicked: app.send("online?on=1") }
            Btn { objectName: "later"; visible: w.need === "online"; label: "Not now"; onClicked: app.send("online?on=0") }
            Btn { objectName: "find"; visible: w.need === "place" || w.need === "position"; kind: w.need === "place" ? "fill" : "soft"; label: "Find a place"; onClicked: app.page = "search" }
            Btn { objectName: "car"; visible: w.need === "place"; icon: "my_location"; label: "Where the car is"; onClicked: app.send("add/car") }
            Btn { objectName: "again"; visible: w.need === "error"; kind: "fill"; label: "Try again"; onClicked: app.refresh() }
        }
    }
}
