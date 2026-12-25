import QtQuick 2.0
import "Units.js" as U

Item {
    id: e
    property var job: app.s ? app.s.export : null
    property bool busy: job !== null && (job.phase === "making" || job.phase === "writing")
    property var info: null                       // the session that is chosen
    property string ses: ""
    property string scan: ""
    property string before: ""
    property string stick: ""
    property var what: ({ recordings: true, events: true, notes: true, ihu: true, logs: false })
    property var form: ({ html: true, pdf: true, csv: true, json: true, txt: false, zip: false })
    property var hide: ({ hideVin: true, hideSerial: true, hideOdo: false })
    property var preview: null
    property bool options: false
    function pick() {                             // what was asked for elsewhere, or else the last full scan
        if (app.exportSession !== "") { ses = app.exportSession; scan = app.exportScan; load(); return }
        app.get("sessions", function (o) {
            var i
            if (!o || !o.sessions || app.exportSession !== "") return
            for (i = 0; i < o.sessions.length; i++) if (o.sessions[i].scans > 0) { ses = o.sessions[i].info.id; scan = ""; load(); return }
            for (i = 0; i < o.sessions.length; i++) if (o.sessions[i].recordings + o.sessions[i].events > 0) { ses = o.sessions[i].info.id; scan = ""; load(); return }
            ses = ""; info = null
        })
    }
    function load() {
        app.get("session?id=" + ses, function (o) {
            var i, full = "", any = ""
            if (!o || !o.info) { info = null; return }
            for (i = 0; i < o.items.length; i++) if (o.items[i].type === "scan") { any = o.items[i].file; if (o.items[i].kind === "full" && o.items[i].outcome === "complete") full = any }
            if (scan === "") scan = full !== "" ? full : any
            info = o
        })
    }
    function scans() { var a = [], i; if (info) for (i = 0; i < info.items.length; i++) if (info.items[i].type === "scan") a.push([info.items[i].file, (info.items[i].kind === "full" ? "Full" : info.items[i].kind === "quick" ? "Quick" : "Module") + " scan, " + info.items[i].faults + " codes"]); return a }
    function put(o, k) { var a = {}, n; for (n in o) a[n] = o[n]; a[k] = !a[k]; return a }
    function run(write) {
        var q = { id: ses, scan: scan, stick: stick, write: write ? 1 : 0 }, k
        for (k in what) q[k] = what[k] ? 1 : 0
        for (k in form) q[k] = form[k] ? 1 : 0
        for (k in hide) q[k] = hide[k] ? 1 : 0
        if (before !== "") { q.beforeSession = ses; q.beforeScan = before }
        preview = null
        app.post("export", q)
    }
    onVisibleChanged: if (visible) { app.look(); pick() } else app.exportSession = ""
    Component.onCompleted: if (visible) pick()
    property var sticks_: app.sticks
    onSticks_Changed: { var i, ok = false; for (i = 0; i < sticks_.length; i++) if (sticks_[i].id === stick) ok = true; if (!ok) stick = sticks_.length ? sticks_[0].id : "" }
    property string phase: job ? job.phase : ""
    onPhaseChanged: if (phase === "ready") app.get("export/preview", function (o) { if (o && o.files) e.preview = o })

    Scroll {
        anchors.fill: parent
        Item { width: parent.width; height: 76; T { kind: "title"; text: "Export"; anchors.verticalCenter: parent.verticalCenter } }
        Notice { visible: e.info === null && !e.busy; icon: "usb"; title: "Nothing to export yet"; text: "Run a scan or make a recording first." }

        Card {
            visible: e.info !== null
            T { kind: "head"; width: parent.width; text: e.info ? e.info.info.name : "" }
            T { width: parent.width; color: app.dim; text: e.info ? U.when(e.info.info.started) : "" }
            Status { visible: e.info !== null && !!e.info.info.simulated; level: "watch"; label: "Simulated. The report says so." }
            Chips { visible: e.info !== null && items.length > 1; width: parent.width; items: e.scans(); value: e.scan; onChosen: { e.scan = value; if (e.before === value) e.before = "" } }
            T { visible: e.info !== null && e.scans().length === 0; width: parent.width; text: "This session has no scan; its recordings and notes can be exported." }
            Btn { kind: "text"; icon: "history"; label: "Choose another session"; onClicked: app.go(4) }
        }
        Card {
            T { kind: "head"; text: "USB stick" }
            T { visible: app.sticks.length === 0; width: parent.width; color: app.dim; text: "None found. Plug a stick into the vehicle's USB socket; FAT32 works. It appears here by itself." }
            Repeater {
                model: app.sticks
                Rectangle {
                    objectName: "stick:" + modelData.id
                    width: parent.width; height: 84; radius: 16; color: e.stick === modelData.id ? app.tonal : "transparent"; border.width: e.stick === modelData.id ? 0 : 2; border.color: app.line
                    Ic { x: 18; anchors.verticalCenter: parent.verticalCenter; name: e.stick === modelData.id ? "check_circle" : "usb" }
                    T { x: 66; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 80; text: "Stick " + modelData.id + ": " + (modelData.readable ? modelData.freeMb + " MB free of " + modelData.totalMb + " MB" : "cannot be read") }
                    MouseArea { anchors.fill: parent; onClicked: e.stick = modelData.id }
                }
            }
        }
        Card {
            visible: e.busy || (e.job !== null && (e.job.phase === "done" || e.job.error !== ""))
            Status { level: e.busy ? "info" : e.job && e.job.phase === "done" ? "good" : "act"; label: !e.job ? "" : e.job.phase === "making" ? "Making the files" : e.job.phase === "writing" ? "Writing and checking" : e.job.phase === "done" ? "Written and checked" : "Not exported" }
            Rectangle { visible: e.busy; width: parent.width; height: 12; radius: 6; color: app.line
                Rectangle { height: 12; radius: 6; color: app.primary; width: e.job && e.job.total ? Math.max(12, parent.width * Math.min(1, e.job.done / e.job.total)) : 12 } }
            T { visible: e.busy; width: parent.width; color: app.dim; text: e.job ? e.job.step : "" }
            T { objectName: "exportError"; visible: e.job !== null && e.job.error !== "" && !e.busy; width: parent.width; text: e.job ? e.job.error : "" }
            T { visible: e.job !== null && e.job.phase === "done"; width: parent.width; text: e.job ? e.job.files + " files, " + U.size(e.job.kb) + ", are in " + e.job.target.replace(/^\\[^\\]*\\/, "").replace(/\\/g, "/") + " on the stick. Each was read back and compared. You can take the stick out now." : "" }
            Btn { objectName: "stopExport"; visible: e.busy; kind: "outline"; icon: "stop"; label: "Stop"; onClicked: app.post("export/stop") }
            Btn { objectName: "again"; visible: !e.busy && e.job !== null && e.job.phase === "ready"; icon: "refresh"; label: "Write again"; active: e.stick !== ""; onClicked: app.post("export/write", { stick: e.stick }) }
        }
        Btn { objectName: "exportNow"; visible: e.info !== null && !e.busy; active: e.stick !== ""; icon: "usb"; label: "Export to the stick"; onClicked: e.run(true) }
        Row { visible: e.info !== null && !e.busy; spacing: 12
            Btn { objectName: "preview"; kind: "tonal"; icon: "visibility"; label: "Preview"; onClicked: e.run(false) }
            Btn { objectName: "options"; kind: "outline"; icon: "settings"; label: e.options ? "Fewer options" : "Options"; onClicked: e.options = !e.options } }
        T { visible: e.info !== null && !e.options; kind: "small"; width: parent.width; text: "Report as HTML and PDF, tables as CSV, everything as JSON. " + (e.hide.hideVin ? "The VIN is left out." : "The VIN is included.") + " This app does not read where the vehicle is." }
        Card {
            visible: e.options && !e.busy && e.info !== null
            T { kind: "head"; text: "What goes in" }
            Flow { width: parent.width; spacing: 10; Repeater { model: [["recordings", "Recordings"], ["events", "Black box"], ["notes", "Notes"], ["ihu", "Head unit"], ["logs", "Logs"]]; Chip { objectName: "what:" + modelData[0]; label: modelData[1]; on: !!e.what[modelData[0]]; onClicked: e.what = e.put(e.what, modelData[0]) } } }
            T { kind: "head"; text: "Files" }
            Flow { width: parent.width; spacing: 10; Repeater { model: [["html", "HTML"], ["pdf", "PDF"], ["txt", "Text"], ["csv", "CSV"], ["json", "JSON"], ["zip", "All in a ZIP too"]]; Chip { objectName: "form:" + modelData[0]; label: modelData[1]; on: !!e.form[modelData[0]]; onClicked: e.form = e.put(e.form, modelData[0]) } } }
            T { kind: "head"; text: "Left out" }
            Flow { width: parent.width; spacing: 10; Repeater { model: [["hideVin", "VIN"], ["hideSerial", "Serial numbers"], ["hideOdo", "Odometer"]]; Chip { objectName: "hide:" + modelData[0]; label: modelData[1]; on: !!e.hide[modelData[0]]; onClicked: e.hide = e.put(e.hide, modelData[0]) } } }
            T { visible: e.scans().length > 1; kind: "head"; text: "Compare with" }
            Chips { visible: e.scans().length > 1; width: parent.width; items: [["", "Nothing"]].concat(e.scans().filter(function (s) { return s[0] !== e.scan })); value: e.before; onChosen: e.before = value }
        }
        Card {
            visible: e.preview !== null && !e.busy
            T { kind: "head"; text: "Preview" }
            T { width: parent.width; color: app.dim; text: { var a = [], i; if (e.preview) for (i = 0; i < e.preview.files.length; i++) a.push(e.preview.files[i].name.replace(/\\/g, "/") + ", " + e.preview.files[i].kb + " kB"); return a.join("\n") } }
            Btn { visible: e.job !== null && e.job.phase === "ready"; objectName: "writePreview"; icon: "usb"; label: "Write this to the stick"; active: e.stick !== ""; onClicked: app.post("export/write", { stick: e.stick }) }
            Btn { objectName: "readPreview"; visible: e.preview !== null && e.preview.text !== ""; kind: "tonal"; label: "Read the report"; onClicked: app.open("Preview", { text: e.preview.text }) }
            T { visible: e.preview !== null && e.preview.text === ""; kind: "small"; width: parent.width; text: "Switch on \u201cText\u201d under Options to read the report here before it is written." }
        }
    }
}
