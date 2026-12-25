import QtQuick 2.0

Item {
    id: c
    property var args: ({})
    property string kind: args.sim ? "sim" : app.set.way === 1 ? "elm" : "doip"
    property string ip: app.set.ip || "192.168.0.10"
    property string port: app.set.port ? "" + app.set.port : "35000"
    property string story: "0"
    function connect() { app.post("connect", { kind: kind, ip: kind === "elm" ? ip : "", port: kind === "sim" ? story : kind === "elm" ? port : 0 }, function (ok) { if (ok) app.go(0) }) }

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
        Chips { items: [["doip", "Built in"], ["elm", "OBD adapter"], ["sim", "Simulation"]]; width: parent.width; value: c.kind; onChosen: c.kind = value }
        Card {
            visible: c.kind === "doip"
            T { width: parent.width; text: "Nothing to plug in. The head unit is wired to the car's connectivity module, and the app asks that for diagnostics." }
            T { width: parent.width; color: app.dim; text: app.set.worked === 1 ? "It has worked in this car. The app connects by itself when you open it." : "Whether the module answers the head unit is not known yet: nobody has published a try. Switch the ignition on first. If it does not connect, the check below finds out what this unit can reach." }
        }
        Card {
            visible: c.kind === "elm"
            T { width: parent.width; text: "Only if the built-in way does not work: put an ELM327 adapter with Wi-Fi in the socket under the dashboard, switch the ignition on, and join the adapter's Wi-Fi in the unit's own settings." }
            T { width: parent.width; color: app.dim; text: "Volvo warns that devices in this socket can cause warnings and fault codes, for example about stability control. If a warning appears, take the adapter out." }
        }
        Card {
            visible: c.kind === "sim"
            T { width: parent.width; text: "Made-up values to try the app with. A yellow bar stays on the screen, and everything that is kept or exported is marked as simulated." }
            Chips { items: [["0", "Parked"], ["1", "Driving"], ["2", "Parked, a fault appears"]]; width: parent.width; value: c.story; onChosen: c.story = value }
        }
        Row {
            visible: c.kind === "elm"; spacing: 12; width: parent.width
            Btn { objectName: "ip"; kind: "outline"; icon: "edit"; label: c.ip === "" ? "Address" : c.ip; onClicked: app.keyboard.open("Address", "The address of the adapter in its Wi-Fi. Often 192.168.0.10.", c.ip, "number", 15, function (t) { if (!/^\d{1,3}(\.\d{1,3}){3}$/.test(t)) return "Four numbers with dots between them."; c.ip = t; return "" }) }
            Btn { objectName: "port"; kind: "outline"; icon: "edit"; label: "Port " + c.port; onClicked: app.keyboard.open("Port", "Often 35000.", c.port, "number", 5, function (t) { if (!/^\d+$/.test(t) || +t < 1 || +t > 65535) return "A number from 1 to 65535."; c.port = t; return "" }) }
        }
        Btn { objectName: "connect"; label: c.kind === "sim" ? "Start the simulation" : "Connect"; icon: c.kind === "sim" ? "science" : "link"; onClicked: c.connect() }
        Btn { objectName: "check"; visible: c.kind === "doip"; kind: "outline"; icon: "search"; label: "Check what this unit can reach"; onClicked: app.open("Check") }
    }
}
