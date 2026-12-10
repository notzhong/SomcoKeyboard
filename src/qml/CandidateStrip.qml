import QtQuick 2.0
import QtQuick.Layouts 1.15
import SomcoKeyboard 1.0

// Inline pinyin candidate strip (variant A of the placement prototype).
//
// The strip lives inside the keyboard panel, directly above the key rows.
// While a composition is active it grows the keyboard by its own height +
// gap (see InputPanel.qml), so the key rows keep their size. Candidates
// come from the current rime page; the ‹ › buttons page through the menu
// via InputEngine.pageCandidates().
//
// The model is a ListModel re-synced from the C++ signals (instead of a
// binding to InputEngine.candidates) so Qt 5 and Qt 6 behave identically.
Item {
    id: root

    implicitHeight: 44

    // Show the pager only when there is more than one page. Rime does not
    // expose the total page count, so the label is just the 1-based page
    // number; the arrow enabled states come from pageNumber/isLastPage.
    readonly property bool multiPage: InputEngine.pageNumber > 0 || !InputEngine.isLastPage

    ListModel {
        id: candidateModel
    }

    Connections {
        target: InputEngine

        function onHasCompositionChanged() { refresh() }
        function onCandidatesChanged() { refresh() }
        function onNumCandidatesChanged() { refresh() }
        function onPageSizeChanged() { refresh() }
        function onPageNumberChanged() { refresh() }
    }

    function refresh() {
        const cands = InputEngine.candidates
        candidateModel.clear()
        for (var i = 0; i < cands.length; ++i) {
            const cand = cands[i]
            candidateModel.append({ "text": (cand && cand.text) ? cand.text : "" })
        }
    }

    Component.onCompleted: refresh()

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: ThemeManager.currentTheme.btnBackgroundColor
        border.width: 1
        border.color: ThemeManager.currentTheme.btnSpecialBackgroundColor
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        spacing: 2

        Repeater {
            model: candidateModel

            delegate: Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(56, label.implicitWidth + 26)
                radius: 8
                color: index === InputEngine.highlightedIndex ? "#FFD644" : "transparent"

                Text {
                    id: label
                    anchors.centerIn: parent
                    text: model.text
                    color: index === InputEngine.highlightedIndex
                        ? "#16232E"
                        : ThemeManager.currentTheme.btnTextColor
                    font.pixelSize: 20
                    font.family: ThemeManager.currentTheme.btnTextFontFamily
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: InputEngine.commitCandidate(index)
                }
            }
        }

        Item { Layout.fillWidth: true }

        Rectangle {
            Layout.preferredWidth: 30
            Layout.fillHeight: true
            Layout.topMargin: 6
            Layout.bottomMargin: 6
            radius: 8
            visible: root.multiPage
            color: ThemeManager.currentTheme.btnSpecialBackgroundColor
            opacity: InputEngine.pageNumber > 0 ? 1.0 : 0.45

            Text {
                anchors.centerIn: parent
                text: "‹"
                color: ThemeManager.currentTheme.btnTextColor
                font.pixelSize: 22
                anchors.verticalCenterOffset: -1
            }
            MouseArea {
                anchors.fill: parent
                enabled: InputEngine.pageNumber > 0
                cursorShape: Qt.PointingHandCursor
                onClicked: InputEngine.pageCandidates(-1)
            }
        }

        Text {
            visible: root.multiPage
            text: InputEngine.pageNumber + 1
            color: ThemeManager.currentTheme.btnTextColor
            opacity: 0.7
            font.pixelSize: 12
            Layout.alignment: Qt.AlignVCenter
            Layout.leftMargin: 4
            Layout.rightMargin: 4
        }

        Rectangle {
            Layout.preferredWidth: 30
            Layout.fillHeight: true
            Layout.topMargin: 6
            Layout.bottomMargin: 6
            radius: 8
            visible: root.multiPage
            color: ThemeManager.currentTheme.btnSpecialBackgroundColor
            opacity: InputEngine.isLastPage ? 0.45 : 1.0

            Text {
                anchors.centerIn: parent
                text: "›"
                color: ThemeManager.currentTheme.btnTextColor
                font.pixelSize: 22
                anchors.verticalCenterOffset: -1
            }
            MouseArea {
                anchors.fill: parent
                enabled: !InputEngine.isLastPage
                cursorShape: Qt.PointingHandCursor
                onClicked: InputEngine.pageCandidates(1)
            }
        }
    }
}
