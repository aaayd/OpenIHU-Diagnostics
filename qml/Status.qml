// a state: always an icon and a word, never only a colour
import QtQuick 2.0
import "Health.js" as H

Row {
    id: s
    property string level: "none"
    property string label: ""
    property int maxWidth: 10000
    spacing: 8
    Ic { id: i; name: H.ICON[s.level] || "help_outline"; state_: true; size: Math.round(26 * app.k); anchors.verticalCenter: parent.verticalCenter }
    T { kind: "small"; color: app.ink; text: s.label; width: Math.min(implicitWidth, s.maxWidth - i.width - 8); elide: Text.ElideRight; wrapMode: Text.NoWrap; anchors.verticalCenter: parent.verticalCenter }
}
