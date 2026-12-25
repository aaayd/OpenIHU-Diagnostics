// shown once, before anything else
import QtQuick 2.0

Rectangle {
    color: app.back_
    MouseArea { anchors.fill: parent }
    Scroll {
        anchors.fill: parent; spacing: 18
        Item { width: 1; height: 20 }
        T { kind: "title"; text: "OpenIHU Diagnostics"; width: parent.width }
        T { text: "This beta reads what the vehicle's modules report: fault codes, live values and part numbers. It cannot clear codes or change anything in the vehicle."; width: parent.width }
        Card {
            T { kind: "head"; text: "Before you start"; width: parent.width }
            T { width: parent.width; text: "The head unit cannot see the vehicle's networks by itself. You need a Wi-Fi OBD adapter with an ELM327 chip in the socket under the dashboard, and the unit has to be in the adapter's Wi-Fi." }
            T { width: parent.width; text: "Volvo warns that devices in the OBD socket can cause warnings and fault codes, for example about stability control. Take the adapter out when you are done, and if a warning appears while it is in." }
            T { width: parent.width; text: "It has been tested with simulated vehicles only, not yet in a car." }
            T { width: parent.width; text: "Use it while parked. It locks when the vehicle moves. If the vehicle does not report its speed the app cannot know, so do not use it while driving." }
            T { width: parent.width; text: "It is not made or approved by Volvo. It shows where to look, and does not replace a workshop." }
        }
        Btn { objectName: "accept"; label: "I understand"; onClicked: app.setting("accepted", 1) }
    }
}
