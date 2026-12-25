// a choice: filled when it is on, with a tick, so that it does not depend on the colour
import QtQuick 2.0

Rectangle {
    id: c
    property string label: ""
    property bool on: false
    property bool active: true
    signal clicked()
    height: 60; radius: 16; opacity: active ? 1 : 0.4
    width: r.width + 36
    color: on ? app.tonal : "transparent"
    border.width: on ? 0 : 2; border.color: app.line
    Row {
        id: r
        anchors.centerIn: parent; spacing: 8
        Ic { visible: c.on; name: "check_circle"; size: 24; anchors.verticalCenter: parent.verticalCenter }
        Text { text: c.label; textFormat: Text.PlainText; color: app.ink; font.pixelSize: Math.round(20 * Math.min(app.k, 1.15)); anchors.verticalCenter: parent.verticalCenter }
    }
    MouseArea { anchors.fill: parent; anchors.margins: -4; enabled: c.active; onClicked: c.clicked() }
}
