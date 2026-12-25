// put next to a value that is on the screen: it is read as long as this is visible, and no longer
import QtQuick 2.0

Item {
    property string sig: ""
    property string held_: ""
    function turn() { var w = visible ? sig : ""; if (w === held_) return; if (held_ !== "") app.hold(held_, -1); if (w !== "") app.hold(w, 1); held_ = w }
    onSigChanged: turn()
    onVisibleChanged: turn()
    Component.onCompleted: turn()
    Component.onDestruction: if (held_ !== "") app.hold(held_, -1)
}
