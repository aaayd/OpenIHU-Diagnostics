import QtQuick 2.0
import "Units.js" as U

Item {
    id: p
    property var args: ({})
    property var o: null
    function look() { if (args.id) app.get("session?id=" + args.id, function (r) { if (r && r.info) p.o = r; else { app.say("That session is no longer there."); app.back() } }) }
    onArgsChanged: look()
    Component.onCompleted: look()
    Header { id: head; title: p.o ? p.o.info.name : ""; sub: p.o ? U.when(p.o.info.started) : "" }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        Status { visible: p.o !== null && !!p.o.info.simulated; level: "watch"; label: "Simulated, not from a vehicle" }
        Flow { width: parent.width; spacing: 12
            Btn { objectName: "exportSession"; icon: "usb"; label: "Export"; onClicked: { var i, f = ""; for (i = 0; i < p.o.items.length; i++) if (p.o.items[i].type === "scan") f = p.o.items[i].file; app.exportSession = p.args.id; app.exportScan = f; app.go(6) } }
            Btn { objectName: "rename"; kind: "outline"; icon: "edit"; label: "Rename"; onClicked: app.keyboard.open("Name", "", p.o.info.name, "text", 60, function (t) { if (t.replace(/ /g, "") === "") return "It needs a name."; app.post("session/rename", { id: p.args.id, name: t }, p.look); return "" }) }
            Btn { objectName: "note"; kind: "outline"; icon: "note_add"; label: "Note"; onClicked: app.keyboard.open("Note", "It is kept with this session and goes into the report.", "", "text", 400, function (t) { if (t !== "") app.post("session/note", { id: p.args.id, text: t }, p.look); return "" }) }
        }
        Card {
            visible: p.o !== null && p.o.items.length > 0
            Repeater {
                model: p.o ? p.o.items : []
                Item {
                    objectName: "item:" + modelData.file
                    width: parent.width; height: 96
                    Ic { anchors.verticalCenter: parent.verticalCenter; name: modelData.type === "scan" ? "fact_check" : modelData.type === "event" ? "bookmark" : "show_chart" }
                    Column { x: 50; width: parent.width - 120; anchors.verticalCenter: parent.verticalCenter
                        T { width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight; text: modelData.type === "damaged" ? "Damaged, cannot be read" : modelData.type === "scan" ? (modelData.kind === "full" ? "Full" : modelData.kind === "quick" ? "Quick" : "One module") + " scan: " + modelData.faults + (modelData.faults === 1 ? " code" : " codes") : (modelData.type === "event" ? "Black box: " : "Recording: ") + modelData.text }
                        T { kind: "small"; width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight; text: modelData.type === "damaged" ? modelData.file : (modelData.type === "scan" ? "" : U.span(modelData.seconds) + ", ") + ({ complete: "complete", stopped: "stopped early", "link lost": "connection lost", recovered: "cut off, kept as far as it got", incomplete: "incomplete", running: "running now" }[modelData.outcome] || modelData.outcome) } }
                    MouseArea { anchors.fill: parent; onClicked: { if (modelData.type === "scan") { app.shownScan = p.args.id + "/" + modelData.file; app.go(1) } else if (modelData.type !== "damaged") app.open("Replay", { id: p.args.id, file: modelData.file }) } }
                    Btn { objectName: "deleteItem"; kind: "text"; icon: "delete"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; onClicked: app.question.open("Delete this?", "It is removed from this unit for good.", "Delete", true, function () { app.post("session/delete", { id: p.args.id, file: modelData.file }, p.look) }) }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
                }
            }
        }
        T { visible: p.o !== null && p.o.items.length === 0; text: "This session has no scans or recordings."; color: app.dim }
        Card {
            visible: p.o !== null && p.o.notes.length > 0
            T { kind: "head"; text: "Notes" }
            Repeater { model: p.o ? p.o.notes : []; Column { width: parent.width; T { kind: "small"; text: U.when(modelData.time) } T { width: parent.width; text: modelData.text } } }
        }
        Card {
            visible: p.o !== null
            KeyValue { name: "Vehicle"; value: p.o && p.o.info.vin ? p.o.info.vin : "Not identified" }
            KeyValue { visible: p.o !== null && typeof p.o.info.odoKm === "number"; name: "Odometer"; value: p.o && p.o.info.odoKm ? U.show("odo", "km", p.o.info.odoKm, 0, app.set).text + " " + app.set.distance : "" }
        }
        Btn { objectName: "deleteSession"; visible: p.o !== null && !p.o.current; kind: "outline"; icon: "delete"; label: "Delete the session"; onClicked: app.question.open("Delete this session?", "Its scans, recordings and notes are removed from this unit for good.", "Delete", true, function () { app.post("session/delete", { id: p.args.id }, function (ok) { if (ok) app.back() }) }) }
    }
}
