QT += qml quick quick-private gui-private

CONFIG += plugin

TARGET = somcokeyboard

CONFIG(debug, debug|release) {
    TARGET = $$TARGET"d"
}

TEMPLATE = lib

LIBRIME_DIR = $$PWD/../librime
INCLUDEPATH += $$LIBRIME_DIR/include
LIBS += -L$$LIBRIME_DIR/lib -lrime
unix:!macx: LIBS += -ldl
QMAKE_LFLAGS += -Wl,-rpath,\'\$$ORIGIN\'

SOURCES += \
    EnterKeyAction.cpp \
    EnterKeyActionAttachedType.cpp \
    VirtualKeyboardInputContextPlugin.cpp \
    VirtualKeyboardInputContext.cpp \
    DeclarativeInputEngine.cpp \
    RimeEngine.cpp \
    ThemeManager.cpp \
    KeyboardTheme.cpp

HEADERS += \
    EnterKeyAction.hpp \
    EnterKeyActionAttachedType.hpp \
    VirtualKeyboardInputContextPlugin.h \
    VirtualKeyboardInputContext.h \
    DeclarativeInputEngine.h \
    RimeEngine.h \
    ThemeManager.h \
    KeyboardTheme.h

RESOURCES += \
    icons/icons.qrc

QML_FILES += \
    qml/qmldir \
    qml/*.qml

OTHER_FILES += $$QML_FILES

!defined(INSTALL_PREFIX, var):INSTALL_PREFIX = $$[QT_INSTALL_PREFIX]

INSTALL_QML = $$INSTALL_PREFIX/$$relative_path($$[QT_INSTALL_QML], $$[QT_INSTALL_PREFIX])
INSTALL_PLUGINS = $$INSTALL_PREFIX/$$relative_path($$[QT_INSTALL_PLUGINS], $$[QT_INSTALL_PREFIX])
PLUGIN_INSTALL_DIR = $$INSTALL_PLUGINS/platforminputcontexts

deployment.files = $$QML_FILES
deployment.path = $$INSTALL_QML/QtQuick/SomcoKeyboard
target.path = $$PLUGIN_INSTALL_DIR

# Vendored librime + rime-data live next to the plugin, matching the $ORIGIN
# RPATH above. Keep this list in sync with the CMake install rules.
rime_libs.files = \
    $$LIBRIME_DIR/lib/librime.so.1.5.3 \
    $$LIBRIME_DIR/lib/librime.so.1 \
    $$LIBRIME_DIR/lib/librime.so
rime_libs.path = $$PLUGIN_INSTALL_DIR
rime_data.files = $$LIBRIME_DIR/share/rime-data
rime_data.path = $$PLUGIN_INSTALL_DIR

INSTALLS += \
    target \
    deployment \
    rime_libs \
    rime_data
