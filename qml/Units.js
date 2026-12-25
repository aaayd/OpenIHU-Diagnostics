// Units.js - from the unit a value is kept in (metric) to the one that is set. Used for what is shown, never for what is kept or exported.
.pragma library

function convert(id, unit, v, s) {
    if (unit === "\u00b0C" && s.temp === "F") return { v: v * 1.8 + 32, unit: "\u00b0F", dec: 0 }
    if (unit === "kPa") {
        if (s.pressure === "psi") return { v: v * 0.1450377, unit: "psi", dec: id.indexOf("dpf") === 0 ? 2 : /^rail/.test(id) ? 0 : 1 }
        if (s.pressure === "bar" && id.indexOf("dpf") === 0) return { v: v * 10, unit: "mbar", dec: 0 }
        if (s.pressure === "bar") return { v: v / 100, unit: "bar", dec: /^rail/.test(id) ? 0 : 2 }
    }
    if (unit === "km" && s.distance === "mi") return { v: v * 0.6213712, unit: "mi", dec: 0 }
    if (unit === "km/h" && s.distance === "mi") return { v: v * 0.6213712, unit: "mph", dec: 0 }
    return { v: v, unit: unit, dec: -1 }
}

function group(t) {                              // 84210 -> 84 210
    var m = /^(-?)(\d+)(.*)$/.exec(t)
    if (!m || m[2].length < 5) return t
    return m[1] + m[2].replace(/(\d)(?=(\d{3})+$)/g, "$1\u2009") + m[3]
}

function show(id, unit, v, dec, s) {
    var c = convert(id, unit, v, s), t = c.v.toFixed(c.dec >= 0 ? c.dec : dec)
    if (/^-0(\.0*)?$/.test(t)) t = t.slice(1)
    return { text: group(t), unit: c.unit }
}

function when(iso, clock) {                      // "2026-12-25T02:56:01Z" -> "25 Dec 2026, 02:56", by the unit's own clock
    var d = new Date(iso)
    if (!iso || isNaN(d.getTime())) return "time unknown"
    var M = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
    function two(n) { return n < 10 ? "0" + n : "" + n }
    return d.getDate() + " " + M[d.getMonth()] + " " + d.getFullYear() + ", " + two(d.getHours()) + ":" + two(d.getMinutes())
}

function span(s) {
    if (s < 60) return s + " s"
    if (s < 3600) return Math.floor(s / 60) + " min" + (s % 60 && s < 600 ? " " + s % 60 + " s" : "")
    if (s < 172800) return Math.floor(s / 3600) + " h " + Math.floor(s % 3600 / 60) + " min"
    return Math.floor(s / 86400) + " days"
}

function size(kb) { return kb < 1000 ? Math.round(kb) + " kB" : (kb / 1024).toFixed(kb < 10240 ? 1 : 0) + " MB" }
