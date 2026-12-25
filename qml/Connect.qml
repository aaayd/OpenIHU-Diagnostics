import QtQuick 2.0

Item {
    id: c
    property var args: ({})
    property string kind: args.sim ? "sim" : app.set.link === 2 ? "doip" : "elm"
    property string ip: app.set.ip || ""
    property string port: app.set.port ? "" + app.set.port : "35000"
    property string story: "0"
    property var found: null
    function choose(k) {
        if (k === "doip" && kind !== "doip") { port = "13400"; if (/^(192\.168\.0\.10)$/.test(ip)) ip = "198.18.32.1" }
        if (k === "elm" && kind === "doip") { port = "35000"; if (ip === "198.18.32.1") ip = "192.168.0.10" }
        kind = k
    }
    function connect() { app.post("connect", { kind: kind, ip: kind === "sim" ? "" : ip, port: kind === "sim" ? story : port }, function (ok) { if (ok) app.go(0) }) }
    Timer { running: c.kind === "doip" && c.visible; interval: 700; repeat: true; onTriggered: app.get("found", function (f) { if (f && f.gateways) c.found = f }) }

    Header { id: head; title: "Connection"; sub: app.on ? app.s.linkText : "" }
    Scroll {
        anchors.top: head.bottom; width: parent.width; anchors.bottom: parent.bottom
        Card {
            visible: app.on
            Status { level: "good"; label: "Connected: " + (app.s ? app.s.linkName : "") }
            KeyValue { name: "Adapter"; value: app.s ? app.s.linkText : "" }
            KeyValue { visible: !app.sim; name: "Address"; value: app.s ? app.s.address : "" }
            KeyValue { name: "VIN"; value: app.s && app.s.vin !== "" ? app.s.vin : "Not read" }
            KeyValue { name: "Answer time"; value: app.s ? app.s.rtt + " ms" : "" }
            KeyValue { name: "Requests"; value: app.s ? app.s.requests + ", " + app.s.failed + " without an answer" : "" }
            Btn { objectName: "disconnect"; label: "Disconnect"; kind: "outline"; icon: "link_off"; onClicked: app.post("disconnect") }
        }
        Chips { items: [["elm", "Wi-Fi OBD adapter"], ["doip", "Diagnostics over IP"], ["sim", "Simulation"]]; width: parent.width; value: c.kind; onChosen: c.choose(value) }
        Card {
            visible: c.kind === "elm"
            T { width: parent.width; text: "Put an ELM327 adapter with Wi-Fi in the socket under the dashboard and switch the ignition on. Then join the adapter's Wi-Fi in the unit's own settings." }
            T { width: parent.width; color: app.dim; text: "Volvo warns that devices in this socket can cause warnings and fault codes, for example about stability control. If a warning appears, take the adapter out." }
        }
        Card {
            visible: c.kind === "doip"
            T { width: parent.width; text: "For a gateway that speaks ISO 13400 on the network this unit is in. It has not been shown that a Volvo's own gateway can be reached from here; the suggested address comes from a public description of its internal network." }
            Btn { objectName: "find"; kind: "tonal"; icon: "search"; label: c.found && c.found.looking ? "Looking" : "Look for gateways"; active: !(c.found && c.found.looking); onClicked: app.post("find", { ip: c.ip }) }
            T { visible: c.found !== null && c.found.looked && !c.found.looking && c.found.gateways.length === 0; width: parent.width; color: app.dim; text: c.found && c.found.error !== "" ? c.found.error : "None answered." }
            Repeater {
                model: c.found && !c.found.looking ? c.found.gateways : []
                Btn { kind: "outline"; icon: "hub"; label: modelData.ip + "  " + modelData.vin; onClicked: { c.ip = modelData.ip; c.port = "13400" } }
            }
        }
        Card {
            visible: c.kind === "sim"
            T { width: parent.width; text: "Made-up values to try the app with. A yellow bar stays on the screen, and everything that is kept or exported is marked as simulated." }
            Chips { items: [["0", "Parked"], ["1", "Driving"], ["2", "Parked, a fault appears"]]; width: parent.width; value: c.story; onChosen: c.story = value }
        }
        Row {
            visible: c.kind !== "sim"; spacing: 12; width: parent.width
            Btn { objectName: "ip"; kind: "outline"; icon: "edit"; label: c.ip === "" ? "Address" : c.ip; onClicked: app.keyboard.open("Address", "The address of the adapter in its Wi-Fi. Often 192.168.0.10.", c.ip, "number", 15, function (t) { if (!/^\d{1,3}(\.\d{1,3}){3}$/.test(t)) return "Four numbers with dots between them."; c.ip = t; return "" }) }
            Btn { objectName: "port"; kind: "outline"; icon: "edit"; label: "Port " + c.port; onClicked: app.keyboard.open("Port", "Often 35000.", c.port, "number", 5, function (t) { if (!/^\d+$/.test(t) || +t < 1 || +t > 65535) return "A number from 1 to 65535."; c.port = t; return "" }) }
        }
        Btn { objectName: "connect"; label: c.kind === "sim" ? "Start the simulation" : "Connect"; icon: c.kind === "sim" ? "science" : "link"; onClicked: c.connect() }
    }
}
