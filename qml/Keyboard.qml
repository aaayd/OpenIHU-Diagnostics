// an on-screen keyboard, drawn in QML so that it does not depend on any input method on the unit
import QtQuick 2.0

Rectangle {
    id: kb
    visible: false
    color: app.back_
    property string title: ""
    property string hint: ""
    property string text: ""
    property string error: ""
    property string mode: "text"                  // text or number (digits and dots)
    property bool shift: false
    property int most: 60
    property var done: null                       // called with the text; returns why not, or nothing

    function open(title_, hint_, text_, mode_, most_, done_) { title = title_; hint = hint_; text = text_; mode = mode_; most = most_; done = done_; error = ""; shift = mode_ === "text" && text_ === ""; visible = true }
    function press(k) {
        error = ""
        if (k === "DEL") text = text.slice(0, -1)
        else if (k === "SHIFT") shift = !shift
        else if (text.length < most) { text += shift ? k.toUpperCase() : k; shift = false }
    }
    MouseArea { anchors.fill: parent }
    Column {
        x: 16; width: parent.width - 32; y: 24; spacing: 14
        T { kind: "title"; text: kb.title; width: parent.width }
        T { text: kb.hint; color: app.dim; width: parent.width }
        Rectangle {
            width: parent.width; height: Math.max(84, shown.height + 32); radius: 16; color: app.card; border.width: 2; border.color: app.primary
            T { id: shown; x: 18; y: 16; width: parent.width - 36; text: kb.text + "|"; wrapMode: Text.WrapAnywhere; maximumLineCount: 5; elide: Text.ElideRight }
        }
        Row { visible: kb.error !== ""; spacing: 8
            Ic { name: "report"; state_: true; size: 28 }
            T { text: kb.error; width: kb.width - 80 } }
    }
    Column {
        anchors.bottom: parent.bottom; anchors.bottomMargin: 20; x: 12; width: parent.width - 24; spacing: 10
        Repeater {
            model: kb.mode === "number" ? [["1", "2", "3"], ["4", "5", "6"], ["7", "8", "9"], [".", "0", "DEL"]]
                                        : [["1", "2", "3", "4", "5", "6", "7", "8", "9", "0"], ["q", "w", "e", "r", "t", "y", "u", "i", "o", "p"], ["a", "s", "d", "f", "g", "h", "j", "k", "l", "'"],
                                           ["SHIFT", "z", "x", "c", "v", "b", "n", "m", "-", "DEL"], [",", ".", "/", " ", "?", "!", ":"]]
            Row {
                id: line
                property var keys: modelData
                property real unit_: (kb.width - 24 - (keys.length - 1) * 6) / (keys.length === 7 ? 10.4 : keys.length)
                spacing: 6
                Repeater {
                    model: line.keys
                    Rectangle {
                        objectName: "key:" + modelData
                        width: modelData === " " ? line.unit_ * 4.4 : line.unit_; height: 76; radius: 14
                        color: (modelData === "SHIFT" && kb.shift) ? app.tonal : app.raised
                        Ic { visible: modelData.length > 1; anchors.centerIn: parent; name: modelData === "DEL" ? "backspace" : modelData === "SHIFT" ? "arrow_upward" : "" }
                        Text { visible: modelData.length === 1; anchors.centerIn: parent; color: app.ink; font.pixelSize: modelData === " " ? 20 : 30; text: modelData === " " ? "space" : kb.shift ? modelData.toUpperCase() : modelData }
                        MouseArea { anchors.fill: parent; onClicked: kb.press(modelData) }
                    }
                }
            }
        }
        Row {
            spacing: 12
            Btn { objectName: "kbCancel"; kind: "outline"; label: "Cancel"; width: (kb.width - 36) / 2; onClicked: kb.visible = false }
            Btn { objectName: "kbDone"; label: "Done"; width: (kb.width - 36) / 2
                  onClicked: { var e = kb.done ? kb.done(kb.text) : ""; if (e) kb.error = e; else kb.visible = false } }
        }
    }
}
