cmake_minimum_required(VERSION 3.20)
project(SomcoKeyboard_example VERSION 1.0 LANGUAGES CXX)

if(QT_VERSION_MAJOR EQUAL 6)
  qt_add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE main.cpp qml.qrc icons/icons.qrc)
else()
  # Qt 5 targeting; AUTORCC (enabled in the top-level CMakeLists.txt) compiles
  # the .qrc files that are listed as sources.
  add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE main.cpp qml.qrc icons/icons.qrc)
endif()

# --- offscreen smoke-test harness -----------------------------------------
# Drives InputEngine.virtualKeyClick() against a focused QtQuick TextField and
# prints the resulting text. Run with: QT_QPA_PLATFORM=offscreen
# (Qt5 uses plain add_executable; qt_add_executable is only defined by the
#  Qt6 modules in this toolchain, mirroring the pattern used above.)
if(QT_VERSION_MAJOR EQUAL 6)
  qt_add_executable(SomcoKeyboard_smoketest WIN32 MACOSX_BUNDLE smoketest.cpp qml.qrc icons/icons.qrc)
else()
  add_executable(SomcoKeyboard_smoketest WIN32 MACOSX_BUNDLE smoketest.cpp qml.qrc icons/icons.qrc)
endif()
target_compile_definitions(SomcoKeyboard_smoketest PRIVATE QT_DEPRECATED_WARNINGS)
# The QPA plugin (libsomcokeyboard*.so) is loaded at runtime by Qt's QPA
# loader (it scans <executable dir>/platforminputcontexts/), so it must NOT
# be linked into this binary.
target_link_libraries(SomcoKeyboard_smoketest PRIVATE
  Qt::Core
  Qt::Gui
  Qt::Quick
)

# Case 16 of the smoketest casts the QPA input context to QPlatformInputContext.
# That header lives (on this Qt layout) in the per-module private/qpa tree
#   <qt-prefix>/include/QtGui/<qt-version>/QtGui/qpa/qplatforminputcontext.h
# which the plugin in src/ gets via Qt::GuiPrivate.  Locate it relative to the
# Qt install (derived from the Qt${QT_VERSION_MAJOR}_DIR config dir) and expose
# the tree to the smoketest, so the plain #include <qpa/qplatforminputcontext.h>
# resolves on both Qt 5 and Qt 6.
set(_qt_prefix "${Qt${QT_VERSION_MAJOR}_DIR}")
get_filename_component(_qt_prefix "${_qt_prefix}" DIRECTORY)   # <qt-prefix>/lib/cmake
get_filename_component(_qt_prefix "${_qt_prefix}" DIRECTORY)   # <qt-prefix>/lib
get_filename_component(_qt_prefix "${_qt_prefix}" DIRECTORY)   # <qt-prefix>
set(_qt_ver "${Qt${QT_VERSION_MAJOR}_VERSION}")
# First try the standard private/qpa location; fall back to the alternative
# layout some Qt installations use.  Exactly one of these two must hold.
set(SOMCO_QPA_INCLUDE_DIR "${_qt_prefix}/include/QtGui/${_qt_ver}/QtGui")
if(NOT EXISTS "${SOMCO_QPA_INCLUDE_DIR}/qpa/qplatforminputcontext.h")
  set(SOMCO_QPA_INCLUDE_DIR "${_qt_prefix}/include/QtGui/${_qt_ver}")
endif()
if(NOT EXISTS "${SOMCO_QPA_INCLUDE_DIR}/qpa/qplatforminputcontext.h")
  message(FATAL_ERROR
    "Cannot locate qpa/qplatforminputcontext.h for the smoketest; expected under "
    "${_qt_prefix}/include/QtGui. Needed by example/smoketest.cpp (case 16).")
endif()
target_include_directories(SomcoKeyboard_smoketest PRIVATE "${SOMCO_QPA_INCLUDE_DIR}")

# --- widget-based e2e: x-project's real field type (QWidget QLineEdit) ----
# Drives InputEngine.virtualKeyClick() against a focused QWidget QLineEdit and
# InputContext.requestHide() (the HideKey click on the embedded panel), then
# asserts the residual pinyin is DISCARDED (no composition / candidates /
# preedit, field untouched). This is the seam the QQuickItem-only smoketest
# cannot reach: setFocusObject() early-returns for non-QQuickItems so the
# plugin's discard guard (keyed on d->FocusItem) never fires for a QLineEdit.
if(QT_VERSION_MAJOR EQUAL 6)
  qt_add_executable(SomcoKeyboard_widget_e2e WIN32 MACOSX_BUNDLE
                    widget_e2e.cpp qml.qrc icons/icons.qrc)
else()
  add_executable(SomcoKeyboard_widget_e2e WIN32 MACOSX_BUNDLE
                 widget_e2e.cpp qml.qrc icons/icons.qrc)
endif()
target_compile_definitions(SomcoKeyboard_widget_e2e PRIVATE QT_DEPRECATED_WARNINGS)
target_link_libraries(SomcoKeyboard_widget_e2e PRIVATE
  Qt::Core
  Qt::Gui
  Qt::Widgets
  Qt::Quick
)

# --- widget-based e2e: password field focus loss (BUG 1) + Chinese in
# --- password (BUG 2) ----------------------------------------------------------
# x-project login: username QLineEdit -> password QLineEdit (Password echo mode).
# (1) Focus username, compose pinyin, move focus to password: username must
#     have no residual composition/preedit/typed-pinyin and the IM stays usable
#     for the password field. (2) Password must never accept a Chinese commit.
# (3) Sanity: a normal field still accepts Chinese.
# These asserts are RED on the pre-fix build, GREEN after. Run:
#   QT_QPA_PLATFORM=offscreen ./bin/SomcoKeyboard_focus_password_e2e
if(QT_VERSION_MAJOR EQUAL 6)
  qt_add_executable(SomcoKeyboard_focus_password_e2e WIN32 MACOSX_BUNDLE
                    focus_password_e2e.cpp qml.qrc icons/icons.qrc)
else()
  add_executable(SomcoKeyboard_focus_password_e2e WIN32 MACOSX_BUNDLE
                 focus_password_e2e.cpp qml.qrc icons/icons.qrc)
endif()
target_compile_definitions(SomcoKeyboard_focus_password_e2e PRIVATE QT_DEPRECATED_WARNINGS)
target_link_libraries(SomcoKeyboard_focus_password_e2e PRIVATE
  Qt::Core
  Qt::Gui
  Qt::Widgets
  Qt::Quick
)
target_compile_definitions(${PROJECT_NAME} PRIVATE QT_DEPRECATED_WARNINGS)

target_link_libraries(${PROJECT_NAME} PRIVATE
  Qt::Core
  Qt::Gui
  Qt::Quick
)

if(QT_VERSION_MAJOR EQUAL 6)
  install(
    TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

  qt6_generate_deploy_app_script(TARGET ${PROJECT_NAME} OUTPUT_SCRIPT deploy_script
                                NO_UNSUPPORTED_PLATFORM_ERROR)
  install(SCRIPT ${deploy_script})
endif()
