import QtQuick 2.0
import "Health.js" as H

Item {
    id: p
    property string view: "list"
    property string filter: "all"
    property var list: { var a = [], i; for (i = 0; i < app.modules.length; i++) { var m = app.modules[i], ok = m.state === "ok" || m.state === "refused"; if (filter === "all" || (filter === "ok") === ok && filter !== "codes" || (filter === "codes" && m.dtcs > 0)) a.push(m) } return a }
    Scroll {
        anchors.fill: parent
        Item { width: parent.width; height: 76
            T { kind: "title"; text: "Modules"; anchors.verticalCenter: parent.verticalCenter }
            Btn { objectName: "mapView"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; kind: "outline"; icon: p.view === "list" ? "hub" : "developer_board"; label: p.view === "list" ? "Map" : "List"; onClicked: p.view = p.view === "list" ? "map" : "list" } }
        Notice { visible: app.modules.length === 0; icon: "developer_board"; title: app.on ? "No modules yet" : "Not connected"; text: "Connect to a vehicle to see its modules."; action: app.on ? "" : "Connect"; onClicked: app.open("Connect") }
        ScanCard { visible: app.on && app.scanning }
        Chips { visible: app.modules.length > 0 && p.view === "list"; width: parent.width; value: p.filter; items: [["all", "All"], ["ok", "Answered"], ["not", "No answer"], ["codes", "With codes"]]; onChosen: p.filter = value }
        Repeater {
            model: p.view === "list" ? p.list : []
            Card {
                objectName: "module:" + modelData.code
                press: true; gap: 6; onClicked: app.open("Module", { index: modelData.index, code: modelData.code })
                property var l: H.moduleState(modelData)
                Item { width: parent.width; height: c.height
                    T { id: c; kind: "head"; text: modelData.code }
                    Status { anchors.right: parent.right; level: l[0]; label: l[1] } }
                T { width: parent.width; color: app.dim; text: modelData.name }
            }
        }
        T { visible: p.view === "list" && app.modules.length > 0 && p.list.length === 0; text: "None in this group."; color: app.dim }

        // the map: how this app reaches the modules. What hangs on which bus is not known to it, and it does not pretend to
        Column {
            visible: p.view === "map" && app.modules.length > 0; width: parent.width; spacing: 0
            Repeater { model: ["This head unit", app.s && app.s.linkName !== "" ? app.s.linkName : "No connection"]
                Column { width: parent.width
                    Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 340; height: 64; radius: 16; color: app.tonal; T { anchors.centerIn: parent; text: modelData } }
                    Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 3; height: 30; color: app.dim } } }
            Rectangle { width: parent.width; height: 3; color: app.dim }
            Item { width: 1; height: 12 }
            Flow { width: parent.width; spacing: 10
                Repeater { model: p.view === "map" ? app.modules : []
                    Rectangle {
                        property var l: H.moduleState(modelData)
                        property bool there: modelData.state === "ok" || modelData.state === "refused"
                        width: (parent.width - 20) / 3; height: 92; radius: 16; color: app.card; border.width: there ? 2 : 1; border.color: there ? app.primary : app.line; opacity: there || modelData.state === "busy" ? 1 : 0.7
                        T { x: 12; y: 12; width: parent.width - 20; text: modelData.code; font.bold: true; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                        Status { x: 10; anchors.bottom: parent.bottom; anchors.bottomMargin: 10; level: l[0]; label: l[1]; maxWidth: parent.width - 16 }
                        MouseArea { anchors.fill: parent; onClicked: app.open("Module", { index: modelData.index, code: modelData.code }) } } } }
            Item { width: 1; height: 14 }
            T { kind: "small"; width: parent.width; text: "This shows who answers, not the wiring: which network a module is on cannot be read from here." }
        }
        Btn { objectName: "findModules"; visible: app.on && app.s.link !== "elm" && !app.scanning; kind: "outline"; icon: "search"; label: "Look for more modules"; onClicked: app.question.open("Look for more modules?", "It asks every address from 0x1000 to 0x1FFF for a part number. This takes a few minutes and can be stopped.", "Look", false, function () { app.post("scan", { kind: "find" }) }) }
    }
}
