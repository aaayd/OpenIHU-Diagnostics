// what this unit can reach without an adapter: found out in one go, and written to a stick
import QtQuick 2.0

Item {
    id: p
    property var args: ({})
    property var o: null
    property bool busy: o !== null && (o.running || o.saving)
    property bool files: false
    property string stick: app.sticks.length > 0 ? app.sticks[0].id : ""
    function look() { app.get("check", function (r) { if (r && r.text !== undefined) p.o = r }); app.get("sticks", function (r) { if (r && r.sticks && JSON.stringify(r.sticks) !== JSON.stringify(app.sticks)) app.sticks = r.sticks }) }
    Timer { interval: 700; repeat: true; running: true; triggeredOnStart: true; onTriggered: p.look() }
    Header { id: head; title: "What can this unit reach?"; sub: "Without anything plugged in" }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        Card {
            T { width: parent.width; text: "It asks the car's connectivity module for diagnostics, and looks in the unit's own programs for functions that give values of the car. It only reads. It takes up to three minutes; have the ignition on." }
            Status { visible: p.busy; level: "info"; label: p.o ? p.o.step : "" }
            Row { spacing: 12
                Btn { objectName: "startCheck"; visible: !p.busy; label: p.o && p.o.done ? "Check again" : "Start"; icon: "search"; active: !app.on; onClicked: app.post("check", {}, function () { p.look() }) }
                Btn { objectName: "stopCheck"; visible: p.busy; kind: "outline"; label: "Stop"; onClicked: app.post("disconnect") } }
            T { visible: app.on; kind: "small"; width: parent.width; text: "Disconnect first." }
        }
        Card {
            visible: p.o !== null && p.o.text !== ""
            T { kind: "head"; text: "Found"; width: parent.width }
            T { objectName: "checkText"; width: parent.width; text: p.o ? p.o.text : ""; wrapMode: Text.Wrap }
        }
        Card {
            visible: p.o !== null && p.o.done && !p.busy
            T { kind: "head"; text: "Take it with you"; width: parent.width }
            T { width: parent.width; color: app.dim; text: p.stick === "" ? "Plug in a USB stick to write the whole result to it." : "The whole result goes to the stick " + p.stick + ". The VIN is not in it." }
            Chips { visible: p.o !== null && p.o.files > 0; width: parent.width; value: p.files ? "1" : "0"; items: [["0", "Only the result"], ["1", "And the program files it read"]]; onChosen: p.files = value === "1" }
            T { visible: p.files; kind: "small"; width: parent.width; text: p.o ? p.o.files + " files of the unit's own software. They are Volvo's and its suppliers': keep them to yourself." : "" }
            Btn { objectName: "saveCheck"; active: p.stick !== ""; label: "Write to the stick"; icon: "usb"; onClicked: app.post("check/save", { stick: p.stick, files: p.files ? 1 : 0 }, function () { p.look() }) }
            Status { visible: p.o !== null && p.o.saved !== ""; level: "good"; label: "Written and checked" }
            T { visible: p.o !== null && p.o.saved !== ""; width: parent.width; text: p.o ? "It is in " + p.o.saved + "." : "" }
            Status { visible: p.o !== null && p.o.error !== ""; level: "watch"; label: "Not all of it was written" }
            T { visible: p.o !== null && p.o.error !== ""; width: parent.width; text: p.o ? p.o.error : "" }
        }
    }
}
