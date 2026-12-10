import QtQuick 2.0
import SomcoKeyboard 1.0

// EN<->ZH language toggle: click to switch between English and Chinese
// (pinyin composition via the rime engine). `functionKey: true` excludes this
// key from the character dispatch in Key.qml (its onReleased handler skips
// function keys); the toggle is wired to Button.onClicked, the same way
// ShiftKey.qml and HideKey.qml wire their actions.
// 英文/中文语言切换键：点击在英文与中文（拼音）之间切换。functionKey: true
// 使其不参与字母键派发（Key.qml 的 onReleased 跳过 function key），切换
// 动作挂接 Button 的 clicked 信号，与 ShiftKey.qml、HideKey.qml 一致。
Key {
    objectName: inputPanelRef.objectName + "Key_Language"
    weight: 112
    btnIcon: ThemeManager.currentTheme.languageIcon
    functionKey: true
    showPreview: false
    btnIconSize: Qt.size(24, 24)
    btnBackground: ThemeManager.currentTheme.btnSpecialBackgroundColor
    btnDisplayedText: InputEngine.languageMode === InputEngine.Chinese ? "中" : "EN"

    onClicked: InputEngine.switchLanguage()
}
