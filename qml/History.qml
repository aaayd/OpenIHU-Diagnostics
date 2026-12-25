import QtQuick 2.0
import "Units.js" as U

Item {
    id: h
    property var o: null
    property string filter: "all"
    property var list: { var a = [], i; if (o) for (i = 0; i < o.sessions.length; i++) { var x = o.sessions[i]; if (filter === "all" || (filter === "sim") === !!x.info.simulated) a.push(x) } return a }
    function look() { app.get("sessions", function (r) { if (r && r.sessions) h.o = r }) }
    onVisibleChanged: if (visible) look()
    Component.onCompleted: look()
    Scroll {
        anchors.fill: parent
        Item { width: parent.width; height: 76
            T { kind: "title"; text: "History"; anchors.verticalCenter: parent.verticalCenter }
            Btn { objectName: "trends"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; kind: "tonal"; icon: "trending_up"; label: "Trends"; onClicked: app.open("Trends") } }
        Chips { width: parent.width; value: h.filter; items: [["all", "All"], ["real", "Vehicle"], ["sim", "Simulated"]]; onChosen: h.filter = value }
        Repeater {
            model: h.list
            Card {
                objectName: "session:" + modelData.info.id
                press: true; gap: 6; onClicked: app.open("Session", { id: modelData.info.id })
                T { kind: "head"; width: parent.width; text: modelData.info.name; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                T { width: parent.width; color: app.dim; text: (modelData.current ? "Running now. " : "") + U.when(modelData.info.started) + (modelData.info.vin ? ", \u2026" + modelData.info.vin.slice(-6) : "") }
                T { width: parent.width; color: app.dim; text: count(modelData.scans, "scan") + ", " + count(modelData.recordings, "recording") + ", " + count(modelData.events, "event") + ", " + U.size(modelData.kb)
                    function count(n, w) { return n + " " + w + (n === 1 ? "" : "s") } }
                Status { visible: !!modelData.info.simulated; level: "watch"; label: "Simulated" }
            }
        }
        Notice { visible: h.o !== null && h.list.length === 0; icon: "history"; title: "Nothing kept yet"; text: "Scans, recordings and what the black box catches are kept here by themselves." }
        T { visible: h.o !== null && h.list.length > 0; kind: "small"; width: parent.width; text: h.o ? h.o.usedMb + " MB of " + h.o.maxMb + " MB used. When it is full nothing old is deleted by itself, unless the settings say so." : "" }
    }
}
