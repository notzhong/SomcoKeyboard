import QtQuick 2.0
import QtQuick.Layouts 1.15
import SomcoKeyboard 1.0

// One ‹ / › button in the candidate strip. Lives in the strip's RowLayout, so
// the Layout attached properties size it; the owner binds pagerEnabled to the
// current rime page state and handles activated().
Rectangle {
    id: root

    property string glyph
    property bool pagerEnabled: true

    signal activated()

    Layout.preferredWidth: 30
    Layout.fillHeight: true
    Layout.topMargin: 6
    Layout.bottomMargin: 6
    radius: 8
    color: ThemeManager.currentTheme.btnSpecialBackgroundColor
    opacity: root.pagerEnabled ? 1.0 : 0.45

    Text {
        anchors.centerIn: parent
        text: root.glyph
        color: ThemeManager.currentTheme.btnTextColor
        font.pixelSize: 22
        anchors.verticalCenterOffset: -1
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.pagerEnabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.activated()
    }
}
