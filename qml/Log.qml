import QtQuick 2.0

Item {
    id: p
    property var args: ({})
    property string text: "Loading"
    Component.onCompleted: app.get("log", function (o) { p.text = o && o.text !== undefined ? o.text : "The log cannot be read." })
    Header { id: head; title: "Log"; sub: "The last part of what this app wrote down" }
    Scroll { anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom; T { kind: "small"; color: app.ink; width: parent.width; text: p.text; wrapMode: Text.WrapAnywhere } }
}
