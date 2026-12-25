// a line with a name on the left and what it is on the right
import QtQuick 2.0

Item {
    id: l
    property string name: ""
    property string value: ""
    property string detail: ""
    width: parent ? parent.width : 0
    height: Math.max(n.height, v.height) + (d.visible ? d.height + 4 : 0) + 18
    T { id: n; y: 8; width: parent.width * 0.42; text: l.name; color: app.dim }
    T { id: v; y: 8; x: parent.width * 0.44; width: parent.width * 0.56; text: l.value; horizontalAlignment: Text.AlignRight; wrapMode: Text.WrapAnywhere }
    T { id: d; visible: l.detail !== ""; kind: "small"; y: Math.max(n.height, v.height) + 12; width: parent.width; text: l.detail }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
}
