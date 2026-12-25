import QtQuick 2.0
import "Health.js" as H

Item {
    id: p
    property var args: ({})
    property var m: { var i; for (i = 0; i < app.modules.length; i++) if (app.modules[i].code === args.code) return app.modules[i]; return { code: args.code || "", name: "", state: "unknown", dtcs: 0, checked: 0, ident: [], what: "", basis: "", address: "", rtt: 0 } }
    property var l: H.moduleState(m)
    property var inScan: { var i; if (app.last) for (i = 0; i < app.last.modules.length; i++) if (app.last.modules[i].code === m.code) return app.last.modules[i]; return null }
    property var live: { var a = [], i; for (i = 0; i < app.meta.length; i++) if (app.meta[i].module === m.code || (app.meta[i].module === "ECM" && m.code === "ECM-OBD")) if (app.meta[i].offered === 1) a.push(app.meta[i].id); return a }
    Header { id: head; title: p.m.code; sub: p.m.name }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        Card {
            Status { level: p.l[0]; label: p.l[1] }
            T { visible: p.inScan !== null; width: parent.width; text: p.inScan ? p.inScan.stateText : ""; color: app.dim }
            T { width: parent.width; text: p.m.what }
            KeyValue { name: "Address"; value: p.m.address }
            KeyValue { visible: p.m.rtt > 0; name: "Answer time"; value: p.m.rtt + " ms" }
            KeyValue { visible: p.m.basis !== ""; name: "Address from"; value: p.m.basis }
        }
        Btn { objectName: "scanOne"; visible: app.on && !app.scanning; icon: "fact_check"; label: "Scan this module"; onClicked: app.post("scan", { kind: "module", module: p.m.index }) }
        ScanCard { visible: app.scanning }
        Card {
            visible: p.m.ident.length > 0
            T { kind: "head"; text: "Identification" }
            Repeater { model: p.m.ident; KeyValue { name: modelData[0]; value: modelData[1] } }
        }
        T { visible: p.m.ident.length === 0; width: parent.width; color: app.dim; text: "Part numbers and software appear here after a scan, if the module gives them." }
        Card {
            visible: p.inScan !== null && p.inScan.dtcs.length > 0
            T { kind: "head"; text: "Fault codes" }
            Repeater { model: p.inScan ? p.inScan.dtcs : []
                Item { width: parent.width; height: 92
                    T { y: 10; text: modelData.code + (modelData.ftb ? "-" + modelData.ftb : ""); font.bold: true }
                    Status { y: 10; anchors.right: parent.right; property var s: H.code(modelData); level: s[0]; label: s[1] }
                    T { kind: "small"; y: 46; width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight; text: modelData.title || "Defined by the maker" }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
                    MouseArea { anchors.fill: parent; onClicked: app.open("Fault", { c: modelData, m: p.m.code, name: p.m.name, session: app.lastFile.split("/")[0], scan: app.last }) } } }
        }
        Card {
            visible: p.live.length > 0
            T { kind: "head"; text: "Live values" }
            Repeater { model: p.live
                Item { width: parent.width; height: 62
                    Hold { sig: modelData }
                    T { anchors.verticalCenter: parent.verticalCenter; width: parent.width * 0.6; text: app.by[modelData].name; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                    T { anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; text: app.text(modelData) }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
                    MouseArea { anchors.fill: parent; onClicked: app.open("Reading", { id: modelData }) } } }
        }
        T { kind: "small"; width: parent.width; text: "Reset counters and the operating voltage of single modules are not standardised, so they are not shown here." }
    }
}
