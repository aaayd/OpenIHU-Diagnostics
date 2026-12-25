// starting a scan, and how far it is
import QtQuick 2.0

Card {
    id: c
    property var scan: app.s ? app.s.scan : null
    visible: app.on
    T { visible: !app.scanning; kind: "head"; text: "Scan the vehicle"; width: parent.width }
    T { visible: !app.scanning; width: parent.width; color: app.dim; text: "Quick: " + (app.s && app.s.link === "elm" ? "the emission-related codes, in seconds." : "the main modules.") + " Full: every known module, with snapshots and part numbers. Ignition on." }
    Row {
        visible: !app.scanning; spacing: 12
        Btn { objectName: "fullScan"; label: "Full scan"; icon: "fact_check"; onClicked: app.post("scan", { kind: "full" }) }
        Btn { objectName: "quickScan"; label: "Quick scan"; kind: "tonal"; onClicked: app.post("scan", { kind: "quick" }) }
    }
    T { visible: app.scanning; kind: "head"; width: parent.width; text: !c.scan ? "" : c.scan.kind === "find" ? "Looking for modules" : c.scan.kind === "module" ? "Reading one module" : c.scan.kind === "quick" ? "Quick scan" : "Full scan" }
    Rectangle {
        visible: app.scanning; width: parent.width; height: 12; radius: 6; color: app.line
        Rectangle { height: 12; radius: 6; color: app.primary; width: c.scan && c.scan.total > 0 ? Math.max(12, parent.width * Math.min(1, c.scan.done / c.scan.total)) : 12 }
    }
    T { visible: app.scanning; width: parent.width; color: app.dim; text: c.scan ? c.scan.done + " of " + c.scan.total + (c.scan.at !== "" ? ": " + c.scan.at : "") : "" }
    Btn { objectName: "stopScan"; visible: app.scanning; kind: "outline"; icon: "stop"; active: !(c.scan && c.scan.stopping); label: c.scan && c.scan.stopping ? "Stopping" : "Stop"; onClicked: app.post("scan/stop") }
}
