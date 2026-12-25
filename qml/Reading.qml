// one value: what it is now, its graph, where it comes from
import QtQuick 2.0
import "Units.js" as U

Item {
    id: r
    property var args: ({})
    property string sig: args.id || ""
    property var m: app.by[sig]
    property var v: app.value(sig)
    property var l: app.level(sig)
    property string span: "60"
    property var g: null
    property var line: g && m ? [{ id: sig, name: m.name, unit: m.unit, dec: m.dec, color: app.series[0], points: g.points }] : []
    function show(x) { if (x === undefined || !m) return "\u2013"; var a = U.show(sig, m.unit, x, m.dec, app.set); return a.text + " " + a.unit }
    function look() { if (sig !== "") app.get("graph?ids=" + sig + "&span=" + span, function (o) { if (o && o.series && o.series.length) r.g = o.series[0] }) }
    onSigChanged: { g = null; look() }
    onSpanChanged: look()
    Timer { interval: +r.span > 300 ? 3000 : 1000; repeat: true; running: r.visible && app.onScreen; onTriggered: r.look() }
    Hold { sig: r.sig }
    Hold { sig: "rpm" }

    Header { id: head; title: r.m ? r.m.name : ""; sub: r.m ? r.m.cat : "" }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        Card {
            T { objectName: "bigValue"; text: r.v.raw !== undefined ? r.v.text + (r.v.unit === "" ? "" : " " + r.v.unit) : r.v.note; font.pixelSize: 56; font.bold: true; width: parent.width; wrapMode: Text.NoWrap; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 26 }
            Status { visible: r.v.ok; level: r.l[0]; label: r.l[1] }
            T { visible: r.v.raw !== undefined && !r.v.ok; text: r.v.note; color: app.dim }
            T { visible: r.v.ok && r.l[2] !== ""; width: parent.width; color: app.dim; text: r.l[2] + " This is a general limit of this app, not Volvo's." }
            T { visible: !r.v.ok && text !== ""; width: parent.width; color: app.dim; text: app.now[r.sig] && app.now[r.sig].why ? app.now[r.sig].why : r.m && r.m.why ? r.m.why : "" }
        }
        Card {
            Chips { width: parent.width; value: r.span; items: [["60", "1 min"], ["300", "5 min"], ["1200", "20 min"]]; onChosen: r.span = value }
            Plot { width: parent.width; height: 240; lines: r.line; from: -r.span; to: 0 }
            Row { width: parent.width
                Repeater { model: [["Lowest", "min"], ["Average", "avg"], ["Highest", "max"]]
                    Column { width: parent.width / 3; T { kind: "small"; text: modelData[0] } T { text: r.g && r.g.count ? r.show(r.g[modelData[1]]) : "\u2013" } } } }
        }
        Row { spacing: 12
            Btn { objectName: "recordOne"; visible: app.s !== null && !app.s.recording.on; icon: "fiber_manual_record"; label: "Record"; kind: "tonal"; onClicked: app.post("record", { ids: r.sig }) }
            Btn { kind: "outline"; icon: "history"; label: "History"; onClicked: app.go(4) } }
        Card {
            T { width: parent.width; text: r.m ? r.m.text : "" }
            KeyValue { name: "Source"; value: r.m ? r.m.source : "" }
            KeyValue { visible: r.m !== undefined && r.m.module !== ""; name: "Module"; value: r.m ? r.m.module : "" }
            KeyValue { name: "Kept in"; value: r.m ? (r.m.unit !== "" ? r.m.unit : "no unit") : "" }
            KeyValue { visible: r.m !== undefined && r.m.every > 0; name: "Read every"; value: r.m ? r.m.every + " s at best" : "" }
            T { visible: r.m !== undefined && r.m.source.indexOf("OBDb") >= 0; kind: "small"; width: parent.width; text: "Volvo has not published this value. How it is read was worked out by the OBDb project from recordings of other cars, so it may be wrong on yours." }
        }
    }
}
