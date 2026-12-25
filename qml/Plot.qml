// A line over time. Drawn with plain rectangles, one for each stretch: whether this unit's Qt has a Canvas is not known, and
// a screen that asks for something it lacks does not load at all. One unit and one axis; several lines only if they share both.
import QtQuick 2.0
import "Units.js" as U

Item {
    id: p
    property var lines: []                        // [{ id, name, unit, dec, color, points: [[t, value], ...] }], t rising
    property real from: -60
    property real to: 0
    property var marks: []                        // [[t, text], ...]
    property real cursor: NaN                     // where the finger is
    property bool clock: false                    // seconds from the start; otherwise seconds before now
    property int points: 121
    property real gutter: 82
    property var axis: ({ lo: 0, hi: 1, dec: 0, unit: "" })
    property bool empty: true                     // no reading at all
    property var parts: []                        // for each line its stretches
    height: 190

    function xOf(t) { return gutter + (t - from) / Math.max(0.001, to - from) * (width - gutter - 12) }
    function yOf(v) { return 12 + (axis.hi - v) / (axis.hi - axis.lo) * (height - 46) }
    property bool whole: false                    // sizes come in while the page is still being made; reading the lines then would break their binding
    Component.onCompleted: { whole = true; rebuild() }
    function rebuild() {
        if (!whole) return
        var i, k, lo = Infinity, hi = -Infinity, all = [], out = [], unit = "", dec = 0
        for (i = 0; i < lines.length; i++) {
            var l = lines[i], a = []
            for (k = 0; k < l.points.length; k++) {
                var c = U.convert(l.id, l.unit, l.points[k][1], app.set)
                unit = c.unit; dec = c.dec >= 0 ? c.dec : l.dec
                a.push([l.points[k][0], c.v])
                if (c.v < lo) lo = c.v
                if (c.v > hi) hi = c.v
            }
            all.push(a)
        }
        empty = lo === Infinity
        if (empty) { lo = 0; hi = 1 }
        var least = Math.max(Math.pow(10, -dec) * 4, Math.abs(hi) * 0.01), mid = (lo + hi) / 2       // do not blow noise up to the full height
        if (hi - lo < least) { lo = mid - least / 2; hi = mid + least / 2 }
        var edge = (hi - lo) * 0.06
        axis = { lo: lo - edge, hi: hi + edge, dec: hi - lo < 5 && dec < 1 ? 1 : dec, unit: unit }
        for (i = 0; i < all.length; i++) {
            var seg = [], q = all[i], usual = q.length > 2 ? (q[q.length - 1][0] - q[0][0]) / (q.length - 1) : 1
            var step = Math.max(1, Math.ceil((q.length - 1) / p.points))
            for (k = step; k < q.length + step - 1; k += step) {
                var b = q[Math.min(k, q.length - 1)], s = q[k - step]
                if (b[0] - s[0] > Math.max(12, usual * 8 * step)) continue                      // nothing was read here: no line that pretends otherwise
                var x1 = xOf(s[0]), y1 = yOf(s[1]), x2 = xOf(b[0]), y2 = yOf(b[1]), dx = x2 - x1, dy = y2 - y1
                seg.push({ x: x1, y: y1, n: Math.sqrt(dx * dx + dy * dy) + 1, r: Math.atan2(dy, dx) * 180 / Math.PI })
            }
            out.push(seg)
        }
        parts = out
    }
    function at(l, t) {                           // the reading nearest to t
        var best = null, d = Infinity, i
        for (i = 0; i < l.points.length; i++) if (Math.abs(l.points[i][0] - t) < d) { d = Math.abs(l.points[i][0] - t); best = l.points[i] }
        return best && d <= Math.max(12, (to - from) / 10) ? best : null
    }
    onLinesChanged: rebuild()
    onWidthChanged: rebuild()
    onHeightChanged: rebuild()
    onFromChanged: rebuild()
    onToChanged: rebuild()

    Repeater {
        model: 3
        Item {
            property real v: p.axis.lo + (p.axis.hi - p.axis.lo) * index / 2
            y: p.yOf(v); width: p.width
            Rectangle { x: p.gutter; width: p.width - p.gutter - 12; height: 1; color: app.line }
            Text { width: p.gutter - 10; horizontalAlignment: Text.AlignRight; y: -height / 2; color: app.dim; font.pixelSize: 18; text: p.empty ? "" : U.group(parent.v.toFixed(p.axis.dec)) }
        }
    }
    Repeater {
        model: 4
        Text {
            property real t: p.from + (p.to - p.from) * index / 3
            x: Math.min(p.width - width - 4, Math.max(p.gutter, p.xOf(t) - width / 2)); y: p.height - 26
            color: app.dim; font.pixelSize: 18
            text: p.clock ? (p.to < 120 ? t.toFixed(p.to - p.from < 6 ? 1 : 0) + " s" : Math.floor(t / 60) + ":" + ("0" + Math.floor(t % 60)).slice(-2)) : t > -0.5 ? "now" : p.from < -180 ? Math.round(t / 60) + " min" : Math.round(t) + " s"
        }
    }
    Item {
        x: 0; y: 0; width: p.width; height: p.height - 30; clip: true
        Repeater {
            model: p.marks
            Rectangle { visible: modelData[0] >= p.from && modelData[0] <= p.to; x: p.xOf(modelData[0]); y: 12; width: 2; height: p.height - 46; color: app.dim; opacity: 0.7 }
        }
        Repeater {
            model: p.lines.length
            Item {
                id: one
                property var seg: p.parts[index] || []
                property color ink: p.lines[index] ? p.lines[index].color : app.primary
                Repeater {
                    model: p.points
                    Rectangle {
                        property var g: one.seg[index]
                        visible: g !== undefined
                        x: g ? g.x : 0; y: g ? g.y - 1.5 : 0; width: g ? g.n : 0; height: 3; radius: 1.5
                        color: one.ink; antialiasing: true; transformOrigin: Item.Left; rotation: g ? g.r : 0
                    }
                }
            }
        }
        Rectangle { visible: !isNaN(p.cursor); x: p.xOf(p.cursor) - 1; y: 6; width: 2; height: p.height - 40; color: app.ink }
        Repeater {
            model: isNaN(p.cursor) ? 0 : p.lines.length
            Rectangle {
                property var q: p.lines[index] ? p.at(p.lines[index], p.cursor) : null
                visible: q !== null; width: 14; height: 14; radius: 7; color: p.lines[index] ? p.lines[index].color : app.primary; border.width: 2; border.color: app.card
                x: q ? p.xOf(q[0]) - 7 : 0; y: q ? p.yOf(U.convert(p.lines[index].id, p.lines[index].unit, q[1], app.set).v) - 7 : 0
            }
        }
    }
    T { visible: p.empty; anchors.centerIn: parent; kind: "small"; text: "Nothing read yet" }
}
