// a kept value in the units that are set
import QtQuick 2.0
import "Units.js" as U

QtObject {
    function show(m) {
        var n = parseFloat(m.value)
        if (isNaN(n) || m.unit === "") return m.value + (m.unit ? " " + m.unit : "")
        var d = m.value.indexOf("."), r = U.show(m.id, m.unit, n, d < 0 ? 0 : m.value.length - d - 1, app.set)
        return r.text + " " + r.unit
    }
}
