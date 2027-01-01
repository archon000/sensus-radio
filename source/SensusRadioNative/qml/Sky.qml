// the sky behind everything: two colours that change softly, and some stars in a clear night
import QtQuick 2.0

Rectangle {
    id: sky
    property var colours: ["#3a4f66", "#5f758a"]
    property bool stars: false
    property color top_: colours[0]
    property color bottom_: colours[1]
    Behavior on top_ { ColorAnimation { duration: 700 } }
    Behavior on bottom_ { ColorAnimation { duration: 700 } }
    gradient: Gradient {
        GradientStop { position: 0; color: sky.top_ }
        GradientStop { position: 1; color: sky.bottom_ }
    }
    Repeater {
        model: sky.stars ? 26 : 0
        Rectangle {
            property real a: (index * 0.61803) % 1
            property real b: (index * 0.41421 + 0.13) % 1
            x: 12 + a * (sky.width - 24); y: 8 + b * sky.height * 0.42
            width: index % 5 === 0 ? 4 : 3; height: width; radius: width / 2; color: "#ffffff"; opacity: 0.12 + 0.4 * ((index * 0.7548) % 1)
        }
    }
}
