// an icon in the ink of the theme; state: in the colour of what it stands for; on: on a filled button
import QtQuick 2.0

Image {
    property string name: ""
    property bool state_: false
    property bool on: false
    property int size: 32
    width: size; height: size; sourceSize.width: 64; sourceSize.height: 64
    smooth: true
    source: name === "" ? "" : "icons/" + name + (state_ ? "-s" : "-") + (on === app.dark ? "d" : "l") + ".png"
}
