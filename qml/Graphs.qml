// several values under each other over the same time: each has its own scale, and never two scales in one graph
import QtQuick 2.0
import "Units.js" as U

Item {
    id: g
    property var args: ({})
    property var all: args.ids || []
    property var ids: { var a = [], i; for (i = 0; i < all.length; i++) if (app.by[all[i]] && app.by[all[i]].offered === 1) a.push(all[i]); return a }
    property var missing: { var a = [], i; for (i = 0; i < all.length; i++) if (app.by[all[i]] && app.by[all[i]].offered !== 1) a.push(app.by[all[i]].name); return a }
    property string span: "60"
    property var data_: ({})
    property var groups: {                        // what belongs together is drawn together: the same unit, asked for and there
        var pair = { rail_is: "rail_want", boost_is: "boost_want", egr_is: "egr_want", vgt_is: "vgt_want", tcm_is: "tcm_want", dpf_t_out: "dpf_t_in", egt2: "egt1" }, out = [], i
        for (i = 0; i < ids.length; i++) {
            var p = pair[ids[i]]
            if (p && ids.indexOf(p) >= 0) continue
            var a = [ids[i]], k
            for (k in pair) if (pair[k] === ids[i] && ids.indexOf(k) >= 0) a.push(k)
            out.push(a)
        }
        return out
    }
    function look() { if (ids.length) app.get("graph?ids=" + ids.join(",") + "&span=" + span, function (o) { if (!o || !o.series) return; var m = {}, i; for (i = 0; i < o.series.length; i++) m[o.series[i].id] = o.series[i]; g.data_ = m }) }
    function linesOf(sigs, data, by) { var a = [], i; for (i = 0; i < sigs.length; i++) { var m = by[sigs[i]], d = data[sigs[i]]; if (m) a.push({ id: m.id, name: m.name, unit: m.unit, dec: m.dec, color: app.series[i], points: d ? d.points : [] }) } return a }
    onIdsChanged: look()
    onSpanChanged: look()
    Timer { interval: 1000; repeat: true; running: g.visible && app.onScreen; onTriggered: g.look() }

    Header { id: head; title: args.name || "Graphs"
        Btn { objectName: "record"; visible: app.s !== null && !app.s.recording.on && g.ids.length > 0; icon: "fiber_manual_record"; label: "Record"; onClicked: app.post("record", g.args.preset ? { preset: g.args.preset } : { ids: g.ids.join(",") }) } }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        Chips { width: parent.width; value: g.span; items: [["60", "1 min"], ["300", "5 min"], ["1200", "20 min"]]; onChosen: g.span = value }
        Repeater {
            model: g.groups.length
            Card {
                id: card
                property var sigs: g.groups[index] || []
                property var graph: g.linesOf(sigs, g.data_, app.by)
                gap: 8
                Repeater {
                    model: card.sigs
                    Item { width: parent.width; height: 34
                        Hold { sig: modelData }
                        Rectangle { visible: card.sigs.length > 1; width: 22; height: 5; radius: 2; color: app.series[index]; anchors.verticalCenter: parent.verticalCenter }
                        T { x: card.sigs.length > 1 ? 32 : 0; text: app.by[modelData] ? app.by[modelData].name : ""; width: parent.width - x - 170; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                        T { anchors.right: parent.right; font.bold: true; text: app.text(modelData) }
                        MouseArea { anchors.fill: parent; onClicked: app.open("Reading", { id: modelData }) } }
                }
                Plot { width: parent.width; height: 170; from: -g.span; to: 0
                    lines: card.graph }
            }
        }
        T { visible: g.missing.length > 0; kind: "small"; width: parent.width; text: "Not offered by this vehicle: " + g.missing.join(", ") + "." }
        Notice { visible: g.ids.length === 0; icon: "show_chart"; title: app.on ? "Not offered" : "Not connected"; text: app.on ? "This vehicle offers none of these values." : "Connect to a vehicle to see these values."; action: app.on ? "" : "Connect"; onClicked: app.open("Connect") }
    }
}
