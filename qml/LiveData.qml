import QtQuick 2.0

Item {
    id: l
    property string cat: "all"
    property string search: ""
    property var presets: []
    property var favourites: (app.set.favourites || "").split(",")
    property var cats: { var a = [["all", "All"], ["star", "Favourites"], ["offered", "Offered"]], seen = {}, i, m = app.meta; for (i = 0; i < m.length; i++) if (!seen[m[i].cat]) { seen[m[i].cat] = 1; a.push([m[i].cat, m[i].cat]) } return a }
    property var list: {
        var a = [], rest = [], i, q = search.toLowerCase()
        for (i = 0; i < app.meta.length; i++) {
            var m = app.meta[i]
            if (cat === "star" ? favourites.indexOf(m.id) < 0 : cat === "offered" ? m.offered !== 1 : cat !== "all" && m.cat !== cat) continue
            if (q !== "" && (m.name + " " + m.module + " " + m.cat + " " + m.source).toLowerCase().indexOf(q) < 0) continue
            (m.offered === 1 ? a : rest).push(m)
        }
        return a.concat(rest)                     // what the vehicle has comes first
    }
    function star(id) { var a = favourites.filter(function (x) { return x !== "" && x !== id }); if (a.length === favourites.filter(function (x) { return x !== "" }).length) a.push(id); app.setting("favourites", a.join(",")) }
    function load() { if (presets.length === 0) app.get("presets", function (o) { if (o && o.presets) l.presets = o.presets }) }
    Component.onCompleted: load()
    onVisibleChanged: if (visible) load()

    ListView {
        id: v
        anchors.fill: parent; clip: true; model: l.list; boundsBehavior: Flickable.StopAtBounds; cacheBuffer: 0
        header: Column {
            x: 20; width: v.width - 40; spacing: 14
            Item { width: 1; height: 1 }
            Item { width: parent.width; height: 68
                T { kind: "title"; text: "Live data"; anchors.verticalCenter: parent.verticalCenter }
                Btn { objectName: "searchLive"; anchors.right: parent.right; kind: "outline"; icon: l.search === "" ? "search" : "close"; label: l.search === "" ? "Search" : l.search
                      onClicked: if (l.search !== "") l.search = ""; else app.keyboard.open("Search", "Name, module or group", "", "text", 30, function (t) { l.search = t; return "" }) } }
            T { kind: "head"; text: "Watch together" }
            Flow { width: parent.width; spacing: 10
                Repeater { model: l.presets; Btn { objectName: "preset:" + modelData.id; kind: "tonal"; label: modelData.name; height: 60; onClicked: app.open("Graphs", { ids: modelData.signals.split(","), name: modelData.name, preset: modelData.id }) } } }
            T { kind: "head"; text: "All values" }
            Chips { width: parent.width; items: l.cats; value: l.cat; onChosen: l.cat = value }
            Item { width: 1; height: 4 }
        }
        delegate: Item { width: v.width; height: 88
          Item {
            objectName: "sig:" + modelData.id
            x: 20; width: parent.width - 40; height: 88
            id: row_
            property var r: app.value(modelData.id)
            Hold { sig: modelData.offered === 0 ? "" : modelData.id }
            Rectangle { anchors.fill: parent; color: app.ink; opacity: t.pressed ? 0.08 : 0; radius: 12 }
            MouseArea { id: t; anchors.fill: parent; onClicked: app.open("Reading", { id: modelData.id }) }
            Item { width: 60; height: parent.height
                Ic { anchors.centerIn: parent; name: l.favourites.indexOf(modelData.id) >= 0 ? "star" : "star_border"; state_: name === "star" }
                MouseArea { objectName: "star"; anchors.fill: parent; onClicked: l.star(modelData.id) } }
            Column { x: 64; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 64 - val.width - 14
                T { text: modelData.name; width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight; opacity: modelData.offered === 0 ? 0.65 : 1 }
                T { kind: "small"; width: parent.width; wrapMode: Text.NoWrap; elide: Text.ElideRight; text: modelData.cat + (modelData.module !== "" ? ", " + modelData.module : "") } }
            Column { id: val; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                T { anchors.right: parent.right; kind: row_.r.raw !== undefined ? "head" : "small"; text: row_.r.raw !== undefined ? row_.r.text + (row_.r.unit === "" ? "" : " " + row_.r.unit) : row_.r.note; wrapMode: Text.NoWrap }
                T { anchors.right: parent.right; visible: row_.r.raw !== undefined && row_.r.note !== ""; kind: "small"; text: row_.r.note; wrapMode: Text.NoWrap } }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: app.line }
          }
        }
        footer: Column {
            x: 20; width: v.width - 40
            Notice { visible: l.list.length === 0; icon: "show_chart"; title: app.meta.length === 0 ? "Loading" : "Nothing matches"; text: app.meta.length === 0 ? "Waiting for the app's service." : l.cat === "star" ? "Tap the star next to a value to keep it here." : l.cat === "offered" && !app.on ? "Connect to a vehicle to see what it offers." : "Try another group or another word." }
            Item { width: 1; height: 30 }
        }
    }
}
