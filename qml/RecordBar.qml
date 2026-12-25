// along the bottom while something is being recorded
import QtQuick 2.0
import "Units.js" as U

Rectangle {
    id: b
    property var r: app.s ? app.s.recording : null
    visible: r !== null && r.on; height: visible ? 84 : 0; color: app.raised
    Row { x: 20; anchors.verticalCenter: parent.verticalCenter; spacing: 10
        Ic { name: b.r && b.r.paused ? "pause" : "fiber_manual_record"; state_: !(b.r && b.r.paused); size: 28; anchors.verticalCenter: parent.verticalCenter }
        T { text: b.r ? (b.r.paused ? "Paused " : "") + U.span(b.r.seconds) : ""; anchors.verticalCenter: parent.verticalCenter } }
    Row { anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; spacing: 6
        Btn { objectName: "mark"; kind: "tonal"; icon: "flag"; label: "Mark"; onClicked: app.post("record/mark", { text: "Marker" }, function (ok) { if (ok) app.say("Marked.") }) }
        Btn { objectName: "pause"; kind: "tonal"; icon: b.r && b.r.paused ? "play_arrow" : "pause"; onClicked: app.post(b.r.paused ? "record/continue" : "record/pause") }
        Btn { objectName: "stopRec"; icon: "stop"; label: "Stop"; onClicked: { var x = b.r.session, f = b.r.file; app.post("record/stop", null, function (ok) { if (ok) app.open("Replay", { id: x, file: f }) }) } } }
}
