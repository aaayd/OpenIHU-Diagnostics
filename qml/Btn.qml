// a button: filled, tonal, outline or text
import QtQuick 2.0

Rectangle {
    id: b
    property string kind: "filled"
    property string label: ""
    property string icon: ""
    property bool active: true
    property bool busy: false
    signal clicked()

    height: 68; radius: height / 2
    width: Math.max(68, row.width + (label === "" ? 36 : 56))
    opacity: active ? 1 : 0.4
    color: kind === "filled" ? app.primary : kind === "tonal" ? app.tonal : kind === "danger" ? app.dangerFill : "transparent"
    border.width: kind === "outline" ? 2 : 0; border.color: app.line
    Row {
        id: row
        anchors.centerIn: parent; spacing: 10
        Ic { visible: b.icon !== ""; name: b.icon; size: 30; on: b.kind === "filled" || b.kind === "danger"; anchors.verticalCenter: parent.verticalCenter }
        Text { visible: b.label !== ""; text: b.label; textFormat: Text.PlainText; anchors.verticalCenter: parent.verticalCenter
               color: b.kind === "filled" ? app.filledInk : b.kind === "danger" ? app.filledInk : app.ink
               width: Math.min(implicitWidth, 480); elide: Text.ElideRight
               font.pixelSize: Math.round(22 * Math.min(app.k, 1.15)); font.bold: true }
    }
    Rectangle { anchors.fill: parent; radius: parent.radius; color: app.ink; opacity: touch.pressed ? 0.12 : 0 }
    MouseArea { id: touch; anchors.fill: parent; anchors.margins: -4; enabled: b.active; onClicked: b.clicked() }
}
