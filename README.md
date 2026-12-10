# 🎹 SomcoKeyboard

**English** | [简体中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![Built with Qt](https://img.shields.io/badge/Built%20with-Qt-41CD52?logo=qt)](https://qt.io)

![SomcoKeyboard](./assets/SomcoKeyboard.png)

**A versatile, QML-based virtual keyboard for embedded applications**

---

## Overview

SomcoKeyboard is a lightweight, production-ready on-screen virtual keyboard designed for embedded systems. Whether you're building touch interfaces for medical devices, industrial systems, or consumer products, SomcoKeyboard delivers a smooth typing experience with built-in theming, a dedicated English layout, and seamless Qt integration.

✨ **Zero configuration needed** — just integrate and go. Comprehensive customization available for advanced use cases.

---

## ✨ Features

| Feature | Details |
|---------|---------|
| 🎨 **Built-in Themes** | Ready-to-use light and dark themes — no setup required |
| 🖌️ **Customizable Appearance** | Easily define and switch custom themes for your brand |
| 🇬🇧 **English Layout** | Dedicated English QWERTY layout with long-press accented characters |
| 🀄 **Chinese Pinyin Input** | Built-in librime 1.5.3, EN↔ZH toggle, marked preedit and an inline candidate strip with paging |
| ⚡ **Embedded-Friendly** | Optimized for performance and minimal resource usage |
| 🔗 **Qt Integration** | Simple, seamless integration into Qt Quick projects |
| 📜 **Open Source** | MIT licensed — free to use, modify, and extend |

---

## 🚀 Quick Start

### Installation

Chinese input depends on the vendored librime 1.5.3 tree (`librime/`), which is
**not** committed because of its size (~80 MB). Build it once per clone from the
repository root before configuring CMake or qmake:

```bash
# Debian/Ubuntu build dependencies
sudo apt-get install -y libboost-all-dev libglog-dev libleveldb-dev \
    libmarisa-dev libopencc-dev libyaml-cpp-dev

./scripts/fetch_rime.sh
```

CMake fails fast with the same instruction when `librime/` is missing. When the
keyboard is used as a submodule, run the script inside the submodule directory.

1. **Add as a Git submodule:**
   ```bash
   git submodule add git@github.com:somcosoftware/somcokeyboard.git 3rdParty/SomcoKeyboard
   ```

2. **Include in your CMake:**
   ```cmake
   add_subdirectory(3rdParty/SomcoKeyboard)
   ```

3. **Set the input method in `main.cpp`:**
   ```cpp
   int main(int argc, char** argv) {
       qputenv("QT_IM_MODULE", QByteArray("somcokeyboard"));
       // ...
   }
   ```

4. **Use in QML:**
   ```qml
   import QtQuick.SomcoKeyboard 1.0

   ApplicationWindow {
       InputPanel {
           id: inputPanel
           z: 99
           y: Qt.inputMethod.visible ? (parent.height - height) : parent.height
           width: parent.width

            Behavior on y {
                NumberAnimation {
                    duration: 300
                    easing.type: Easing.InOutQuad
                }
            }
       }
   }
   ```

---

## 🎨 Themes

### Built-in Themes

SomcoKeyboard comes with two pre-configured themes:
- **`defaultLight`** — Light theme (default)
![Default Light Theme](./assets/light_en_layout.png)
- **`defaultDark`** — Dark theme
![Default Dark Theme](./assets/dark_en_layout.png)

No configuration needed — just use them!

### Switch Themes

```qml
InputPanel {
    themeName: "defaultDark"
}
```

### Create Custom Themes

Override built-in themes with your own:

```qml
InputPanel {
    themeName: "myTheme"
    themes: [
        KeyboardTheme {
            themeName: "myTheme"
            backgroundColor: "#222"
            btnBackgroundColor: "#333"
            btnTextColor: "#FFF"
            // ... other properties
        }
    ]
}
```

> ⚠️ **Note:** When custom themes are provided, default themes are not added automatically.

---

## ⌨️ Keyboard Layout

The main layout is English QWERTY ([`EnLayout.qml`](src/qml/EnLayout.qml)), with
long-press accented alternatives (e.g. `e` → `êëèé`). The globe key
([`LanguageKey.qml`](src/qml/LanguageKey.qml)) toggles between English and
Chinese pinyin.

In Chinese mode, letters compose through librime's `luna_pinyin` schema.
Candidates are Simplified Chinese: the engine enables the schema's `zh_simp`
simplifier after creating the session. While a composition is active, an inline
candidate strip appears at the top of the keyboard and the keyboard grows to
make room; the `‹` / `›` buttons page through the candidate list, and tapping a
candidate commits it.

The plugin expects `librime.so.1` and `rime-data/` next to itself, which the build
and install rules arrange. To point it at a different rime-data directory, set
`SOMCO_RIME_DATA_DIR`.

---

## ⚙️ Configuration

Customize keyboard behavior with simple QML properties:

```qml
InputPanel {
    themeName: "defaultLight"
    spacing: 16
    margins: 16
    autoCapitalize: true
}
```

---

## 🤝 Contributing

We love contributions! Here's how to get started:

1. **Fork** the repository
2. **Create** a feature branch: `git checkout -b feature/YourFeature`
3. **Commit** your changes: `git commit -m 'Add some feature'`
4. **Push** to the branch: `git push origin feature/YourFeature`
5. **Open** a Pull Request

Please follow standard Qt coding conventions.

### Ways to Contribute
- 🐛 Fix bugs
- 🌐 Extend the keyboard layout
- 📚 Improve documentation
- 🎨 Enhance UI/UX
- 💡 Suggest features

## About Somco Software (previously Scythe Studio)
[Somco Software (previously Scythe Studio)](https://somcosoftware.com/en/) is an embedded and cross-platform software development company with a strong focus on Qt and C++, delivering reliable, high-quality solutions for regulated industries, with particular expertise in medical devices. We are an ISO 9001 and ISO 13485 certified software house, specializing in GUI development, Linux-based systems, and advanced connectivity solutions. Somco Software is an official Qt Service Partner and a trusted partner of leading hardware manufacturers.

<table align="center" style="margin: 0 auto; border: none;">
    <tr style="border: none;">
        <td style="border: none;">
            <a href="https://somcosoftware.com/">
                <img src="./assets/Qt-service-partner-badge.png" alt="Qt Service Partner">
            </a>
        </td>
        <td style="border: none;">
            <a href="https://clutch.co/profile/somco-software">
                <img height="150" width="150" src="https://github.com/user-attachments/assets/023e102e-84c1-4e7e-b9de-cae476e681e7" alt="Clutch Profile">
            </a>
        </td>
        <td style="border: none;">
            <a href="https://somcosoftware.com/en/iso">
                <img src="./assets/iso 13485.png" alt="ISO 13485">
            </a>
        </td>
        <td style="border: none;">
            <a href="https://somcosoftware.com/en/iso">
                <img src="./assets/iso 9001.png" alt="ISO 9001">
            </a>
        </td>
    </tr>
</table>

We support projects from design to delivery, offering UX/UI design, custom Yocto Linux images, and development in Qt as well as LVGL and TouchGFX. We also help with software modernization, training, and technical consulting. With a practical, developer-focused approach, we build efficient, reliable solutions that fit real project needs.

## Professional Support
Need help with anything? We’ve got you covered. Our professional support services are here to assist you with. For more details about support options and pricing, just drop us a line at https://somcosoftware.com/en/contact.

## Follow Us
Stay updated on the latest in Qt and QML development:
- 🌐 [Somco Software Website](https://somcosoftware.com/en/)
- ✍️ [Somco Software Blog](https://somcosoftware.com/en/blog)
- 👔 [Somco Software LinkedIn](https://www.linkedin.com/company/somcosoftware)
- 🎥 [Somco Software YouTube](https://www.youtube.com/channel/UCf4OHosddUYcfmLuGU9e-SQ/featured)

## Authors
- **Uwe Kindler** - Initial work - [githubuser0xFFFF](https://github.com/githubuser0xFFFF)
- **Andrea Ricchi** - CuteKeyboard inspiration - [AndreaRicchi](https://github.com/AndreaRicchi) (from [amarula/cutekeyboard](https://github.com/amarula/cutekeyboard))
- **Oleksandr Movchan** - Somco Software contributions - [SomcoSoftware](https://github.com/somcosoftware)
