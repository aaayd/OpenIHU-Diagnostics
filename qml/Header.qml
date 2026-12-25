// the head of a page that lies over another one
import QtQuick 2.0

Item {
    id: h
    property string title: ""
    property string sub: ""
    default property alias extra: right.children
    width: parent ? parent.width : 0; height: 92
    Btn { id: back; objectName: "back"; x: 8; anchors.verticalCenter: parent.verticalCenter; kind: "text"; icon: "arrow_back"; onClicked: app.back() }
    Column {
        anchors.verticalCenter: parent.verticalCenter; x: 88; width: parent.width - 100 - right.width
        T { kind: "head"; text: h.title; width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight }
        T { visible: h.sub !== ""; kind: "small"; text: h.sub; width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight }
    }
    Row { id: right; anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter; spacing: 8 }
}
