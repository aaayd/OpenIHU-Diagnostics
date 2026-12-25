import QtQuick 2.0
import "Units.js" as U
import "Health.js" as H

Scroll {
    id: o
    property bool on: app.on
    property var trends: null
    property var changed: { var a = [], i; if (trends) for (i = 0; i < trends.figures.length; i++) if (trends.figures[i].changed) a.push(trends.figures[i]); return a }
    function look() { app.get("trends", function (t) { if (t && t.figures) o.trends = t }) }
    onVisibleChanged: if (visible) look()
    Component.onCompleted: look()

    Item {
        width: parent.width; height: Math.max(84, who.height + 12)
        Column {
            id: who
            anchors.verticalCenter: parent.verticalCenter; width: parent.width - link.width - 12
            T { kind: "title"; text: "Overview" }
            T { kind: "small"; width: parent.width
                text: !app.s ? "Starting" : app.s.vin !== "" ? "Vehicle " + app.s.vin.slice(0, 3) + " \u2026 " + app.s.vin.slice(-6) + (app.s.odo !== null ? ", " + U.show("odo", "km", app.s.odo, 0, app.set).text + " " + app.set.distance : "") : "No vehicle identified" }
        }
        Btn { id: link; objectName: "link"; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; kind: o.on ? "tonal" : "outline"
              icon: o.on ? "link" : "link_off"; label: !app.s ? "Wait" : o.on ? "Connected" : app.s.phase === "connecting" ? "Connecting" : app.s.phase === "lost" ? "Reconnecting" : "Connect"; onClicked: app.open("Connect") }
    }

    Card {                                        // why there is nothing to see
        visible: !o.on
        Status { level: !app.s || app.s.phase === "connecting" ? "info" : app.s.message !== "" || app.s.phase === "lost" ? "watch" : "none"
                 label: !app.s ? "Waiting for the app's service" : app.s.phase === "connecting" ? "Connecting to the vehicle" : app.s.phase === "lost" ? "Connection lost, trying again" : "Not connected to a vehicle" }
        T { width: parent.width; color: app.dim
            text: !app.s ? "It starts about a minute after the unit is switched on." : app.s.message !== "" ? app.s.message : app.s.phase === "off" ? "Connect to read live values and fault codes. Nothing has to be plugged in to try it; the ignition has to be on." : "" }
        Row {
            visible: app.s !== null && app.s.phase !== "connecting" && app.s.phase !== "lost"; spacing: 12
            Btn { label: "Connect"; icon: "link"; onClicked: app.open("Connect") }
            Btn { objectName: "trySim"; label: "Try the simulation"; kind: "outline"; onClicked: app.open("Connect", { sim: true }) }
        }
        Btn { visible: app.s !== null && (app.s.phase === "connecting" || app.s.phase === "lost"); label: "Stop"; kind: "outline"; onClicked: app.post("disconnect") }
    }

    ScanCard { }

    Grid {
        columns: 2; spacing: 14; width: parent.width
        Repeater {
            model: [["volts", "Battery"], ["coolant", "Coolant"], ["regen_due", "DPF"], ["dtc", "Fault codes"], ["oil_temp", "Oil"], ["mod", "Modules"]]
            Rectangle {
                id: h
                objectName: "health:" + modelData[0]
                property string sig: modelData[0]
                property bool real_: sig !== "dtc" && sig !== "mod"
                property string use: sig === "volts" && app.by.volts && app.by.volts.offered !== 1 ? "batt_adapter" : sig
                property var v: real_ ? app.value(use) : null
                property var last: app.s ? app.s.last : { kind: "", faults: 0, active: 0 }
                property var l: real_ ? app.level(use)
                              : sig === "dtc" ? (last.kind === "" ? ["none", "Not scanned"] : last.active > 0 ? ["act", last.active + " active now"] : last.faults > 0 ? ["watch", "None active"] : ["good", "None found"])
                              : !app.s || app.s.modulesScanned === 0 ? ["none", "Not scanned"] : app.s.modulesBad > 0 ? ["info", app.s.modulesBad + " did not answer"] : ["good", "All answered"]
                width: (parent.width - 14) / 2; height: 164 + (app.k > 1.1 ? 14 : 0); radius: 20; color: app.card; border.width: app.dark ? 0 : 1; border.color: app.line
                Hold { sig: h.real_ ? h.use : "" }
                T { x: 18; y: 14; width: parent.width - 60; text: modelData[1]; color: app.dim }
                Ic { anchors.right: parent.right; anchors.rightMargin: 16; y: 16; size: 28; opacity: 0.7; name: ({ volts: "battery_charging_full", coolant: "thermostat", regen_due: "filter_alt", dtc: "fact_check", oil_temp: "opacity", mod: "developer_board" })[h.sig] }
                T { x: 18; y: 52; width: parent.width - 30; kind: "value"; wrapMode: Text.NoWrap; elide: Text.ElideRight
                    text: h.real_ ? h.v.text + (h.v.unit === "" ? "" : " " + h.v.unit) : h.sig === "dtc" ? (h.last.kind === "" ? "\u2013" : h.last.faults) : !app.s || app.s.modulesScanned === 0 ? "\u2013" : app.s.modulesOk + " of " + app.s.modulesScanned }
                Status { x: 18; anchors.bottom: parent.bottom; anchors.bottomMargin: 16; level: h.l[0]; label: h.l[1]; maxWidth: parent.width - 28 }
                MouseArea { anchors.fill: parent; onClicked: h.sig === "dtc" ? app.go(1) : h.sig === "mod" ? app.go(3) : app.open("Reading", { id: h.use }) }
            }
        }
    }
    Hold { sig: "rpm" }
    Hold { sig: "regen_on" }
    T { kind: "small"; width: parent.width; text: "DPF: how near the next regeneration is, as the engine module works it out. It follows soot, but is not the soot mass. The limits behind these states are this app's own and general, not Volvo's." }

    Repeater {
        model: o.changed
        Card {
            press: true; onClicked: app.open("Trends")
            Status { level: "watch"; label: modelData.name + " has changed" }
            T { width: parent.width; color: app.dim; text: "Usually " + modelData.usual + " " + modelData.unit + ", lately " + modelData.recent + " " + modelData.unit + ". A hint to look, not a diagnosis." }
        }
    }
    Card {
        visible: app.s !== null && app.s.blackbox.seen > 0; press: true
        onClicked: { var p = app.s.blackbox.last.split("/"); if (p.length === 2) app.open("Replay", { id: p[0], file: p[1] }); else if (app.s.session !== "") app.open("Session", { id: app.s.session }) }
        Status { level: "info"; label: "Kept by the black box" }
        T { width: parent.width; color: app.dim; text: app.s ? app.s.blackbox.text : "" }
    }
    Btn { objectName: "keep"; visible: o.on; kind: "outline"; icon: "bookmark"; label: "Keep the last minute"; onClicked: app.post("keep", { text: "Kept by hand" }, function (ok) { if (ok) app.say("Kept. The recording also takes in the next " + app.set.boxAfter + " seconds.") }) }
}
