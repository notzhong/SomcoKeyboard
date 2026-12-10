import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import SomcoKeyboard 1.0

// Passive smoke-test document.
//
// A QML Timer does not fire reliably in this offscreen/QQuick setup (it
// fires exactly once then stops), so the key sequence is driven from C++
// instead. This document only exposes the two objects the C++ driver needs
// and lets the QPA input context show the keyboard on focus.
ApplicationWindow {
    id: window
    objectName: "smokeRoot"
    visible: true
    width: 420
    height: 260
    title: "Smoke"

    // Expose the objects the C++ driver grabs and drives.
    property var tf: textField
    property var engine: InputEngine

    TextField {
        id: textField
        objectName: "smokeTextField"
        text: ""
        anchors.fill: parent
        anchors.margins: 10
        font.pixelSize: 18
    }
}
