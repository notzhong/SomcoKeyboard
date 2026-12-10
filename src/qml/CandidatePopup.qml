import QtQuick 2.0
import QtQuick.Layouts 1.15
import SomcoKeyboard 1.0

// Pinyin candidate popup: floats above the keyboard while the rime engine
// holds an active composition. Each row shows the select key + candidate
// text; clicking a row commits that candidate via
// InputEngine.commitCandidate().
//
// The candidate model is a ListModel re-synced from the C++ signals emitted
// by refreshSnapshot(). Using the C++ signal path (instead of a QML binding
// to InputEngine.candidates, whose changed-signal behavior differs between
// Qt 5 and Qt 6) keeps the popup in sync on both toolkits, in the same style
// as AlternativeKeysPopup.qml.
Item {
    id: root

    required property var inputPanel
    required property var keyboardRect

    readonly property int rowHeight: 44
    readonly property int rowSpacing: 2
    readonly property int innerMargin: root.inputPanel.spacing
    readonly property int topGap: 12

    readonly property int numCandidates: InputEngine.numCandidates

    width: 260
    height: numCandidates > 0
        ? rowHeight * numCandidates
          + rowSpacing * (numCandidates - 1)
          + innerMargin * 2
        : 0

    // Centered over the keyboard, `topGap` above its top edge, with x clamped
    // to the keyboard width. Bound (not a relocate() call) so the popup stays
    // glued to the keyboard on both Qt 5 and Qt 6.
    readonly property real desiredX: keyboardRect.x + (keyboardRect.width - width) / 2
    x: Math.max(0, Math.min(desiredX, keyboardRect.x + keyboardRect.width - width))
    y: keyboardRect.y - height - topGap

    visible: false

    ListModel {
        id: candidateModel
    }

    Connections {
        target: InputEngine
        function onHasCompositionChanged() { refresh() }
        function onCandidatesChanged() { refresh() }
        function onNumCandidatesChanged() { refresh() }
        function onPageSizeChanged() { refresh() }
    }

    function refresh() {
        const cands = InputEngine.candidates
        candidateModel.clear()
        for (var i = 0; i < cands.length; ++i) {
            const cand = cands[i]
            candidateModel.append({ "text": (cand && cand.text) ? cand.text : "" })
        }
        visible = InputEngine.hasComposition && InputEngine.numCandidates > 0
    }

    Component.onCompleted: refresh()

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: ThemeManager.currentTheme.backgroundColor
    }

    ColumnLayout {
        anchors {
            fill: parent
            margins: innerMargin
        }
        spacing: root.rowSpacing

        Repeater {
            model: candidateModel

            Rectangle {
                id: candidateItem
                Layout.fillWidth: true
                Layout.preferredHeight: root.rowHeight
                radius: 8
                color: index === InputEngine.highlightedIndex
                    ? "#FFD644"
                    : "rgba(128,128,128,0.18)"

                MouseArea {
                    anchors.fill: parent
                    onClicked: InputEngine.commitCandidate(index)
                }

                RowLayout {
                    spacing: 10
                    anchors {
                        fill: parent
                    }

                    Text {
                        Layout.preferredWidth: 26
                        text: InputEngine.selectKeys.charAt(index)
                        color: ThemeManager.currentTheme.btnTextColor
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 14
                    }

                    Text {
                        Layout.fillWidth: true
                        text: model.text
                        color: ThemeManager.currentTheme.btnTextColor
                        horizontalAlignment: Text.AlignLeft
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 16
                    }
                }
            }
        }
    }
}
