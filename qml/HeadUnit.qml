import QtQuick 2.0
import "Units.js" as U

Item {
    id: h
    property var o: null
    property bool failed: false
    property var touches: []
    property bool testing: false
    property var openList: ({})
    function look() { app.get("ihu", function (r) { if (r && r.volumes) { h.o = r; failed = false } else failed = true }) }
    function flip(k) { var a = {}, n; for (n in openList) a[n] = openList[n]; a[k] = !a[k]; openList = a }
    Timer { interval: 5000; repeat: true; running: h.visible && app.onScreen && !h.testing; triggeredOnStart: true; onTriggered: h.look() }
    Scroll {
        anchors.fill: parent; visible: !h.testing
        Item { width: parent.width; height: 76
            T { kind: "title"; text: "Head unit"; anchors.verticalCenter: parent.verticalCenter }
            Btn { objectName: "refreshIhu"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; kind: "text"; icon: "refresh"; onClicked: h.look() } }
        Notice { visible: h.o === null; icon: "tablet_android"; title: h.failed ? "No answer" : "Loading"; text: h.failed ? "The app's service does not answer. It starts about a minute after the unit." : "" }
        Row {
            visible: h.o !== null; width: parent.width; spacing: 14
            Repeater {
                model: h.o ? [["Processor", h.o.cpu === null ? "\u2013" : h.o.cpu + " %", h.o.cpuReadable ? "in use" : "not readable", h.o.cpu === null ? 0 : h.o.cpu / 100], ["Memory", h.o.memFreeMb === null ? "\u2013" : h.o.memFreeMb + " MB", h.o.memTotalMb === null ? "not readable" : "free of " + h.o.memTotalMb, h.o.memTotalMb ? 1 - h.o.memFreeMb / h.o.memTotalMb : 0]] : []
                Rectangle { width: (parent.width - 14) / 2; height: 160; radius: 20; color: app.card; border.width: app.dark ? 0 : 1; border.color: app.line
                    T { x: 18; y: 14; text: modelData[0]; color: app.dim }
                    T { x: 18; y: 46; kind: "value"; text: modelData[1] }
                    T { x: 18; y: 96; kind: "small"; text: modelData[2] }
                    Rectangle { x: 18; y: 132; width: parent.width - 36; height: 10; radius: 5; color: app.line; Rectangle { height: 10; radius: 5; width: Math.max(10, parent.width * modelData[3]); color: app.primary } }
                    MouseArea { anchors.fill: parent; onClicked: app.open("Graphs", { ids: ["ihu_cpu", "ihu_mem"], name: "Head unit", preset: "ihu" }) } }
            }
        }
        Card {
            visible: h.o !== null
            T { kind: "head"; text: "System" }
            KeyValue { visible: h.o !== null && h.o.os !== ""; name: "Software"; value: h.o ? h.o.os : "" }
            KeyValue { visible: h.o !== null && h.o.board !== ""; name: "Board"; value: h.o ? h.o.board : "" }
            KeyValue { visible: h.o !== null && h.o.screen !== ""; name: "Display"; value: h.o ? h.o.screen : "" }
            KeyValue { visible: h.o !== null && h.o.cpus !== null; name: "Processor cores"; value: h.o ? "" + h.o.cpus : "" }
            KeyValue { name: "Running for"; value: h.o ? U.span(h.o.uptimeS) : "" }
            KeyValue { name: "Clock"; value: h.o ? h.o.clock.replace("T", " ") : "" }
            Btn { objectName: "touchTest"; kind: "tonal"; label: "Touch test"; onClicked: { h.touches = []; h.testing = true } }
        }
        Card {
            visible: h.o !== null
            T { kind: "head"; text: "Storage" }
            Repeater { model: h.o ? h.o.volumes : []
                Column { width: parent.width; spacing: 6
                    Item { width: parent.width; height: 34; T { text: modelData.name } T { anchors.right: parent.right; color: app.dim; text: modelData.freeMb + " MB free of " + modelData.totalMb } }
                    Rectangle { width: parent.width; height: 10; radius: 5; color: app.line; Rectangle { height: 10; radius: 5; color: app.primary; width: Math.max(10, parent.width * (1 - modelData.freeMb / Math.max(1, modelData.totalMb))) } } } }
            T { visible: h.o !== null && h.o.volumes.length === 0; text: "Not readable"; color: app.dim }
        }
        Card {
            visible: h.o !== null
            T { kind: "head"; text: "Network and USB" }
            Repeater { model: h.o ? h.o.network : []; KeyValue { name: modelData.what || modelData.name; value: modelData.ip !== "" && modelData.ip !== "0.0.0.0" ? modelData.ip : "No address" } }
            T { visible: h.o !== null && h.o.network.length === 0; text: h.o && h.o.networkReadable ? "No network adapter" : "Network not readable"; color: app.dim }
            Repeater { model: h.o ? h.o.sticks : []; KeyValue { name: "USB stick " + modelData.id; value: modelData.readable ? modelData.freeMb + " MB free of " + modelData.totalMb : "Cannot be read" } }
            T { visible: h.o !== null && h.o.sticks.length === 0; text: "No USB stick"; color: app.dim }
        }
        Repeater {
            model: h.o ? [["starts", "Starts", h.o.starts, true], ["dumps", "Crash dumps", h.o.dumps, true], ["packages", "Installed apps", h.o.packages, true], ["processes", "Running programs", h.o.processes, h.o.processesReadable], ["drivers", "Drivers", h.o.drivers, h.o.driversReadable], ["logs", "Logs", h.o.logs.concat(h.o.systemLogs), true]] : []
            Card {
                id: sec
                property var it: modelData
                property bool wide: !!h.openList[it[0]]
                Item { width: parent.width; height: 48
                    T { kind: "head"; text: sec.it[1]; anchors.verticalCenter: parent.verticalCenter }
                    T { anchors.right: more.left; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter; color: app.dim; text: sec.it[3] ? "" + sec.it[2].length : "Not readable" }
                    Ic { id: more; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; name: "expand_more"; rotation: sec.wide ? 180 : 0; opacity: sec.it[2].length ? 1 : 0.3 }
                    MouseArea { objectName: "section:" + sec.it[0]; anchors.fill: parent; anchors.margins: -10; onClicked: h.flip(sec.it[0]) } }
                T { visible: sec.wide && sec.it[0] === "starts"; kind: "small"; width: parent.width; text: "When this app was started, about a minute after the unit, and for how long. It cannot tell a crash from being switched off." }
                T { visible: sec.it[0] === "dumps" && sec.it[2].length > 0; kind: "small"; width: parent.width; text: "The system wrote these when a program crashed." }
                Repeater { model: sec.wide ? sec.it[2].slice(0, 80) : []
                    KeyValue {
                        name: sec.it[0] === "starts" ? modelData.at.replace("T", " ") : sec.it[0] === "packages" ? (modelData.name || modelData.id) : modelData.path ? modelData.path.split("\\").pop() : modelData.name
                        value: sec.it[0] === "starts" ? (modelData.now ? "this one" : U.span(modelData.minutes * 60)) : sec.it[0] === "packages" ? modelData.version : modelData.kb !== undefined ? U.size(modelData.kb) : modelData.threads !== undefined ? modelData.threads + " threads" : modelData.key || "" } }
                Btn { visible: sec.it[0] === "logs" && sec.wide; kind: "tonal"; label: "Read this app's log"; onClicked: app.open("Log") }
            }
        }
        Card {
            visible: h.o !== null
            T { kind: "head"; text: "Not readable by this app" }
            Repeater { model: h.o ? h.o.notReadable : []; Column { width: parent.width; spacing: 2; T { width: parent.width; text: modelData.what } T { kind: "small"; width: parent.width; text: modelData.why } } }
        }
    }
    Rectangle {
        anchors.fill: parent; visible: h.testing; color: app.back_
        MouseArea { objectName: "touchArea"; anchors.fill: parent; onPressed: add(mouse); onPositionChanged: add(mouse)
                    function add(m) { var a = h.touches.slice(-60); a.push([m.x, m.y]); h.touches = a } }
        T { x: 24; y: 24; width: parent.width - 48; text: h.touches.length ? "Last touch at " + Math.round(h.touches[h.touches.length - 1][0]) + ", " + Math.round(h.touches[h.touches.length - 1][1]) : "Touch or drag anywhere. A dot should appear under your finger." }
        Repeater { model: h.touches; Rectangle { x: modelData[0] - 12; y: modelData[1] - 12; width: 24; height: 24; radius: 12; color: app.primary; opacity: 0.6 } }
        Btn { objectName: "touchDone"; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 24; label: "Done"; onClicked: h.testing = false }
    }
}
