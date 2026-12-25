// fault codes: of the last scan, or of an older one that was chosen
import QtQuick 2.0
import "Units.js" as U
import "Health.js" as H

Item {
    id: d
    property string tab: "faults"
    property string state_: "all"
    property string sort: "level"
    property string search: ""
    property var other: null                      // an older scan
    property var scan: app.shownScan === "" ? app.last : other
    property string where: app.shownScan === "" ? app.lastFile : app.shownScan
    property var before: null                     // the scan to compare with
    property var older: []
    function load(where_, done) { var p = where_.split("/"); app.get("item?id=" + p[0] + "&file=" + p[1], function (o) { if (o && o.modules) done(o); else app.say("That scan cannot be read.") }) }
    function shown() { var w = app.shownScan; other = null; before = null; if (w !== "") load(w, function (o) { if (app.shownScan === w) d.other = o }) }
    property string wanted: app.shownScan
    onWantedChanged: shown()
    Component.onCompleted: shown()
    onScanChanged: before = null

    // every code of the scan, filtered and sorted
    property var list: {
        var out = [], i, k, order = { act: 0, watch: 1, info: 2, none: 3 }, q = search.toLowerCase()
        if (!scan) return out
        for (i = 0; i < scan.modules.length; i++) for (k = 0; k < scan.modules[i].dtcs.length; k++) {
            var m = scan.modules[i], c = m.dtcs[k], l = H.code(c), text = (c.code + " " + c.ftb + " " + c.title + " " + m.code + " " + m.name).toLowerCase()
            if (state_ !== "all" && (c.status || []).indexOf(state_) < 0) continue
            if (q !== "" && text.indexOf(q) < 0) continue
            out.push({ c: c, m: m.code, name: m.name, l: l })
        }
        out.sort(function (a, b) {
            var x = sort === "level" ? order[a.l[0]] - order[b.l[0]] : sort === "module" ? (a.m < b.m ? -1 : a.m > b.m ? 1 : 0) : 0
            return x || (a.c.code < b.c.code ? -1 : a.c.code > b.c.code ? 1 : a.m < b.m ? -1 : 1)
        })
        return out
    }
    function difference() {
        var out = [], way, i, k, j
        function dtcs(s, code) { for (j = 0; j < s.modules.length; j++) if (s.modules[j].code === code) return s.modules[j]; return null }
        function has(m, raw) { for (j = 0; m && j < m.dtcs.length; j++) if (m.dtcs[j].raw === raw) return true; return false }
        if (!scan || !before) return out
        for (way = 0; way < 2; way++) {
            var a = way ? before : scan, b = way ? scan : before
            for (i = 0; i < a.modules.length; i++) for (k = 0; k < a.modules[i].dtcs.length; k++) {
                var c = a.modules[i].dtcs[k], m = dtcs(b, a.modules[i].code), there = has(m, c.raw)
                if (way && there) continue
                out.push({ c: c, m: a.modules[i].code, what: there ? "Still there" : !(m && m.read && m.read.stored) ? "Not comparable" : way ? "No longer there" : "New" })
            }
        }
        return out
    }
    function loadOlder() { app.get("sessions", function (o) {
        var a = [], i, k
        if (!o || !o.sessions) return
        for (i = 0; i < o.sessions.length && a.length < 12; i++) { var x = o.sessions[i]; if (x.scans > 0 && !!x.info.simulated === !!(d.scan && d.scan.simulated) && (x.info.vin || "") === (d.scan ? d.scan.vin || "" : "")) for (k = x.scans; k > 0 && a.length < 12; k--) a.push({ where: x.info.id + "/scan-" + ("0" + k).slice(-2), label: U.when(x.info.started) + ", scan " + k }) }
        d.older = a
    }) }
    onTabChanged: if (tab === "compare") loadOlder()

    Column {
        id: top
        x: 20; width: parent.width - 40; y: 12; spacing: 12
        T { kind: "title"; text: "Diagnostics" }
        Row {
            visible: app.shownScan !== ""; spacing: 10; width: parent.width
            T { text: d.scan ? "Scan of " + U.when(d.scan.started) : "Loading"; color: app.dim; width: parent.width - 220; anchors.verticalCenter: parent.verticalCenter }
            Btn { objectName: "newest"; kind: "tonal"; label: "Show newest"; onClicked: app.shownScan = "" }
        }
        Chips { width: parent.width; value: d.tab; items: [["faults", "Codes"], ["coverage", "Coverage"], ["compare", "Compare"], ["can", "What works"]]; onChosen: d.tab = value }
    }
    Loader {
        anchors.top: top.bottom; anchors.topMargin: 12; anchors.bottom: parent.bottom; width: parent.width
        sourceComponent: d.tab === "faults" ? faults : d.tab === "coverage" ? coverage : d.tab === "compare" ? compare : can
    }

    Component {
        id: faults
        Scroll {
            ScanCard { }
            Column {
                visible: d.scan !== null; width: parent.width; spacing: 12
                Status { level: d.scan && d.scan.outcome !== "complete" ? "watch" : d.scan && d.scan.active > 0 ? "act" : d.scan && d.scan.faults > 0 ? "watch" : "good"
                         label: !d.scan ? "" : (d.scan.kind === "full" ? "Full" : d.scan.kind === "quick" ? "Quick" : "One module") + " scan, " + (d.scan.outcome === "complete" ? "complete" : d.scan.outcome === "stopped" ? "stopped early" : "connection lost") + ": " + d.scan.faults + (d.scan.faults === 1 ? " code, " : " codes, ") + d.scan.active + " active" }
                Row {
                    spacing: 10
                    Btn { objectName: "search"; kind: "outline"; icon: d.search === "" ? "search" : "close"; label: d.search === "" ? "Search" : d.search
                          onClicked: if (d.search !== "") d.search = ""; else app.keyboard.open("Search", "Code, title or module", "", "text", 30, function (t) { d.search = t; return "" }) }
                    Btn { objectName: "exportScan"; kind: "tonal"; icon: "usb"; label: "Export"; onClicked: { var p = d.where.split("/"); app.exportSession = p[0]; app.exportScan = p[1]; app.go(6) } }
                }
                Chips { width: parent.width; value: d.state_; items: [["all", "All"], ["active", "Active"], ["stored", "Stored"], ["pending", "Pending"], ["intermittent", "Intermittent"], ["permanent", "Permanent"]]; onChosen: d.state_ = value }
                Chips { width: parent.width; value: d.sort; items: [["level", "By state"], ["code", "By code"], ["module", "By module"]]; onChosen: d.sort = value }
            }
            Repeater {
                model: d.list
                Card {
                    objectName: "fault:" + modelData.c.code + ":" + modelData.m
                    press: true; gap: 6; onClicked: app.open("Fault", { c: modelData.c, m: modelData.m, name: modelData.name, session: d.where.split("/")[0], scan: d.scan })
                    Item { width: parent.width; height: Math.max(code.height, st.height)
                        T { id: code; kind: "head"; text: modelData.c.code + (modelData.c.ftb ? "-" + modelData.c.ftb : "") + "   " + modelData.m }
                        Status { id: st; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; level: modelData.l[0]; label: modelData.l[1] } }
                    T { width: parent.width; color: app.dim; text: modelData.c.title !== "" ? modelData.c.title : modelData.c.standard ? "No title in this app's list" : "Defined by the maker. This app does not know what it means." }
                }
            }
            Notice { visible: d.scan !== null && d.list.length === 0; icon: "check_circle"; title: d.search !== "" || d.state_ !== "all" ? "Nothing matches" : "No codes"; text: d.search !== "" || d.state_ !== "all" ? "Other codes are hidden by the search or the filter." : "None in the modules that were read. Coverage shows which these are." }
            Notice { visible: d.scan === null; icon: "fact_check"; title: "Not scanned yet"; text: app.on ? "Start a scan to read the fault codes." : "Connect to the vehicle first, or open an old scan from the history."; action: app.on ? "" : "Connect"; onClicked: app.open("Connect") }
        }
    }
    Component {
        id: coverage
        Scroll {
            Notice { visible: d.scan === null; icon: "developer_board"; title: "Not scanned yet"; text: "After a scan this page shows what was read, and what was not." }
            T { visible: d.scan !== null; width: parent.width; color: app.dim; text: "Codes can only be found in modules that answered. \u201cNo answer\u201d can mean not fitted, asleep or not working." }
            Card {
                visible: d.scan !== null && d.scan.monitors !== undefined && d.scan.monitors.length > 0
                T { kind: "head"; text: "Self-tests of the engine module" }
                Repeater { model: d.scan && d.scan.monitors ? d.scan.monitors : []
                    Item { width: parent.width; height: 44; T { text: modelData.name; width: parent.width * 0.6; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                           Status { anchors.right: parent.right; level: modelData.complete ? "good" : "info"; label: modelData.complete ? "Finished" : "Not finished" } } }
                T { kind: "small"; width: parent.width; text: "Not finished is normal after codes were cleared or the battery was off." }
            }
            Card {
                visible: d.scan !== null
                Repeater { model: d.scan ? d.scan.modules : []
                    Item {
                        width: parent.width; height: r.height + 20
                        property bool ok: modelData.read && modelData.read.stored
                        Column { id: r; y: 10; width: parent.width - 60
                            T { text: modelData.code + "   " + modelData.name; width: parent.width }
                            T { kind: "small"; width: parent.width; text: ok ? (modelData.dtcs.length === 0 ? "Read, no codes" : "Read, " + modelData.dtcs.length + (modelData.dtcs.length === 1 ? " code" : " codes")) : modelData.stateText } }
                        Ic { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; name: ok ? "check_circle" : "help_outline"; state_: true }
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
                    } }
            }
        }
    }
    Component {
        id: compare
        Scroll {
            T { width: parent.width; color: app.dim; text: d.scan ? "Compare the scan of " + U.when(d.scan.started) + " with an earlier one of the same vehicle, for example from before a repair." : "There is no scan to compare yet." }
            Repeater { model: d.before === null && d.scan ? d.older : []
                Btn { objectName: "older"; visible: modelData.where !== d.where; kind: "outline"; icon: "history"; label: modelData.label; onClicked: d.load(modelData.where, function (o) { d.before = o }) } }
            T { visible: d.scan !== null && d.before === null && d.older.length < 2; width: parent.width; text: "No other scan of this vehicle has been kept." }
            Btn { visible: d.before !== null; kind: "tonal"; icon: "refresh"; label: "Choose another"; onClicked: d.before = null }
            Repeater { model: d.before ? d.difference() : []
                Card { gap: 4
                    Status { level: modelData.what === "New" ? "act" : modelData.what === "Still there" ? "watch" : modelData.what === "No longer there" ? "good" : "none"; label: modelData.what }
                    T { kind: "head"; text: modelData.c.code + (modelData.c.ftb ? "-" + modelData.c.ftb : "") + "   " + modelData.m }
                    T { width: parent.width; color: app.dim; text: modelData.c.title || "No title known" } } }
            T { visible: d.before !== null; kind: "small"; width: parent.width; text: "Not comparable: the module was read in only one of the two scans. No longer there can also mean that the codes were cleared." }
        }
    }
    Component {
        id: can
        Scroll {
            T { width: parent.width; color: app.dim; text: app.on ? "What this vehicle offers to this app, and what it does not." : "Connect to a vehicle to see what it offers. What is not possible at all is listed below." }
            Card {
                visible: app.on
                Repeater { model: app.meta
                    Item { width: parent.width; height: 48
                        T { text: modelData.name; width: parent.width - 220; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                        Status { anchors.right: parent.right; level: modelData.offered === 1 && modelData.q !== "unsupported" ? "good" : "none"; label: modelData.offered === 0 || modelData.q === "unsupported" ? "Not offered" : modelData.offered === 1 ? "Offered" : "Not known" } } }
            }
            T { kind: "head"; text: "Not possible in this app"; width: parent.width }
            Card {
                Repeater {
                    model: [["Injector corrections and cylinder balance", "Volvo's identifiers for them are not public."], ["Soot and ash mass", "Not public either. What is shown instead is how near the next regeneration is."],
                            ["Gearbox slip", "Gear, requested gear and oil temperature may be offered. A slip value is not known, and a difference in gear is not slip."],
                            ["Battery health", "The state of charge may be offered. A reliable figure for ageing is not known."], ["Oil ageing", "Only the distance to service may be offered."],
                            ["Current drawn while the vehicle sleeps", "Two public sources disagree about the scale of the value, and asking for it would keep the vehicle awake."],
                            ["Load and error counters of the networks", "They cannot be read through the diagnostic socket or from this unit."],
                            ["Clearing codes, resets, tests of parts", "Left out on purpose: this app only reads."]]
                    Column { width: parent.width; spacing: 2
                        T { text: modelData[0]; width: parent.width }
                        T { kind: "small"; text: modelData[1]; width: parent.width } }
                }
            }
        }
    }
}
