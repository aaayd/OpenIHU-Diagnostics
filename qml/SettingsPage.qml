import QtQuick 2.0

Scroll {
    id: p
    T { kind: "title"; text: "Settings"; height: 64; verticalAlignment: Text.AlignVCenter }
    Repeater {
        model: [
            ["Display", [["theme", "Theme", "", [["dark", "Dark"], ["light", "Light"], ["auto", "By time of day"]]], ["textScale", "Text size", "", [["90", "Small"], ["100", "Normal"], ["115", "Large"], ["130", "Largest"]]]]],
            ["Units", [["temp", "Temperature", "", [["C", "\u00b0C"], ["F", "\u00b0F"]]], ["pressure", "Pressure", "", [["bar", "bar"], ["kPa", "kPa"], ["psi", "psi"]]], ["distance", "Distance", "Exports always use metric units.", [["km", "km"], ["mi", "miles"]]]]],
            ["Reading", [["rate", "How often", "Slower is easier on the connection. In the background and while driving it is five times a second at most.", [["0", "Slow"], ["1", "Normal"], ["2", "Fast"]]],
                         ["modulesMoving", "Ask modules while driving", "Volvo's own values need questions to single modules. Off is the careful choice.", [["0", "Off"], ["1", "On"]]],
                         ["idleMinutes", "Disconnect with the engine off after", "So that the vehicle can go to sleep. Take the adapter out if the car stands for days.", [["2", "2 min"], ["5", "5 min"], ["15", "15 min"], ["30", "30 min"]]]]],
            ["Black box", [["boxBefore", "Keep before a fault", "", [["30", "30 s"], ["60", "1 min"], ["120", "2 min"], ["180", "3 min"]]], ["boxAfter", "Keep after it", "", [["15", "15 s"], ["30", "30 s"], ["60", "1 min"], ["120", "2 min"]]],
                           ["boxVolts", "Also when the voltage falls below", "With the engine running.", [["0", "Off"], ["11", "11 V"], ["11.5", "11.5 V"], ["12", "12 V"]]]]],
            ["Storage", [["maxMb", "Space for sessions", "", [["50", "50 MB"], ["200", "200 MB"], ["500", "500 MB"], ["1000", "1000 MB"]]], ["keepDays", "Delete old sessions", "", [["0", "Never"], ["90", "After 90 days"], ["365", "After a year"]]]]]
        ]
        Card {
            gap: 14
            T { kind: "head"; text: modelData[0] }
            Repeater {
                model: modelData[1]
                Column {
                    width: parent.width; spacing: 8
                    property var it: modelData
                    T { text: it[1]; width: parent.width }
                    T { visible: it[2] !== ""; kind: "small"; text: it[2]; width: parent.width }
                    Chips { objectName: "set:" + it[0]; width: parent.width; items: it[3]; value: app.s ? "" + (typeof app.set[it[0]] === "number" ? +app.set[it[0]] : app.set[it[0]]) : ""; onChosen: app.setting(it[0], value) }
                }
            }
        }
    }
    Card {
        T { kind: "head"; text: "Connection" }
        T { width: parent.width; color: app.dim; text: app.s ? (app.on ? app.s.linkText : "Not connected") : "" }
        Btn { label: "Open"; kind: "tonal"; icon: "link"; onClicked: app.open("Connect") }
    }
    Card {
        T { kind: "head"; text: "About" }
        T { width: parent.width; text: "OpenIHU Diagnostics " + (app.s ? app.s.version : "") }
        T { width: parent.width; color: app.dim; text: "It only reads: a fixed list in the program decides what may be sent to the vehicle, and nothing on it writes, clears or tests anything. It works without internet, sends nothing anywhere and has no account. Everything stays on this unit until you export it." }
        T { width: parent.width; color: app.dim; text: "Not made or approved by Volvo. Tested with simulated vehicles only." }
        T { width: parent.width; color: app.dim; text: "If you use an OBD adapter: Volvo warns that devices in that socket can cause warnings and fault codes. Take it out when you are done." }
        T { kind: "small"; width: parent.width; text: "Vehicle signal definitions from the OBDb (https://github.com/OBDb), by OBDb contributors, licensed under CC BY-SA 4.0 (https://creativecommons.org/licenses/by-sa/4.0/). Titles of fault codes: OBDex, CC0. Icons: Material Icons by Google, Apache License 2.0. Head unit interface: OpenIHU SDK." }
        Row { spacing: 12
            Btn { label: "Log"; kind: "outline"; onClicked: app.open("Log") }
            Btn { label: "First notice"; kind: "outline"; onClicked: app.setting("accepted", 0) } }
    }
}
