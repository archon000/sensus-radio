import QtQuick 2.0

Item {
    id: plane
    width: 768
    height: 1024

    property int safeX: 0
    property int safeY: 0
    property int safeWidth: 0
    property int safeHeight: 0
    property int touchY: 0
    property int layoutState: 0

    signal fullScreenAsked()

    property var stations: []
    property var stationUrls: []
    property var stationLogos: []
    property string playlistStatus: "Loading stations..."


    property string apiBaseUrl: "http://127.0.0.1:47132"
    property string apiUrl: apiBaseUrl + "/api/stations"
    property bool playlistLoaded: false

    function loadStations() {
        var request = new XMLHttpRequest()

        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (request.status !== 200) {
                plane.serviceConnected = false
                plane.lastConnectionError =
                    "HTTP status " + request.status
                if (plane.stations.length === 0)
                    plane.playlistStatus = "Radio service unavailable"
                return
            }

            try {
                plane.serviceConnected = true
                plane.lastConnectionError = "None"
                var response = JSON.parse(request.responseText)

                if (!response.stations || response.stations.length === 0) {
                    if (plane.stations.length === 0)
                        plane.playlistStatus = "No stations loaded"
                    return
                }

                var names = []
                var urls = []
                var logos = []

                for (var i = 0; i < response.stations.length; i++) {
                    names.push(response.stations[i].name)
                    urls.push(response.stations[i].url)
                    logos.push(response.stations[i].logo || "")
                }

                var previousUrl = plane.stationUrls[plane.selected]
                var newSelection = 0

                if (previousUrl) {
                    var found = urls.indexOf(previousUrl)
                    if (found >= 0)
                        newSelection = found
                }
                else if (typeof response.selected === "number" &&
                         response.selected >= 0 &&
                         response.selected < urls.length) {
                    newSelection = response.selected
                }

                // Only replace the list when it changes.
                if (JSON.stringify(urls) !== JSON.stringify(plane.stationUrls)) {
                    plane.suppressSelectionPlayback = true
                    plane.stationUrls = urls
                    plane.stations = names
                    plane.lastStationCount = names.length
                    plane.selected = newSelection
                    plane.suppressSelectionPlayback = false
                }
                if (JSON.stringify(logos) !==
                    JSON.stringify(plane.stationLogos))
                    plane.stationLogos = logos

                plane.playlistLoaded = true
                plane.playlistStatus = ""
            }
            catch (e) {
                if (plane.stations.length === 0)
                    plane.playlistStatus = "Playlist unavailable"
            }
        }

        request.open("GET", apiUrl)
        request.send()
    }

    Timer {
        interval: plane.stations.length === 0 ? 3000 : 15000
        running: true
        repeat: true
        onTriggered: plane.loadStations()
    }
    Component.onCompleted: loadStations()

    property string downloadState: "Unknown"
    property string configurationState: "Unknown"
    property string cacheState: "Unknown"
    property int retrySeconds: 0
    property int lastDownloadCount: 0
    property string lastDownloadError: ""
    property string serviceLog: "Not loaded"
    property string logStatus: ""
    property string audioTestState: "idle"
    property string audioTestError: ""
    property string playbackState: "stopped"
    property string playbackError: ""
    property string viewVersion: "unknown"
    property bool playbackRequestPending: false
    property bool suppressSelectionPlayback: false
    property bool audioTestConfirmed: false
    property string serviceVersion: "unknown"
    property bool updatePending: plane.serviceConnected &&
                                 plane.serviceVersion !== "unknown" &&
                                 plane.viewVersion !== "unknown" &&
                                 plane.serviceVersion !== plane.viewVersion
    property int usbDriveCount: 0
    property string usbStatus: "not-scanned"
    property bool audioTestBusy: audioTestState === "requested" ||
                                 audioTestState === "waiting" ||
                                 audioTestState === "left" ||
                                 audioTestState === "right"

    function audioTestStatusText() {
        if (audioTestState === "requested")
            return "Starting..."
        if (audioTestState === "waiting")
            return "Waiting for audio ownership..."
        if (audioTestState === "left")
            return "Playing left channel..."
        if (audioTestState === "right")
            return "Playing right channel..."
        if (audioTestState === "complete")
            return "Stereo test complete."
        if (audioTestState === "failed")
            return audioTestError.length ? audioTestError : "Audio test failed."
        return "Not run."
    }

    function startAudioTest() {
        if (!audioTestConfirmed)
            return
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return
            if (request.status !== 200) {
                plane.audioTestState = "failed"
                plane.audioTestError =
                    "Audio test request failed (HTTP " + request.status + ")."
                return
            }
            try {
                var response = JSON.parse(request.responseText)
                if (response.ok) {
                    plane.audioTestState = "requested"
                    plane.audioTestError = ""
                    plane.audioTestConfirmed = false
                } else {
                    plane.audioTestError = response.error
                        ? response.error : "Audio test request failed."
                }
            }
            catch (e) {
                plane.audioTestState = "failed"
                plane.audioTestError = "Cannot read audio test response."
            }
        }
        request.open("POST", plane.apiBaseUrl + "/api/audio-test")
        request.send()
    }

    function stopAudioTest() {
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return
            if (request.status !== 200) {
                plane.audioTestError =
                    "Stop request failed (HTTP " + request.status + ")."
                return
            }
            try {
                var response = JSON.parse(request.responseText)
                if (!response.ok)
                    plane.audioTestError = response.error
                        ? response.error : "Could not stop audio test."
            }
            catch (e) {
                plane.audioTestError = "Cannot read stop response."
            }
        }
        request.open("POST", plane.apiBaseUrl + "/api/audio-test/stop")
        request.send()
    }

    function playStation(index) {
        plane.playbackRequestPending = true
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return
            plane.playbackRequestPending = false
            if (request.status !== 200) {
                plane.playbackState = "failed"
                plane.playbackError =
                    "Playback request failed (HTTP " + request.status + ")."
                return
            }
            try {
                var response = JSON.parse(request.responseText)
                if (!response.ok) {
                    plane.playbackState = "failed"
                    plane.playbackError = response.error
                        ? response.error : "Could not start playback."
                } else {
                    plane.playbackState = "starting"
                    plane.playbackError = ""
                }
            }
            catch (e) {
                plane.playbackState = "failed"
                plane.playbackError = "Cannot read playback response."
            }
        }
        request.open("POST", plane.apiBaseUrl + "/api/play?index=" +
                     encodeURIComponent(index))
        request.send()
    }

    function stopPlayback() {
        plane.playbackRequestPending = true
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return
            plane.playbackRequestPending = false
            if (request.status !== 200) {
                plane.playbackError =
                    "Stop request failed (HTTP " + request.status + ")."
                return
            }
            try {
                var response = JSON.parse(request.responseText)
                if (response.ok) {
                    plane.playbackState = "stopped"
                    plane.playbackError = ""
                } else {
                    plane.playbackError = response.error
                        ? response.error : "Could not stop playback."
                }
            }
            catch (e) {
                plane.playbackError = "Cannot read stop response."
            }
        }
        request.open("POST", plane.apiBaseUrl + "/api/playback/stop")
        request.send()
    }

    function togglePlayback() {
        if (plane.playbackRequestPending)
            return
        if (plane.playbackState === "starting" ||
            plane.playbackState === "buffering" ||
            plane.playbackState === "streaming")
            plane.stopPlayback()
        else
            plane.playStation(plane.selected)
    }

    function loadPlaybackStatus() {
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return
            if (request.status !== 200)
                return
            try {
                var response = JSON.parse(request.responseText)
                plane.playbackState = response.state
                    ? response.state : "unknown"
                plane.playbackError = response.error ? response.error : ""
                if (!plane.playbackRequestPending &&
                    typeof response.index === "number" &&
                    response.index >= 0 &&
                    response.index < plane.stations.length) {
                    plane.suppressSelectionPlayback = true
                    plane.selected = response.index
                    plane.suppressSelectionPlayback = false
                }
            }
            catch (e) {
                plane.playbackState = "unknown"
                plane.playbackError = "Cannot read playback status."
            }
        }
        request.open("GET", plane.apiBaseUrl + "/api/player")
        request.send()
    }

    Timer {
        interval: 2000
        running: true
        repeat: true
        onTriggered: plane.loadPlaybackStatus()
    }

    function loadServiceLog() {
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (request.status !== 200) {
                plane.logStatus = "Log unavailable (HTTP " + request.status + ")"
                return
            }

            try {
                var data = JSON.parse(request.responseText)
                plane.serviceLog = data.text ? data.text : "Log is empty"
                plane.logStatus = ""
            }
            catch (e) {
                plane.logStatus = "Cannot read service log"
            }
        }

        request.open("GET", plane.apiBaseUrl + "/api/log")
        request.send()
    }

    function loadDiagnostics() {
        var request = new XMLHttpRequest()

        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (request.status !== 200)
                return

            try {
                var data = JSON.parse(request.responseText)

                plane.downloadState = data.state
                  if (data.state === "success") {
                      plane.urlSaveStatus = ""
                  }
                  else if (data.state === "failed") {
                      plane.urlSaveStatus = "Download failed. See error below."
                  }
                plane.configurationState =
                    data.configured ? "Saved" : "Missing"
                plane.cacheState =
                    data.cache ? "Available" : "Missing"
                plane.retrySeconds = data.retrySeconds
                  plane.lastDownloadCount = data.lastCount
                  plane.lastDownloadError = data.lastError
                plane.audioTestState = data.audioTestState
                    ? data.audioTestState : "idle"
                plane.audioTestError = data.audioTestError
                    ? data.audioTestError : ""
                plane.serviceVersion = data.serviceVersion
                    ? data.serviceVersion : "unknown"
                plane.usbDriveCount = data.usbDriveCount
                    ? data.usbDriveCount : 0
                plane.usbStatus = data.usbStatus
                    ? data.usbStatus : "not-scanned"
            }
            catch (e) {}
        }

        request.open("GET",
                     plane.apiBaseUrl + "/api/diagnostics")
        request.send()
    }

    function retryNow() {
        var request = new XMLHttpRequest()
        request.open("POST",
                     plane.apiBaseUrl + "/api/retry")
        request.send()
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: plane.loadDiagnostics()
    }
    property string savedPlaylistUrl: ""
    property bool editingPlaylistUrl: false
    property string urlSaveStatus: ""

    function loadPlaylistUrl() {
        var request = new XMLHttpRequest()

        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (request.status !== 200)
                return

            try {
                var data = JSON.parse(request.responseText)
                plane.savedPlaylistUrl = data.url
            }
            catch (e) {}
        }

        request.open("GET", plane.apiBaseUrl + "/api/url")
        request.send()
    }

    function savePlaylistUrl(value) {
        var request = new XMLHttpRequest()

        request.onreadystatechange = function() {
            if (request.readyState !== XMLHttpRequest.DONE)
                return

            if (request.status !== 200) {
                var statusError = "Unable to save URL (HTTP " +
                                  request.status + ")."
                plane.urlSaveStatus = statusError
                playlistUrlKeyboard.refuse(statusError)
                return
            }

            try {
                var data = JSON.parse(request.responseText)

                if (data.ok) {
                    plane.savedPlaylistUrl = value
                    plane.editingPlaylistUrl = false
                    playlistUrlKeyboard.visible = false
                    plane.urlSaveStatus = "Saved. Connecting..."
                }
                else {
                    plane.urlSaveStatus = data.error
                    playlistUrlKeyboard.refuse(data.error)
                }
            }
            catch (e) {
                plane.urlSaveStatus = "Unable to read save response."
                playlistUrlKeyboard.refuse(plane.urlSaveStatus)
            }
        }

        request.open(
            "POST",
            plane.apiBaseUrl + "/api/url?url=" +
            encodeURIComponent(value)
        )
        request.send()
    }
    property bool diagnosticsOpen: false
    property bool serviceConnected: false
    property string lastConnectionError: "No connection attempted"
    property int lastStationCount: 0
    property int selected: 0
    onSelectedChanged: {
        if (!plane.suppressSelectionPlayback &&
            plane.playlistLoaded &&
            plane.selected >= 0 &&
            plane.selected < plane.stations.length)
            plane.playStation(plane.selected)
    }

    Rectangle {
        id: panel
        objectName: "radioPanel"

        x: plane.safeX
        y: plane.safeY
        width: plane.safeWidth > 0 ? plane.safeWidth : plane.width
        height: plane.safeHeight > 0 ? plane.safeHeight : plane.height

        color: "#101923"

        Column {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 12

            Text {
                text: "Sensus Radio"
                color: "white"
                font.pixelSize: 34
                font.bold: true
                height: 54
            }

            Row {
                id: radioColumns
                width: parent.width
                height: Math.max(100, parent.height - 66)
                spacing: 16

                // LEFT: selected station and controls
                Column {
                    id: leftColumn
                    width: (radioColumns.width - radioColumns.spacing) * 0.45
                    height: parent.height
                    spacing: 8

                    Text {
                        text: "Current Station"
                        color: "white"
                        font.pixelSize: 25
                        font.bold: true
                        height: 34
                    }

                    Rectangle {
                        width: parent.width
                        height: 72
                        radius: 10
                        color: "#203448"

                        Row {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 10

                            Image {
                                id: currentStationLogo
                                objectName: "currentStationLogo"
                                width: plane.selected >= 0 &&
                                       plane.selected <
                                           plane.stationLogos.length &&
                                       plane.stationLogos[plane.selected]
                                       ? 48 : 0
                                height: 48
                                source: plane.selected >= 0 &&
                                        plane.selected <
                                            plane.stationLogos.length
                                        ? plane.stationLogos[plane.selected]
                                        : ""
                                sourceSize.width: 64
                                sourceSize.height: 64
                                asynchronous: true
                                cache: true
                                fillMode: Image.PreserveAspectFit
                            }

                            Text {
                                width: parent.width -
                                       currentStationLogo.width -
                                       parent.spacing
                                height: parent.height
                                text: plane.stations.length > 0
                                      ? plane.stations[plane.selected]
                                      : plane.playlistStatus
                                color: "white"
                                font.pixelSize: 22
                                font.bold: true
                                verticalAlignment: Text.AlignVCenter
                                wrapMode: Text.WordWrap
                                maximumLineCount: 3
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Row {
                        id: transportControls
                        width: parent.width
                        spacing: 6

                        Rectangle {
                            objectName: "previousStationButton"
                            width: (parent.width - 2 * parent.spacing) / 3
                            height: 48
                            radius: 8
                            color: "#345875"

                            Text {
                                anchors.centerIn: parent
                                text: "Previous"
                                color: "white"
                                font.pixelSize: 14
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (plane.stations.length > 0)
                                        plane.selected =
                                            (plane.selected +
                                             plane.stations.length - 1) %
                                             plane.stations.length
                                }
                            }
                        }

                        Rectangle {
                            objectName: "playbackToggleButton"
                            width: (parent.width - 2 * parent.spacing) / 3
                            height: 48
                            radius: 8
                            color: plane.playbackState === "starting" ||
                                   plane.playbackState === "buffering" ||
                                   plane.playbackState === "streaming"
                                   ? "#754747" : "#1d7891"

                            Text {
                                objectName: "playbackToggleLabel"
                                anchors.centerIn: parent
                                text: plane.playbackState === "starting" ||
                                      plane.playbackState === "buffering" ||
                                      plane.playbackState === "streaming"
                                      ? "Stop" : "Play"
                                color: "white"
                                font.pixelSize: 15
                            }

                            MouseArea {
                                anchors.fill: parent
                                enabled: !plane.playbackRequestPending
                                onClicked: {
                                    plane.togglePlayback()
                                }
                            }
                        }

                        Rectangle {
                            objectName: "nextStationButton"
                            width: (parent.width - 2 * parent.spacing) / 3
                            height: 48
                            radius: 8
                            color: "#345875"

                            Text {
                                anchors.centerIn: parent
                                text: "Next"
                                color: "white"
                                font.pixelSize: 14
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (plane.stations.length > 0)
                                        plane.selected =
                                            (plane.selected + 1) %
                                            plane.stations.length
                                }
                            }
                        }
                    }

                    Text {
                        objectName: "playbackStatus"
                        width: parent.width
                        text: plane.updatePending
                              ? "Update pending: service v" +
                                plane.serviceVersion +
                                ". Lock the car and let it shut down fully."
                              : "Playback: " + plane.playbackState +
                                (plane.playbackError.length
                                 ? "\n" + plane.playbackError : "")
                        color: plane.updatePending ||
                               plane.playbackState === "failed"
                               ? "#ffcc88" : "#c7d9e6"
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        text: "Download speed:\nNot measured"
                        color: "#c7d9e6"
                        font.pixelSize: 15
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        width: parent.width
                        text: "Audio buffer:\nNot measured"
                        color: "#c7d9e6"
                        font.pixelSize: 15
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        width: parent.width
                        height: 44
                        radius: 8
                        color: "#345875"

                        Row {
                            anchors.centerIn: parent
                            spacing: 10

                            Image {
                                source: "icons/settings.png"
                                width: 26
                                height: 26
                                fillMode: Image.PreserveAspectFit
                            }

                            Text {
                                text: "Settings"
                                color: "white"
                                font.pixelSize: 19
                            }
                        }

                        MouseArea {
                            objectName: "diagnosticsButton"
                            anchors.fill: parent
                            onClicked: {
                                plane.diagnosticsOpen = true
                                plane.loadPlaylistUrl()
                                plane.loadServiceLog()
                            }
                        }
                    }
}

                // RIGHT: scrollable playlist
                Column {
                    id: rightColumn
                    width: radioColumns.width -
                           radioColumns.spacing -
                           leftColumn.width
                    height: parent.height
                    spacing: 10

                    Text {
                        text: "Station List (" + plane.stations.length + ")"
                        color: "white"
                        font.pixelSize: 25
                        font.bold: true
                        height: 38
                    }

                    ListView {
                        id: stationList
                        objectName: "stationList"
                        width: parent.width
                        height: Math.max(50, parent.height - 48)
                        clip: true
                        spacing: 6
                        model: plane.stations
                        currentIndex: plane.selected

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 58
                            radius: 8
                            color: index === plane.selected
                                   ? "#23658a" : "#253746"

                            Row {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                Image {
                                    id: stationLogo
                                    objectName: "stationLogo"
                                    width: plane.stationLogos[index] ? 42 : 0
                                    height: 42
                                    source: plane.stationLogos[index] || ""
                                    sourceSize.width: 56
                                    sourceSize.height: 56
                                    asynchronous: true
                                    cache: true
                                    fillMode: Image.PreserveAspectFit
                                }

                                Text {
                                    width: parent.width -
                                           stationLogo.width -
                                           parent.spacing
                                    height: parent.height
                                    text: modelData
                                    color: "white"
                                    font.pixelSize: 18
                                    verticalAlignment: Text.AlignVCenter
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: plane.selected = index
                            }
                        }
                    }
                }
            }
        }
    }


    
    Rectangle {
        id: diagnosticsPanel
        x: plane.safeX
        y: plane.safeY
        width: plane.safeWidth > 0 ? plane.safeWidth : plane.width
        height: plane.safeHeight > 0 ? plane.safeHeight : plane.height
        color: "#101923"
        visible: plane.diagnosticsOpen
        z: 100

        Flickable {
            id: diagnosticsScroll
            objectName: "diagnosticsScroll"
            anchors.fill: parent
            clip: true
            contentWidth: width
            contentHeight: Math.max(
                height,
                diagnosticsBody.y + diagnosticsBody.implicitHeight + 20
            )
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            maximumFlickVelocity: 600
            flickDeceleration: 3000
            interactive: true

            Column {
                id: diagnosticsBody
                x: 24
                y: 20
                width: diagnosticsScroll.width - 48
                spacing: 14

                Row {
                    width: parent.width
                    height: 52

                    Text {
                        objectName: "diagnosticsTitle"
                        text: "Sensus Radio Diagnostics"
                        color: "white"
                        font.pixelSize: 28
                        font.bold: true
                        width: parent.width
                        height: parent.height
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Row {
                    id: diagnosticsColumns
                    width: parent.width
                    spacing: 18

                    // LEFT: longer diagnostic information
                    Column {
                        id: diagnosticsLeft
                        width: (diagnosticsColumns.width -
                                diagnosticsColumns.spacing) * 0.60
                        spacing: 12

                        Text {
                            width: parent.width
                            text: "Playlist status: " +
                                  (plane.playlistLoaded
                                   ? "Loaded (" + plane.stations.length +
                                     " stations)"
                                   : plane.playlistStatus)
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            text: "Playlist URL:"
                            color: "white"
                            font.pixelSize: 19
                        }

                        Text {
                            visible: !plane.editingPlaylistUrl
                            width: parent.width
                            text: plane.savedPlaylistUrl.length > 0
                                  ? plane.savedPlaylistUrl
                                  : "Not configured"
                            color: "#a9c5d8"
                            font.pixelSize: 17
                            wrapMode: Text.WrapAnywhere
                        }

                        Row {
                            spacing: 10

                            Rectangle {
                                width: 145
                                height: 52
                                radius: 8
                                color: "#345875"

                                Text {
                                    anchors.centerIn: parent
                                    text: "Edit URL"
                                    color: "white"
                                    font.pixelSize: 18
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    objectName: "editPlaylistUrlButton"
                                    onClicked: {
                                        plane.urlSaveStatus = ""
                                        plane.editingPlaylistUrl = true
                                        playlistUrlKeyboard.open(
                                            plane.savedPlaylistUrl)
                                    }
                                }
                            }
                        }

                        Text {
                            visible: plane.urlSaveStatus.length > 0
                            width: parent.width
                            text: plane.urlSaveStatus
                            color: "#a9c5d8"
                            font.pixelSize: 17
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Last download error: " +
                                  (plane.lastDownloadError.length > 0
                                   ? plane.lastDownloadError : "None")
                            color: "#ffcc88"
                            font.pixelSize: 18
                            wrapMode: Text.WrapAnywhere
                        }

                        Text {
                            width: parent.width
                            text: "Last connection error: " +
                                  plane.lastConnectionError
                            color: "#ffcc88"
                            font.pixelSize: 18
                            wrapMode: Text.WrapAnywhere
                        }

                        
                    }

                    // RIGHT: shorter status fields and actions
                    Column {
                        id: diagnosticsRight
                        width: diagnosticsColumns.width -
                               diagnosticsColumns.spacing -
                               diagnosticsLeft.width
                        spacing: 12

                        Text {
                            width: parent.width
                            text: "Service: " +
                                  (plane.serviceConnected
                                   ? "Connected (v" + plane.serviceVersion + ")"
                                   : "Unavailable")
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            objectName: "serviceRestartWarning"
                            visible: plane.updatePending
                            width: parent.width
                            text: "This app is v" + plane.viewVersion +
                                  " but its running service is v" +
                                  plane.serviceVersion +
                                  ". The app is attempting a clean handover where supported. If the mismatch persists, lock the car and allow a full shutdown, then reopen Sensus Radio."
                            color: "#ffcc88"
                            font.pixelSize: 17
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "USB: " + plane.usbDriveCount +
                                  " drive(s), " + plane.usbStatus
                            color: plane.usbStatus === "imported"
                                   ? "#a8e6b0" : "#c7d9e6"
                            font.pixelSize: 17
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            text: "Stations: " + plane.stations.length
                            color: "white"
                            font.pixelSize: 19
                        }

                        Text {
                            width: parent.width
                            text: "Configuration: " +
                                  plane.configurationState
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Cache: " + plane.cacheState
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Download: " + plane.downloadState
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Next retry: " +
                                  plane.retrySeconds + " seconds"
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Last downloaded: " +
                                  plane.lastDownloadCount
                            color: "white"
                            font.pixelSize: 19
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Audio check: " +
                                  plane.audioTestStatusText()
                            color: plane.audioTestState === "failed"
                                   ? "#ffcc88" : "white"
                            font.pixelSize: 18
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Stream playback: " +
                                  plane.playbackState +
                                  (plane.playbackError.length
                                   ? ": " + plane.playbackError : "")
                            color: plane.playbackState === "failed"
                                   ? "#ffcc88" : "white"
                            font.pixelSize: 18
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: "Park first and set the volume low. A quiet 440 Hz tone plays left, then right, for 2 seconds each."
                            color: "#a9c5d8"
                            font.pixelSize: 15
                            wrapMode: Text.WordWrap
                        }

                        Rectangle {
                            width: parent.width
                            height: 40
                            radius: 5
                            color: plane.audioTestConfirmed
                                   ? "#315b43" : "#344a5b"

                            Text {
                                anchors.centerIn: parent
                                text: plane.audioTestConfirmed
                                      ? "Confirmed: parked, volume low"
                                      : "Confirm: parked, volume low"
                                color: "white"
                                font.pixelSize: 16
                            }

                            MouseArea {
                                anchors.fill: parent
                                objectName: "audioTestConfirmation"
                                onClicked: plane.audioTestConfirmed =
                                           !plane.audioTestConfirmed
                            }
                        }

                        Rectangle {
                            width: parent.width
                            height: 50
                            radius: 7
                            color: plane.audioTestBusy
                                   ? "#8f6030"
                                   : (plane.audioTestConfirmed
                                      ? "#1d7891" : "#52616d")

                            Text {
                                anchors.centerIn: parent
                                text: plane.audioTestBusy
                                      ? "Stop stereo test"
                                      : (plane.audioTestConfirmed
                                         ? "Test stereo audio"
                                         : "Confirm before testing")
                                color: "white"
                                font.pixelSize: 17
                                font.bold: true
                            }

                            MouseArea {
                                anchors.fill: parent
                                objectName: "audioTestButton"
                                enabled: plane.audioTestBusy ||
                                         plane.audioTestConfirmed
                                onClicked: {
                                    if (plane.audioTestBusy)
                                        plane.stopAudioTest()
                                    else
                                        plane.startAudioTest()
                                }
                            }
                        }

                    }
                }

                Text {
                            text: "Service log"
                            color: "white"
                            font.pixelSize: 21
                            font.bold: true
                        }

                        Rectangle {
                            width: diagnosticsBody.width
                            height: 190
                            radius: 8
                            color: "#203448"

                            Flickable {
                                anchors.fill: parent
                                anchors.margins: 10
                                clip: true
                                contentWidth: width
                                contentHeight:
                                    Math.max(height, serviceLogText.paintedHeight)
                                flickableDirection: Flickable.VerticalFlick

                                Text {
                                    id: serviceLogText
                                    width: parent.width
                                    text: plane.logStatus.length > 0
                                          ? plane.logStatus
                                          : plane.serviceLog
                                    color: "#c7d9e6"
                                    font.pixelSize: 15
                                    wrapMode: Text.WrapAnywhere
                                }
                            }
                        }

                Row {
                    width: diagnosticsBody.width
                    spacing: 12

                    Rectangle {
                        width: (parent.width - parent.spacing) / 2
                        height: 48
                        radius: 8
                        color: "#345875"

                        Text {
                            anchors.centerIn: parent
                            text: "Retry Now"
                            color: "white"
                            font.pixelSize: 18
                        }

                        MouseArea {
                            anchors.fill: parent
                            objectName: "diagnosticsRetryButton"
                            onClicked: plane.retryNow()
                        }
                    }

                    Rectangle {
                        width: (parent.width - parent.spacing) / 2
                        height: 48
                        radius: 8
                        color: "#345875"

                        Text {
                            anchors.centerIn: parent
                            text: "Back"
                            color: "white"
                            font.pixelSize: 18
                        }

                        MouseArea {
                            anchors.fill: parent
                            objectName: "diagnosticsBackButton"
                            onClicked: plane.diagnosticsOpen = false
                        }
                    }
                }
            }
        }
    }

    UrlKeyboard {
        id: playlistUrlKeyboard
        x: diagnosticsPanel.x
        y: diagnosticsPanel.y
        width: diagnosticsPanel.width
        height: diagnosticsPanel.height
        z: diagnosticsPanel.z + 1
        objectName: "playlistUrlKeyboard"
        onAccepted: plane.savePlaylistUrl(text)
        onCancelled: plane.editingPlaylistUrl = false
    }
}

