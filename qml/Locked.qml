// while the vehicle moves: a few large values, nothing to operate
import QtQuick 2.0

Rectangle {
    id: l
    color: app.back_
    MouseArea { anchors.fill: parent }
    Column {
        x: 32; y: 32; width: parent.width - 64; spacing: 20
        Row { spacing: 14
            Ic { name: "lock"; state_: true; size: 44 }
            T { kind: "title"; text: "Locked while driving" } }
        T { width: parent.width; color: app.dim; text: (app.s ? app.s.lockWhy : "") + " Reading, recording and the black box go on. Park to use the app." }
        Repeater {
            model: ["volts", "coolant", "oil_temp", "regen_due"]
            Card {
                visible: app.by[modelData] !== undefined && app.by[modelData].offered === 1
                Item {
                    width: parent.width; height: 74
                    Hold { sig: modelData }
                    T { kind: "head"; text: app.by[modelData] ? app.by[modelData].name : ""; width: parent.width * 0.55 }
                    Status { y: 42; property var v: app.level(modelData); level: v[0]; label: v[1] }
                    T { kind: "title"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: app.value(modelData).ok ? app.text(modelData) : "\u2013" }
                }
            }
        }
        Status { visible: app.s !== null && app.s.recording.on; level: "info"; label: "Recording" }
        Btn { objectName: "parked"; visible: app.s !== null && app.s.canPark; label: "I am parked"; onClicked: app.post("parked") }
        T { visible: app.sim; kind: "head"; text: "SIMULATION \u2013 not a vehicle" }
        Btn { visible: app.sim; kind: "outline"; label: "End the simulation"; onClicked: app.post("disconnect") }
    }
}
