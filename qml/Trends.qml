// what has changed over many drives. A hint, never a diagnosis
import QtQuick 2.0

Item {
    id: p
    property var o: null
    Component.onCompleted: app.get("trends", function (t) { if (t && t.figures) p.o = t })
    Header { id: head; title: "Trends"; sub: "Compared with this vehicle's own past" }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        T { width: parent.width; color: app.dim; text: p.o ? "Taken from " + p.o.trips + (p.o.trips === 1 ? " drive" : " drives") + " while the app was connected. A comparison needs at least " + p.o.needed + " readings. Simulated drives do not count." : "" }
        Repeater {
            model: p.o ? p.o.figures : []
            Card {
                id: c
                property var f: modelData
                property real top_: Math.max.apply(null, f.values.concat([0.001]))
                Item { width: parent.width; height: n.height
                    T { id: n; kind: "head"; text: c.f.name; width: parent.width - 210 }
                    Status { anchors.right: parent.right; level: c.f.changed === undefined ? "none" : c.f.changed ? "watch" : "good"; label: c.f.changed === undefined ? "Too few yet" : c.f.changed ? "Changed" : "As usual" } }
                T { width: parent.width; color: app.dim; text: c.f.text }
                Row { visible: c.f.values.length > 0; width: parent.width; height: 70; spacing: 2
                    Repeater { model: c.f.values; Rectangle { width: Math.min(24, (c.width - 40) / c.f.values.length - 2); height: Math.max(3, 66 * modelData / c.top_); anchors.bottom: parent.bottom; radius: 3; color: app.series[0] } } }
                T { visible: c.f.values.length > 0; width: parent.width; text: (c.f.usual !== undefined ? "Usual " + c.f.usual + ", lately " + c.f.recent : "Last " + c.f.values[c.f.values.length - 1]) + " " + c.f.unit + ", from " + c.f.count + (c.f.count === 1 ? " reading" : " readings") }
                T { visible: c.f.rule !== undefined; kind: "small"; width: parent.width; text: c.f.rule || "" }
            }
        }
    }
}
