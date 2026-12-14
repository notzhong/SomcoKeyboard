import QtQuick 2.15
import SomcoKeyboard 1.0

// Passive probe document for the widget-based e2e (widget_e2e.cpp).
//
// Exposes the shared QML singletons (InputEngine / InputContext) for the C++
// driver to grab. The composing field is a QWidget QLineEdit created by the
// C++ driver — x-project's real field type (src/ui/loginframe). That is the
// seam the QQuickItem-only smoketest cannot reach: setFocusObject()
// early-returns for non-QQuickItems, so the plugin's discard guard (keyed on
// d->FocusItem) never fires for a composing QLineEdit.
//
// Deliberately a plain Item (no window, no InputPanel): the singletons are
// the only thing the driver needs, and a plain Item avoids QtQuick.Window
// dependency in offscreen mode.
Item {
    id: root
    objectName: "widgetE2eProbe"

    property var engine: InputEngine
    property var ctx:    InputContext
}
