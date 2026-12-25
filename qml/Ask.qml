// a question before something that cannot be undone, or a longer explanation
import QtQuick 2.0

Rectangle {
    id: a
    visible: false; color: "#a0000000"
    property string title: ""
    property string text: ""
    property string yes: ""
    property bool danger: false
    property var done: null
    function open(title_, text_, yes_, danger_, done_) { title = title_; text = text_; yes = yes_; danger = danger_; done = done_; visible = true }
    MouseArea { anchors.fill: parent; onClicked: a.visible = false }
    Rectangle {
        anchors.centerIn: parent; width: Math.min(620, parent.width - 40); height: Math.min(parent.height - 40, col.height + 56); radius: 28; color: app.raised
        MouseArea { anchors.fill: parent }
        Column {
            id: col
            x: 28; y: 28; width: parent.width - 56; spacing: 18
            T { kind: "head"; text: a.title; width: parent.width }
            T { text: a.text; width: parent.width; color: app.dim }
            Row {
                anchors.right: parent.right; spacing: 12
                Btn { objectName: "askNo"; kind: "text"; label: a.yes === "" ? "Close" : "Cancel"; onClicked: a.visible = false }
                Btn { objectName: "askYes"; visible: a.yes !== ""; kind: a.danger ? "danger" : "filled"; label: a.yes; onClicked: { a.visible = false; if (a.done) a.done() } }
            }
        }
    }
}
