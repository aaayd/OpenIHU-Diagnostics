// a card; as high as what is in it
import QtQuick 2.0

Rectangle {
    id: c
    default property alias inside: col.children
    property alias gap: col.spacing
    property bool press: false                    // it can be tapped as a whole
    property int pad: 20
    signal clicked()
    width: parent ? parent.width : 0
    height: col.height + 2 * pad
    radius: 20; color: app.card
    border.width: app.dark ? 0 : 1; border.color: app.line
    Rectangle { anchors.fill: parent; radius: parent.radius; color: app.ink; opacity: touch.pressed ? 0.08 : 0 }
    MouseArea { id: touch; anchors.fill: parent; enabled: c.press; onClicked: c.clicked() }
    Column { id: col; x: c.pad; y: c.pad; width: c.width - 2 * c.pad; spacing: 10 }
}
