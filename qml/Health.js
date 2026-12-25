// Health.js - what the overview says about a reading. The limits are this app's own, wide and general; they are not Volvo's,
// and the page of each reading says so. A level is one of: none, good, info, watch, act.
.pragma library

function battery(v, running) {
    if (running) {
        if (v < 11.8) return ["act", "Very low while running", "Below 11.8 V with the engine running, the alternator is probably not charging."]
        if (v < 12.4) return ["watch", "Low while running", "Between 11.8 and 12.4 V. A smart alternator does this for a while; if it stays, have charging checked."]
        if (v > 15.2) return ["act", "Too high", "Above 15.2 V can harm electronics."]
        return ["good", "Charging", "12.4 to 15.2 V with the engine running."]
    }
    if (v < 11.8) return ["act", "Nearly empty", "Below 11.8 V with the engine off."]
    if (v < 12.2) return ["watch", "Low", "Between 11.8 and 12.2 V with the engine off. Lights and fans pull it down while they are on."]
    return ["good", "Normal", "At least 12.2 V with the engine off."]
}
function coolant(t) {
    if (t >= 120) return ["act", "Too hot", "120 \u00b0C or more. Stop and let the engine cool down."]
    if (t >= 112) return ["watch", "Hot", "Between 112 and 120 \u00b0C."]
    if (t < 60) return ["info", "Warming up", "Below 60 \u00b0C the engine is still cold."]
    return ["good", "Normal", "60 to 112 \u00b0C."]
}
function oil(t) {
    if (t >= 145) return ["act", "Too hot", "145 \u00b0C or more."]
    if (t >= 130) return ["watch", "Hot", "Between 130 and 145 \u00b0C."]
    if (t < 60) return ["info", "Warming up", "Below 60 \u00b0C the oil is still cold."]
    return ["good", "Normal", "60 to 130 \u00b0C."]
}
function filter(p, running) {
    if (running) return ["info", "Burning clean now", "Keep driving until it is done if you can."]
    if (p >= 100) return ["watch", "Regeneration due", "The engine module wants to burn the filter clean. A longer drive helps."]
    if (p >= 80) return ["info", "Regeneration soon", "80 to 100 % of the way to the next regeneration."]
    return ["good", "Normal", "Below 80 % of the way to the next regeneration."]
}
function forSignal(id, v, running, regen) {
    if (id === "volts" || id === "bat_v" || id === "batt_adapter") return battery(v, running)
    if (id === "coolant") return coolant(v)
    if (id === "oil_temp") return oil(v)
    if (id === "regen_due") return filter(v, regen)
    return null
}

// a fault code's level from its status words
function code(d) {
    var s = d.status || []
    if (s.indexOf("active") >= 0) return ["act", "Active"]
    if (s.indexOf("permanent") >= 0) return ["act", "Permanent"]
    if (s.indexOf("intermittent") >= 0) return ["watch", "Comes and goes"]
    if (s.indexOf("stored") >= 0) return ["watch", "Stored"]
    if (s.indexOf("pending") >= 0) return ["info", "Pending"]
    return ["none", "No status"]
}
function moduleState(m) {
    switch (m.state) {
    case "ok": return m.dtcs > 0 ? ["watch", m.dtcs + (m.dtcs === 1 ? " code" : " codes")] : m.checked ? ["good", "No codes"] : ["info", "Answers"]
    case "busy": return ["info", "Being read"]
    case "waiting": return ["none", "Waiting"]
    case "silent": return ["none", "No answer"]
    case "unrouted": return ["none", "Not fitted"]
    case "unreached": return ["none", "Out of reach"]
    case "refused": return ["none", "Refuses"]
    case "error": return ["watch", "Error"]
    case "skipped": return ["none", "Not asked"]
    }
    return ["none", "Not checked"]
}
var ICON = { good: "check_circle", info: "info", watch: "warning", act: "report", none: "help_outline" }
