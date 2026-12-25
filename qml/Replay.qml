// a recording, or what the black box kept: look around in it, with values under the finger
import QtQuick 2.0
import "Units.js" as U

Item {
    id: p
    property var args: ({})
    property var o: null                          // its description
    property var sigs: o && o.signals ? o.signals : []
    property int pageOf: 0                        // six values at a time
    property real from: 0
    property real to: 0                           // seconds; 0: to the end
    property real length_: 0
    property var data_: []
    property var marks: []
    property real cursor: NaN
    property bool playing: false
    property int asked: 0
    property var ids: { var a = [], i; for (i = pageOf * 6; i < Math.min(sigs.length, pageOf * 6 + 6); i++) a.push(sigs[i].id); return a }
    Component.onCompleted: start()
    onArgsChanged: start()
    function start() { if (args.id && !o) app.get("item?id=" + args.id + "&file=" + args.file, function (r) { if (r && r.signals) { p.o = r; p.load() } else app.say("It cannot be read.") }) }
    function load() {
        var n = ++asked
        if (!ids.length) return
        app.get("series?id=" + args.id + "&file=" + args.file + "&ids=" + ids.join(",") + "&points=120&from=" + Math.round(from * 1000) + "&to=" + Math.round(to * 1000), function (r) {
            if (!r || !r.series || n !== p.asked) return
            var a = [], i, k, m = []
            for (i = 0; i < r.series.length; i++) { var x = r.series[i], q = []; for (k = 0; k < x.points.length; k++) q.push([x.points[k][0] / 1000, x.points[k][1]]); a.push({ id: x.id, points: q, min: x.min, max: x.max, avg: x.avg, count: x.count }) }
            for (i = 0; i < r.marks.length; i++) m.push([r.marks[i][0] / 1000, r.marks[i][1]])
            if (p.to === 0) { p.length_ = r.lengthMs / 1000; p.to = Math.max(0.1, p.length_) }
            p.data_ = a; p.marks = m
        })
    }
    function view(a, b) { var w = Math.min(length_, Math.max(2, b - a)); a = Math.max(0, Math.min(length_ - w, a)); from = a; to = a + w; load() }
    function zoom(f) { var mid = isNaN(cursor) ? (from + to) / 2 : cursor, w = (to - from) * f; view(mid - w / 2, mid + w / 2) }
    function linesOf(d, by) { var i; for (i = 0; i < sigs.length; i++) if (sigs[i].id === d.id) return [{ id: d.id, name: sigs[i].name, unit: sigs[i].unit, dec: by[d.id] ? by[d.id].dec : 1, color: app.series[0], points: d.points }]; return [] }
    function name(id) { return app.by[id] ? app.by[id].name : id }
    function show(id, v) { var m = null, i; for (i = 0; i < sigs.length; i++) if (sigs[i].id === id) m = sigs[i]; if (!m || v === undefined) return "\u2013"; var r = U.show(id, m.unit, v, app.by[id] ? app.by[id].dec : 1, app.set); return r.text + (r.unit ? " " + r.unit : "") }
    Timer { interval: 200; repeat: true; running: p.playing && p.visible; onTriggered: { var c = isNaN(p.cursor) || p.cursor >= p.length_ ? 0 : p.cursor + 0.2; p.cursor = c; if (c > p.to || c < p.from) p.view(c, c + p.to - p.from); if (c >= p.length_) p.playing = false } }

    Header { id: head; title: p.o ? (p.o.type === "event" ? "Black box" : p.o.text) : ""; sub: p.o ? U.when(p.o.started) + ", " + U.span(p.o.seconds) : "" }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: tools.top
        Status { visible: p.o !== null && !!p.o.simulated; level: "watch"; label: "Simulated, not from a vehicle" }
        T { visible: p.o !== null && p.o.type === "event"; width: parent.width; text: p.o ? p.o.text : "" }
        T { visible: p.o !== null && p.o.outcome !== "complete"; width: parent.width; color: app.dim; text: p.o && p.o.outcome === "recovered" ? "The power went or the app ended while this was recorded. It is kept as far as it got." : p.o && p.o.why ? "Ended early: " + p.o.why : "" }
        Repeater {
            model: p.data_
            Card {
                id: c
                gap: 6
                property var d: modelData
                Item { width: parent.width; height: 34
                    T { text: p.name(c.d.id); width: parent.width - 180; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                    T { anchors.right: parent.right; font.bold: true; text: { if (isNaN(p.cursor)) return ""; var q = plot.at(c.d, p.cursor); return q ? p.show(c.d.id, q[1]) : "Not read" } } }
                Plot { id: plot; width: parent.width; height: 170; clock: true; from: p.from; to: p.to; marks: p.marks; cursor: p.cursor
                    lines: p.linesOf(c.d, app.by)
                    MouseArea {
                        objectName: "plotTouch"; anchors.fill: parent; preventStealing: true
                        function put(x) { p.cursor = Math.max(p.from, Math.min(p.to, p.from + (x - plot.gutter) / (plot.width - plot.gutter - 12) * (p.to - p.from))) }
                        onPressed: put(mouse.x); onPositionChanged: put(mouse.x) } }
                T { kind: "small"; width: parent.width; text: c.d.count ? "Lowest " + p.show(c.d.id, c.d.min) + ", average " + p.show(c.d.id, c.d.avg) + ", highest " + p.show(c.d.id, c.d.max) : "Nothing read in this stretch" }
            }
        }
        Row { visible: p.sigs.length > 6; spacing: 12
            Btn { kind: "tonal"; label: "More values"; onClicked: { p.pageOf = (p.pageOf + 1) * 6 < p.sigs.length ? p.pageOf + 1 : 0; p.load() } } }
        Card {
            visible: p.marks.length > 0
            T { kind: "head"; text: "Markers" }
            Repeater { model: p.marks; Item { width: parent.width; height: 60
                T { anchors.verticalCenter: parent.verticalCenter; width: parent.width; text: modelData[0].toFixed(0) + " s   " + modelData[1]; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                MouseArea { anchors.fill: parent; onClicked: { p.cursor = modelData[0]; var w = p.to - p.from; p.view(modelData[0] - w / 2, modelData[0] + w / 2) } } } }
        }
    }
    Rectangle {
        id: tools
        anchors.bottom: parent.bottom; width: parent.width; height: 88; color: app.raised
        Row { anchors.centerIn: parent; spacing: 8
            Btn { objectName: "play"; icon: p.playing ? "pause" : "play_arrow"; kind: "tonal"; onClicked: p.playing = !p.playing }
            Btn { objectName: "earlier"; icon: "arrow_back"; kind: "text"; active: p.from > 0; onClicked: { var w = p.to - p.from; p.view(p.from - w / 2, p.to - w / 2) } }
            Btn { objectName: "later"; icon: "chevron_right"; kind: "text"; active: p.to < p.length_; onClicked: { var w = p.to - p.from; p.view(p.from + w / 2, p.to + w / 2) } }
            Btn { objectName: "zoomIn"; icon: "zoom_in"; kind: "text"; active: p.to - p.from > 2.1; onClicked: p.zoom(0.5) }
            Btn { objectName: "zoomOut"; icon: "zoom_out"; kind: "text"; active: p.to - p.from < p.length_ - 0.1; onClicked: p.zoom(2) }
            T { anchors.verticalCenter: parent.verticalCenter; kind: "small"; text: isNaN(p.cursor) ? "Touch a graph" : "At " + p.cursor.toFixed(1) + " s" }
        }
    }
}
