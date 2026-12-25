import QtQuick 2.0

Item {
    id: p
    property var args: ({})
    Header { id: head; title: "Report"; sub: "As it will be written. Drag sideways for the rest." }
    Flickable {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom; clip: true
        contentWidth: t.width + 40; contentHeight: t.height + 40; boundsBehavior: Flickable.StopAtBounds
        Text { id: t; x: 20; text: p.args.text || ""; textFormat: Text.PlainText; color: app.ink; font.family: "Courier New"; font.pixelSize: 15
            wrapMode: Text.NoWrap }
    }
}
