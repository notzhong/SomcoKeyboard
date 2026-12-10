import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import QtQuick.SomcoKeyboard 1.0
import SomcoKeyboard 1.0

// Passive smoke-test document.
//
// A QML Timer does not fire reliably in this offscreen/QQuick setup (it
// fires exactly once then stops), so the key sequence is driven from C++
// instead. This document exposes the text field and engine to the C++
// driver, and hosts the real InputPanel so the candidate strip's QML
// bindings (panel height, strip visibility) are exercised too.
ApplicationWindow {
    id: window
    objectName: "smokeRoot"
    visible: true
    width: 900
    height: 720
    title: "Smoke"

    // Expose the objects the C++ driver grabs and drives.
    property var tf: textField
    property var engine: InputEngine
    property var panel: inputPanel

    TextField {
        id: textField
        objectName: "smokeTextField"
        text: ""
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: 10
        }
        height: 60
        font.pixelSize: 18
    }

    InputPanel {
        id: inputPanel
        width: parent.width
        y: Qt.inputMethod.visible ? (parent.height - height) : parent.height
        themeName: "defaultLight"
    }
}
