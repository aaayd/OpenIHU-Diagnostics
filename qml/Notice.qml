// what stands where nothing is to be shown yet: why, and what helps
import QtQuick 2.0

Column {
    id: n
    property string icon: "info"
    property string title: ""
    property string text: ""
    property string action: ""
    signal clicked()
    width: parent ? parent.width : 0
    spacing: 14
    Item { width: 1; height: 20 }
    Ic { name: n.icon; size: 64; opacity: 0.6; anchors.horizontalCenter: parent.horizontalCenter }
    T { kind: "head"; text: n.title; width: parent.width; horizontalAlignment: Text.AlignHCenter }
    T { text: n.text; color: app.dim; width: parent.width - 60; x: 30; horizontalAlignment: Text.AlignHCenter }
    Btn { visible: n.action !== ""; label: n.action; kind: "tonal"; anchors.horizontalCenter: parent.horizontalCenter; onClicked: n.clicked() }
    Item { width: 1; height: 20 }
}
