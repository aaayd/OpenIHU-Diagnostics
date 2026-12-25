// a set of chips of which one is on: items is a list of [value, label]
import QtQuick 2.0

Flow {
    id: f
    property var items: []
    property string value: ""
    signal chosen(string value)
    spacing: 10
    Repeater {
        model: f.items
        Chip { objectName: "chip:" + modelData[0]; label: modelData[1]; on: f.value === modelData[0]; onClicked: f.chosen(modelData[0]) }
    }
}
