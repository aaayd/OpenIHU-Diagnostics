// the app's place on the home screen, 748 x 397
import QtQuick 2.0

Item {
    id: t
    property var shown: ["volts", "coolant", app.by.regen_due && app.by.regen_due.offered === 1 ? "regen_due" : "rpm"]
    Row {
        x: 24; y: 18; width: parent.width - 48; height: 44; spacing: 12
        Status {
            level: !app.s ? "none" : app.sim ? "watch" : app.s.phase === "on" ? "good" : app.s.phase === "lost" ? "watch" : "none"
            label: !app.s ? "Starting. This takes about a minute after the unit is switched on." : app.sim ? "SIMULATION \u2013 not a vehicle" : app.s.phase === "on" ? "Connected" : app.s.phase === "connecting" ? "Connecting" : app.s.phase === "lost" ? "Connection lost" : "Not connected"
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    Row {
        x: 24; y: 74; spacing: 14
        Repeater {
            model: t.shown
            Rectangle {
                width: (t.width - 48 - 28) / 3; height: 168; radius: 20; color: app.card; border.width: app.dark ? 0 : 1; border.color: app.line
                property var v: app.value(modelData)
                property var l: app.level(modelData)
                Hold { sig: modelData }
                T { x: 18; y: 16; width: parent.width - 36; kind: "small"; text: modelData === "volts" ? "Battery" : modelData === "coolant" ? "Coolant" : modelData === "rpm" ? "Engine speed" : "DPF, next cleaning" }
                T { x: 18; y: 52; width: parent.width - 36; kind: "value"; text: parent.v.text + (parent.v.unit === "" ? "" : " " + parent.v.unit); wrapMode: Text.NoWrap; elide: Text.ElideRight }
                Status { x: 18; anchors.bottom: parent.bottom; anchors.bottomMargin: 18; level: parent.l[0]; label: parent.l[1]; maxWidth: parent.width - 30 }
            }
        }
    }
    Hold { sig: "rpm" }
    Hold { sig: "regen_on" }
    Column {
        x: 24; y: 262; width: parent.width - 48; spacing: 12
        Status {
            property int n: app.s ? app.s.last.faults : 0
            level: !app.s || app.s.last.kind === "" ? "none" : app.s.last.active > 0 ? "act" : n > 0 ? "watch" : "good"
            label: !app.s || app.s.last.kind === "" ? "Fault codes not read yet" : n === 0 ? "No fault codes in the modules that were read" : n + (n === 1 ? " fault code, " : " fault codes, ") + app.s.last.active + " active"
        }
        Btn { objectName: "full"; label: "Open full screen"; icon: "fullscreen"; onClicked: app.fullScreenAsked() }
    }
}
