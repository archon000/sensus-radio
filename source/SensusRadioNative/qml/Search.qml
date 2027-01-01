// finds a place, with a keyboard of its own: the unit gives apps none. The table of places answers while one types;
// only "Search the internet" goes online.
import QtQuick 2.0

Item {
    id: pg
    property string text: ""
    property var results: []
    property bool online: false                   // the results come from the internet
    property bool waiting: false
    property string note: ""
    property int keyH: app.tile ? 46 : 70
    property int gap: app.tile ? 6 : 8

    function press(k) {
        if (k === "DEL") text = text.slice(0, -1)
        else if (text.length < 40) text += k
        online = false; waiting = false; note = ""
        later.restart()
    }
    function look() {
        var asked = text
        if (text === "") { results = []; return }
        app.request("GET", "search?q=" + encodeURIComponent(asked), function (r) { if (r && asked === pg.text && !pg.online) pg.results = r.results })
    }
    function internet() {
        online = true; waiting = true; results = []; note = ""
        app.send("find?q=" + encodeURIComponent(text), function (r) { if (!r || !r.ok) { pg.waiting = false; pg.online = false; pg.look() } })
    }
    Timer { id: later; interval: 120; onTriggered: pg.look() }
    Timer {
        interval: 500; repeat: true; running: pg.waiting
        onTriggered: app.request("GET", "found", function (r) {
            if (!r || r.busy || !pg.waiting) return
            pg.waiting = false; pg.results = r.results
            pg.note = r.error !== "" ? "No connection to the search" : r.results.length ? "" : "Nothing found with that name"
        })
    }

    Btn { objectName: "back"; x: 8; y: app.tile ? 4 : 10; height: field.height; kind: "icon"; icon: "arrow_back"; onClicked: app.page = app.st && app.st.places.length ? "places" : "" }
    Rectangle {
        id: field
        x: 88; y: app.tile ? 4 : 10; width: parent.width - 104; height: app.tile ? 58 : 72; radius: 18; color: "#40000000"; border.width: 2; border.color: "#90ffffff"
        Ic { x: 16; size: 32; name: "search"; anchors.verticalCenter: parent.verticalCenter }
        T { x: 62; width: parent.width - 80; font.pixelSize: 28; elide: Text.ElideLeft; color: pg.text === "" ? "#c0ffffff" : "#ffffff"; anchors.verticalCenter: parent.verticalCenter; text: pg.text === "" ? "Town or city" : pg.text + "|" }
    }
    ListView {
        id: list
        x: 16; y: field.y + field.height + 8; width: parent.width - 32; height: keys.y - y - 8; clip: true; boundsBehavior: Flickable.StopAtBounds; spacing: 6
        model: pg.results
        delegate: Rectangle {
            width: list.width; height: app.tile ? 56 : 72; radius: 16; color: touch.pressed ? "#48ffffff" : "#2a000000"
            T { x: 20; id: nm; y: app.tile ? 13 : 8; kind: "head"; width: app.tile ? Math.min(implicitWidth, parent.width * 0.5) : parent.width - 40; text: modelData.name }
            T { x: app.tile ? 32 + nm.width : 20; y: app.tile ? 17 : 40; kind: "small"; width: parent.width - x - 16; text: modelData.sub }
            MouseArea { id: touch; objectName: "found:" + index; anchors.fill: parent
                onClicked: app.send("add?name=" + encodeURIComponent(modelData.name) + "&sub=" + encodeURIComponent(modelData.sub) + "&lat=" + modelData.lat + "&lon=" + modelData.lon, function (r) { if (r && r.ok) app.page = "" }) }
        }
        footer: Item {
            width: list.width; height: ask.visible ? ask.height + 12 : hint.visible ? 60 : 0
            Btn { id: ask; objectName: "internet"; visible: pg.text.length > 1 && !pg.online; y: 6; width: list.width; height: app.tile ? 54 : 66; icon: "search"; iconSize: 28; label: pg.results.length ? "Not there? Search the internet" : "Search the internet"; onClicked: pg.internet() }
            T { id: hint; visible: !ask.visible && (pg.waiting || pg.note !== "" || pg.text === ""); x: 12; y: 14; width: list.width - 24; wrapMode: Text.Wrap; color: "#d8ffffff"
                text: pg.waiting ? "Searching..." : pg.note !== "" ? pg.note : app.tile ? "Add a comma to say where: paris, texas" : "Type the first letters. To say which one you mean, add a comma and the region or country: paris, texas" }
        }
    }
    Column {
        id: keys
        anchors.bottom: parent.bottom; anchors.bottomMargin: 10; x: 10; width: parent.width - 20; spacing: pg.gap
        Repeater {
            model: [["q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "å"], ["a", "s", "d", "f", "g", "h", "j", "k", "l", "ö", "ä"], ["z", "x", "c", "v", "b", "n", "m", "-", ",", "DEL"], [" "]]
            Row {
                id: line
                property var row_: modelData
                property real unit_: (keys.width - 10 * pg.gap) / 11
                spacing: pg.gap; anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
                Repeater {
                    model: line.row_
                    Rectangle {
                        objectName: "key:" + modelData
                        width: modelData === " " ? line.unit_ * 6 : modelData === "DEL" ? line.unit_ * 2 + pg.gap : line.unit_; height: pg.keyH; radius: 12
                        color: hit.pressed ? "#80ffffff" : "#30ffffff"
                        Ic { visible: modelData === "DEL"; anchors.centerIn: parent; size: 32; name: "backspace" }
                        T { visible: modelData !== "DEL"; anchors.centerIn: parent; font.pixelSize: modelData === " " ? 20 : 28; text: modelData === " " ? "space" : modelData }
                        MouseArea { id: hit; anchors.fill: parent; onClicked: pg.press(modelData) }
                    }
                }
            }
        }
    }
}
