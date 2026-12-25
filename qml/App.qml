// App.qml - the app: what the service says, the colours, and which page is shown. Every other file uses it by its id "app".
import QtQuick 2.0
import "Units.js" as U
import "Health.js" as H

Item {
    id: app
    clip: true
    property bool tile: false                     // a place on the home screen
    property bool onScreen: true
    property string base: "http://127.0.0.1:47120/api/"
    signal fullScreenAsked()

    // ---- what the service says
    property var s: null                          // /api/state, every second; null: not heard yet
    property int misses: 0
    property var set: s ? s.settings : ({ theme: "dark", temp: "C", pressure: "bar", distance: "km", textScale: 100, favourites: "", accepted: 1 })
    property var meta: []                         // everything about every value; changes with the vehicle
    property var by: ({})                         // the same by id
    property var now: ({})                        // the values that are on the screen, by id
    property var held: ({})                       // how many items show a value
    property var modules: []
    property var sticks: []
    property bool opened: false
    property var last: null                       // the last scan of this session, whole
    property string lastFile: ""
    property bool on: s !== null && s.phase === "on"
    property bool sim: s !== null && s.simulated && (s.phase === "on" || s.phase === "lost" || s.phase === "connecting")
    property bool locked: s !== null && s.locked && !tile
    property bool scanning: s !== null && s.scan.kind !== ""

    // ---- the colours
    property bool dark: set.theme === "dark" || (set.theme === "auto" && night)
    property bool night: true
    property real k: set.textScale / 100
    property color back_: dark ? "#101213" : "#f1f4f5"
    property color card: dark ? "#191919" : "#ffffff"
    property color raised: dark ? "#26292b" : "#ffffff"
    property color ink: dark ? "#e6e9ea" : "#1a1c1d"
    property color dim: dark ? "#a9b0b4" : "#51595d"
    property color line: dark ? "#363a3d" : "#d3d9dc"
    property color primary: dark ? "#8ed3e2" : "#00687a"
    property color filledInk: dark ? "#1a1c1d" : "#e6e9ea"
    property color tonal: dark ? "#25444c" : "#c8e6ed"
    property color dangerFill: dark ? "#ffb4a9" : "#b3261e"
    property var series: dark ? ["#338ced", "#e76624", "#00a888", "#d28e05", "#e24d8b", "#0aac23"] : ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17"]

    // ---- the pages
    property var pages: [["Overview", "dashboard"], ["Diagnostics", "fact_check"], ["Live data", "show_chart"], ["Modules", "developer_board"], ["History", "history"], ["Head unit", "tablet_android"], ["Export", "usb"], ["Settings", "settings"]]
    property var files: ["Overview.qml", "Diagnostics.qml", "LiveData.qml", "Modules.qml", "History.qml", "HeadUnit.qml", "Export.qml", "SettingsPage.qml"]
    property int page: 0
    property var stack: []                        // pages on top of it: [{ file, args }]
    property string shownScan: ""                 // the scan the Diagnostics page shows, "session/file"; "": the last one
    property string exportSession: ""             // what the Export page starts with, "": the last full scan
    property string exportScan: ""

    function open(file, args) { stack = stack.concat([{ file: file, args: args || {} }]) }
    function back() { stack = stack.slice(0, -1) }
    function go(i) { stack = []; page = i }
    function say(text) { toast.text = text; toast.show() }

    // ---- talking to the service
    function ask(method, path, done) {
        var x = new XMLHttpRequest()
        x.onreadystatechange = function () {
            if (x.readyState !== 4) return
            var o = null
            try { o = JSON.parse(x.responseText) } catch (e) { o = null }
            if (done) done(o)
        }
        x.open(method, base + path)
        x.send()
    }
    function get(path, done) { ask("GET", path, done) }
    function enc(o) { var a = [], n; for (n in o) a.push(n + "=" + encodeURIComponent(o[n])); return a.join("&") }
    function post(path, args, done) {             // what goes wrong is said, on whatever page one is
        var q = args ? enc(args) : ""
        ask("POST", path + (q === "" ? "" : "?" + q), function (r) {
            if (!r) say("The service does not answer. It starts about a minute after the unit.")
            else if (!r.ok) say(r.error)
            if (done) done(r && r.ok)
            look()
        })
    }
    function setting(key, value) { post("set", { key: key, value: value }) }

    property bool asking: false
    function look() {
        if (asking) return
        asking = true
        get("state", function (o) {
            asking = false
            if (!o || !o.settings) { if (++misses > 2) s = null; return }
            var fresh = !s || o.session !== s.session || o.phase !== s.phase || o.linkText !== s.linkText || (s.scan.kind !== "" && o.scan.kind === "")
            var ended = s && s.scan.kind !== "" && o.scan.kind === "" ? o.scan.last : ""
            misses = 0; s = o
            if (fresh) loadMeta()
            if (!opened) {                        // the built-in way has worked in this car before: no need to ask
                opened = true
                if (!tile && o.settings.accepted === 1 && o.settings.worked === 1 && o.settings.way === 2 && o.phase === "off") post("connect", { kind: "doip", ip: "", port: 0 })
            }
            if (o.scan.file !== lastFile) loadLast()
            if (ended === "done") say("The scan is complete.")
            else if (ended === "stopped") say("The scan was stopped. What had been read is kept.")
            else if (ended === "lost") say("The connection was lost during the scan. What had been read is kept.")
        })
        var ids = [], n
        for (n in held) if (held[n] > 0) ids.push(n)
        if (ids.length) get("signals?ids=" + ids.slice(0, 40).join(","), function (o) {
            if (!o || !o.signals) return
            var m = {}, i
            for (i = 0; i < o.signals.length; i++) m[o.signals[i].id] = o.signals[i]
            now = m
        })
        if (page === 3 || scanning || stack.length) loadModules()
        if (page === 6 && !tile) get("sticks", function (o) { if (o && o.sticks && JSON.stringify(o.sticks) !== JSON.stringify(sticks)) sticks = o.sticks })
        var h = new Date().getHours()
        night = h < 7 || h >= 19
    }
    function loadMeta() {
        get("signals", function (o) {
            if (!o || !o.signals) return
            var m = {}, i
            for (i = 0; i < o.signals.length; i++) m[o.signals[i].id] = o.signals[i]
            by = m; meta = o.signals
        })
        loadModules()
    }
    function loadModules() { get("modules", function (o) { if (o && o.modules && JSON.stringify(o.modules) !== JSON.stringify(modules)) modules = o.modules }) }
    function loadLast() {
        var f = s.scan.file, p = f.split("/")
        lastFile = f
        if (f === "") { last = null; return }
        get("item?id=" + p[0] + "&file=" + p[1], function (o) { if (o && o.modules && lastFile === f) last = o })
    }
    function hold(id, by_) { if (id === "") return; var h = held; h[id] = (h[id] || 0) + by_; held = h }

    // ---- a value as it is shown: { text, unit, ok, note }
    function value(id) {
        var m = by[id], v = now[id]
        if (!s) return { text: "\u2013", unit: "", ok: false, note: "No data yet" }
        if (!m) return { text: "\u2013", unit: "", ok: false, note: "Loading" }
        var q = v ? v.q : m.q, old = v && v.v !== undefined
        if (q === "unsupported") return { text: "\u2013", unit: "", ok: false, note: "Not supported" }
        if (old && (q === "ok" || q === "stale" || q === "silent")) {
            var c = v.label !== undefined ? { text: v.label, unit: "" } : U.show(id, m.unit, v.v, m.dec, set)
            return { text: c.text, unit: c.unit, ok: q === "ok", raw: v.v, note: q === "ok" ? "" : "Last read " + U.span(v.age) + " ago" }
        }
        return { text: "\u2013", unit: "", ok: false, note: q === "invalid" ? "No valid value" : q === "silent" ? "No answer" : s.phase === "on" || id.indexOf("ihu") === 0 ? (v && v.why ? "Not read now" : "Reading") : "Not connected" }
    }
    function text(id) { var v = value(id); return v.ok || v.raw !== undefined ? v.text + (v.unit === "" ? "" : " " + v.unit) : v.note }
    property bool running: now.rpm !== undefined && now.rpm.q === "ok" && now.rpm.v > 300
    function level(id) {
        var v = value(id)
        if (!v.ok) return ["none", v.note, ""]
        return H.forSignal(id, v.raw, running, now.regen_on !== undefined && now.regen_on.q === "ok" && now.regen_on.v === 1) || ["info", "Read now", ""]
    }

    Timer { interval: 1000; repeat: true; running: app.onScreen; triggeredOnStart: true; onTriggered: app.look() }

    // ---- the screen
    Rectangle { anchors.fill: parent; color: app.back_ }
    MouseArea { anchors.fill: parent }

    Loader { anchors.fill: parent; active: app.tile; source: "Tile.qml" }

    Item {
        id: full
        anchors.fill: parent; visible: !app.tile
        Rectangle {
            id: rail
            width: 104; height: parent.height; color: app.card
            Column {
                y: 6; width: parent.width
                Repeater {
                    model: app.pages
                    Item {
                        objectName: "nav:" + modelData[0]
                        width: rail.width; height: Math.min(104, (rail.height - 12) / 8)
                        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; y: 10; width: 68; height: 42; radius: 21; color: app.page === index ? app.tonal : "transparent"
                                    Ic { anchors.centerIn: parent; name: modelData[1]; opacity: app.page === index ? 1 : 0.75 } }
                        Text { y: 57; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: modelData[0]; color: app.page === index ? app.ink : app.dim; font.pixelSize: 17; font.bold: app.page === index }
                        MouseArea { anchors.fill: parent; onClicked: app.go(index) }
                    }
                }
            }
        }
        Rectangle {                               // simulated values can never be taken for real ones
            id: simBar
            visible: app.sim; x: rail.width; width: parent.width - x; height: visible ? 48 : 0; color: "#fbb315"
            Row { anchors.centerIn: parent; spacing: 10
                Ic { name: "science"; state_: true; size: 28 }
                Text { text: "SIMULATION \u2013 not a vehicle"; color: "#1b1400"; font.pixelSize: 22; font.bold: true } }
        }
        Item {
            id: body
            x: rail.width; y: simBar.height; width: parent.width - x; height: parent.height - y - recBar.height
            Repeater {                            // a page is made when it is first asked for, and then keeps its filters and its place
                model: app.files
                Loader {
                    property bool seen: false
                    anchors.fill: parent; visible: app.page === index && app.stack.length === 0
                    active: seen || app.page === index
                    onVisibleChanged: if (visible) seen = true
                    Component.onCompleted: if (visible) seen = true
                    source: active ? modelData : ""
                }
            }
            Loader {
                id: top_
                property var step: app.stack.length ? app.stack[app.stack.length - 1] : null
                anchors.fill: parent; visible: step !== null
                onStepChanged: { source = ""; if (step) setSource(step.file + ".qml", { args: step.args }) }
            }
        }
        RecordBar { id: recBar; x: rail.width; width: parent.width - x; anchors.bottom: parent.bottom }
        Locked { anchors.fill: parent; visible: app.locked }
        Welcome { anchors.fill: parent; visible: app.s !== null && app.set.accepted === 0 }
    }
    property alias keyboard: kb
    property alias question: ask_
    Keyboard { id: kb; anchors.fill: parent }
    Ask { id: ask_; anchors.fill: parent }
    property bool typing: kb.visible || ask_.visible
    onTypingChanged: if (typing) toast.opacity = 0      // it would lie over the buttons
    onLockedChanged: if (locked) { kb.visible = false; ask_.visible = false }

    Rectangle {
        id: toast
        property string text: ""
        function show() { opacity = 1; gone.restart() }
        opacity: 0; visible: opacity > 0; Behavior on opacity { NumberAnimation { duration: 200 } }
        anchors.right: parent.right; anchors.rightMargin: 20; anchors.bottom: parent.bottom; anchors.bottomMargin: 20 + (app.tile ? 0 : recBar.height)
        width: parent.width - (app.tile || app.locked ? 40 : 144); height: msg.height + 36; radius: 18; color: app.ink
        Text { id: msg; x: 24; y: 18; width: parent.width - 48; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: toast.text; color: app.back_; font.pixelSize: 23 }
        Timer { id: gone; interval: 3000 + toast.text.length * 50; onTriggered: toast.opacity = 0 }
    }
}
