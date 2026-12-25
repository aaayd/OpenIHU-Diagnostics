// one fault code: what it says, what was measured, what can be done next
import QtQuick 2.0
import "Health.js" as H

Item {
    id: f
    property var args: ({})
    property var c: args.c || { code: "", status: [] }
    property var l: H.code(c)
    property var g: null
    property var others: { var a = [], i, k; if (args.scan) for (i = 0; i < args.scan.modules.length; i++) for (k = 0; k < args.scan.modules[i].dtcs.length; k++) if (args.scan.modules[i].dtcs[k].code === c.code && args.scan.modules[i].code !== args.m) a.push(args.scan.modules[i].code); return a }
    Component.onCompleted: load()
    onArgsChanged: load()
    function load() { if (args.c && !g) app.get("guide?code=" + args.c.code, function (o) { if (o && o.code) f.g = o }) }
    property var words: ({ active: "active: the module sees the fault now", stored: "stored: confirmed and kept", pending: "pending: seen once, not confirmed yet", intermittent: "intermittent: it was there, but not at the moment", permanent: "permanent: only the module itself can clear it" })

    Header { id: head; title: f.c.code + (f.c.ftb ? "-" + f.c.ftb : ""); sub: args.m + ", " + args.name }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        T { kind: "head"; width: parent.width; text: f.c.title || (f.c.standard ? "No title in this app's list" : "Defined by the maker. This app does not know what it means and does not guess.") }
        Card {
            Status { level: f.l[0]; label: f.l[1] }
            Repeater { model: f.c.status || []; T { width: parent.width; color: app.dim; text: f.words[modelData] || modelData } }
            KeyValue { visible: !!f.c.ftbText; name: "Kind of failure"; value: f.c.ftbText || "" }
            KeyValue { name: "Code as sent"; value: f.c.raw || "" }
            KeyValue { visible: !!f.c.statusByte; name: "Status byte"; value: f.c.statusByte || "" }
            KeyValue { visible: f.others.length > 0; name: "Also in"; value: f.others.join(", ") }
        }
        Card {
            visible: f.c.freeze !== undefined && f.c.freeze.length > 0
            T { kind: "head"; text: "When it was set"; width: parent.width }
            Repeater { model: f.c.freeze || []; KeyValue { name: modelData.name; value: shown.show(modelData) } }
        }
        Card {
            visible: f.c.extra !== undefined && f.c.extra.length > 0
            T { kind: "head"; text: "Kept by the module"; width: parent.width }
            T { kind: "small"; width: parent.width; text: "In the maker's own layout, so it is shown as it came." }
            Repeater { model: f.c.extra || []; Column { width: parent.width; T { kind: "small"; text: modelData.label } T { width: parent.width; text: modelData.hex; wrapMode: Text.WrapAnywhere } } }
        }
        Card {
            visible: f.g !== null && f.g.found
            T { kind: "head"; text: f.g && f.g.exact ? "What it means" : "What codes of this kind mean"; width: parent.width }
            T { width: parent.width; text: f.g ? f.g.means || "" : "" }
            T { visible: f.g !== null && f.g.related !== undefined; kind: "small"; width: parent.width; text: f.g && f.g.related ? "Concerns: " + f.g.related.join(", ") : "" }
            T { kind: "head"; text: "Possible causes" }
            Repeater { model: f.g && f.g.causes ? f.g.causes : []; T { width: parent.width; text: "\u2022  " + modelData } }
            T { kind: "head"; text: "Safe checks" }
            Repeater { model: f.g && f.g.checks ? f.g.checks : []; T { width: parent.width; text: (index + 1) + ".  " + modelData } }
        }
        Card {
            visible: f.g !== null && f.g.found && f.g.live !== undefined && f.g.live.length > 0
            T { kind: "head"; text: "Values to watch"; width: parent.width }
            Repeater {
                model: f.g && f.g.live ? f.g.live : []
                Item {
                    width: parent.width; height: 64
                    Hold { sig: modelData }
                    T { anchors.verticalCenter: parent.verticalCenter; width: parent.width * 0.6; text: app.by[modelData] ? app.by[modelData].name : modelData; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                    T { anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; text: app.text(modelData) }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
                    MouseArea { anchors.fill: parent; onClicked: app.open("Reading", { id: modelData }) }
                }
            }
            Btn { kind: "tonal"; icon: "show_chart"; label: "Show them together"; onClicked: app.open("Graphs", { ids: f.g.live.slice(0, 6), name: f.c.code }) }
        }
        Btn { objectName: "faultNote"; kind: "outline"; icon: "note_add"; label: "Write a note"; onClicked: app.keyboard.open("Note on " + f.c.code, "It is kept with this session and goes into the report.", "", "text", 400, function (t) { if (t !== "") app.post("session/note", { id: f.args.session, text: f.c.code + ", " + f.args.m + ": " + t }, function (ok) { if (ok) app.say("Saved.") }); return "" }) }
        T { kind: "small"; width: parent.width; text: (f.g ? "Titles: " + f.g.titlesFrom.split(",").slice(0, 2).join(",") + ". General advice, version " + f.g.version + ": " : "") + "this project's own, about such codes in general. It is not from Volvo." }
    }
    Frozen { id: shown }
}
