// a page that scrolls, with a mark at the side that shows where one is
import QtQuick 2.0

Item {
    id: s
    default property alias inside: col.children
    property alias spacing: col.spacing
    property alias contentY: f.contentY
    Flickable {
        id: f
        anchors.fill: parent; clip: true
        contentWidth: width; contentHeight: col.height + 40
        boundsBehavior: Flickable.StopAtBounds
        Column { id: col; x: 20; y: 4; width: s.width - 40; spacing: 16 }
    }
    Rectangle {
        visible: f.contentHeight > f.height; x: parent.width - 8; width: 4; radius: 2; color: app.line
        height: Math.max(40, f.height * f.height / f.contentHeight); y: (f.height - height) * f.contentY / Math.max(1, f.contentHeight - f.height)
    }
}
