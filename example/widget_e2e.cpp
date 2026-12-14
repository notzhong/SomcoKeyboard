/**
 * @file    widget_e2e.cpp
 * @brief   Widget-based e2e: x-project's real field type (QWidget QLineEdit)
 *          + HideKey hide (ctx.requestHide()).
 *
 * The QQuickItem-only smoketest cannot reproduce the user's symptom, because
 * there the composing field is a QQuickItem and setFocusObject() tracks it as
 * d->FocusItem, so the hide/focus-loss discard branch fires. In x-project the
 * composing field is a QWidget QLineEdit (src/ui/loginframe/inputfrom.cpp);
 * setFocusObject(QLineEdit) hits the dynamic_cast<QQuickItem*> early-return and
 * d->FocusItem stays null, so hideInputPanel()'s discard guard never fires. The
 * rime composition + candidates then survive and the candidate strip shows stale
 * text when the keyboard reappears.
 *
 * This test drives exactly that seam:
 *   1. QWidget top-level + QLineEdit, field focused (QPA input method active).
 *   2. Switch to Chinese; type "nihao" via the shared InputEngine.
 *   3. Sanity: composition active + candidates populated (real pinyin).
 *   4. ctx.requestHide() (the HideKey click on the embedded panel).
 *   5. ASSERT discard: hasComposition false, numCandidates 0, preedit empty,
 *      AND the field is untouched (no raw-pinyin leak, preedit overlay cleared).
 *
 * These final asserts are RED on the pre-fix build (the bug) and GREEN after the
 * fix. Run: QT_QPA_PLATFORM=offscreen ./bin/SomcoKeyboard_widget_e2e
 */

#include <QDebug>
#include <QApplication>
#include <QInputMethod>
#include <QQmlApplicationEngine>
#include <QLineEdit>
#include <QMetaObject>
#include <QTimer>
#include <QWidget>

namespace
{

// --- Portable Q_INVOKABLE invokers (Qt5/Qt6), mirroring example/smoketest.cpp ---

bool callVirtualKeyClick(QObject *engineObj, Qt::Key key, const QString &text,
                         Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "virtualKeyClick",
                                     key, text, mods);
#else
    return QMetaObject::invokeMethod(engineObj, "virtualKeyClick",
                                     Qt::AutoConnection,
                                     QGenericReturnArgument(),
                                     QGenericArgument("Qt::Key", &key),
                                     QGenericArgument("QString", &text),
                                     QGenericArgument("Qt::KeyboardModifiers", &mods));
#endif
}

bool callSwitchLanguage(QObject *engineObj)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "switchLanguage");
#else
    return QMetaObject::invokeMethod(engineObj, "switchLanguage",
                                     Qt::AutoConnection,
                                     QGenericReturnArgument());
#endif
}

bool callRequestHide(QObject *ctxObj)
{
    if (!ctxObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(ctxObj, "requestHide");
#else
    return QMetaObject::invokeMethod(ctxObj, "requestHide",
                                     Qt::AutoConnection,
                                     QGenericReturnArgument());
#endif
}

// Read the shared QML engine's properties via the QObject* grabbed from the
// probe root.  (Same object the QML candidate strip binds to.)
bool  snapHasComposition(const QObject *engineObj)
{
    return engineObj ? engineObj->property("hasComposition").toBool() : false;
}
int   snapNumCandidates(const QObject *engineObj)
{
    return engineObj ? engineObj->property("numCandidates").toInt() : -1;
}
QString snapPreedit(const QObject *engineObj)
{
    return engineObj ? engineObj->property("preedit").toString() : QString();
}
bool    snapRimeReady(const QObject *engineObj)
{
    return engineObj ? engineObj->property("rimeReady").toBool() : false;
}

// A QWidget field: text() is the committed text (preedit is a separate
// overlay, which this Qt 5.15.2 build exposes without a markedText() API).
// A raw-pinyin leak means "nihao"/"ni hao" ended up as real text.  The
// composition itself is asserted on the engine side (hasComposition /
// numCandidates / preedit), so the field check only needs the committed
// text to be clean.
bool fieldClean(const QLineEdit *field)
{
    const QString t = field->text();
    const bool plainLeak = t.contains("nihao") || t.contains("ni hao");
    return !plainLeak && t.isEmpty();
}

struct E2eState
{
    QObject  *engineObj = nullptr;
    QObject  *ctxObj    = nullptr;
    QLineEdit *field    = nullptr;

    bool okImActive       = true; // step 1
    bool okSanityCompose  = true; // step 2 (real pinyin composition)
    bool okDiscard        = true; // step 3 (the red/green under-test)
    bool okHideClosed     = true; // step 3 (panel actually closed)
};

} // namespace

int main(int argc, char **argv)
{
    qputenv("QT_IM_MODULE", QByteArray("somcokeyboard"));
    if (qEnvironmentVariable("QT_QPA_PLATFORM").isEmpty())
        qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));

    QApplication app(argc, argv);

    // ---- x-project-like scene: QWidget top-level + QLineEdit (NOT a QQuickItem) ----
    QWidget *window = new QWidget;
    window->setWindowTitle("widget-e2e");
    window->resize(900, 200);
    window->show();

    QLineEdit *field = new QLineEdit(window);
    field->setObjectName("loginField");
    field->resize(600, 40);
    field->show();
    field->setFocus();

    const QObject *im = app.inputMethod();
    qDebug() << "inputMethod=" << (im ? im->metaObject()->className() : "NULL")
             << " fieldFocused=" << field->hasFocus();

    // ---- Headless QML: grab the shared singletons (engine/ctx) ----
    QQmlApplicationEngine qmlEngine;
    qmlEngine.addImportPath(QStringLiteral(":/"));

    const QUrl qmlUrl(QStringLiteral("qrc:/widget_e2e.qml"));
    QObject *rootObj = nullptr;
    QObject::connect(&qmlEngine, &QQmlApplicationEngine::objectCreated, &app,
                     [&qmlUrl, &rootObj](QObject *obj) {
                         if (obj && rootObj == nullptr &&
                             obj->objectName() == "widgetE2eProbe")
                             rootObj = obj;
                     }, Qt::QueuedConnection);
    qmlEngine.load(qmlUrl);

    QTimer::singleShot(800, [&qmlEngine, &app, &rootObj, window, field]() {
        if (!rootObj && !qmlEngine.rootObjects().isEmpty())
            rootObj = qmlEngine.rootObjects().first();

        if (!rootObj) {
            qWarning() << "FATAL: no probe root captured";
            QCoreApplication::exit(1);
            return;
        }

        E2eState state;
        state.field = field;

        state.engineObj = rootObj->property("engine").canConvert<QObject*>()
                             ? rootObj->property("engine").value<QObject*>()
                             : nullptr;
        state.ctxObj = rootObj->property("ctx").canConvert<QObject*>()
                          ? rootObj->property("ctx").value<QObject*>()
                          : nullptr;

        qDebug() << "engine class=" << (state.engineObj ? state.engineObj->metaObject()->className() : "NULL")
                 << " ctx class=" << (state.ctxObj ? state.ctxObj->metaObject()->className() : "NULL");

        if (!state.engineObj || !state.ctxObj) {
            qWarning() << "FATAL: could not grab engine/ctx singletons";
            QCoreApplication::exit(1);
            return;
        }

        auto dump = [&state]() {
            qDebug() << "  ["
                     << "hasComposition=" << snapHasComposition(state.engineObj)
                     << " numCandidates=" << snapNumCandidates(state.engineObj)
                     << " preedit=[" << snapPreedit(state.engineObj) << "]"
                     << " field.text=[" << state.field->text() << "]";
        };

        // --- Step 1: IM sanity -----------------------------------------------------
        // The QPA returns a plugin-backed QInputMethod whose class name
        // need not mention our plugin; step 2 real composition proves the
        // module took. rime gets ready once switched to Chinese.

        const QObject *imNow = app.inputMethod();
        state.okImActive = (imNow != nullptr);
        qDebug() << "  [1] inputMethod=" << (imNow ? "yes" : "no")
                 << " okImActive=" << state.okImActive
                 << " rimeReady=" << snapRimeReady(state.engineObj);
        QCoreApplication::processEvents();

        // --- Step 2: switch to Chinese, type "nihao", sanity-compose ---------------
        if (callSwitchLanguage(state.engineObj))
            QCoreApplication::processEvents();
        const QString langMode = state.engineObj->property("languageMode").toString();
        qDebug() << "  [2] after switch: rimeReady=" << snapRimeReady(state.engineObj)
                 << " languageMode(raw)=\"" << langMode << "\"";

        // Type "nihao" -> the real pinyin candidates appear.
        for (char letter : {'n', 'i', 'h', 'a', 'o'}) {
            callVirtualKeyClick(state.engineObj,
                                static_cast<Qt::Key>(Qt::Key_A + (letter - 'a')),
                                QString(1, letter));
            QCoreApplication::processEvents();
        }
        dump();
        state.okSanityCompose =
            snapHasComposition(state.engineObj) && snapNumCandidates(state.engineObj) > 0;
        qDebug() << "  [2] okSanityCompose=" << state.okSanityCompose
                 << " (true = real Chinese composition, candidates populated)";

        // --- Step 3: HideKey hide -> discard (the red/green under-test) ----------
        const bool hid = callRequestHide(state.ctxObj);
        QCoreApplication::processEvents();
        dump();

        QInputMethod *im3 = app.inputMethod();
        state.okHideClosed = (im3 ? !im3->isVisible() : false);
        state.okDiscard =
            !snapHasComposition(state.engineObj)
            && snapNumCandidates(state.engineObj) == 0
            && snapPreedit(state.engineObj).isEmpty()
            && fieldClean(state.field);
        qDebug() << "  [3] requestHide dispatched=" << hid
                 << " okHideClosed=" << state.okHideClosed
                 << " okDiscard=" << state.okDiscard
                 << " (true = residual pinyin discarded: no composing, no "
                 << "candidates, no preedit, field untouched)";

        // ---- Verdict -------------------------------------------------------------
        qDebug() << "==============================================="
                 << " E2E widget (QLineEdit) + HideKey hide";
        const bool ok = state.okImActive && state.okSanityCompose && state.okDiscard;
        qDebug() << "  okImActive      =" << state.okImActive
                 << "  okSanityCompose =" << state.okSanityCompose
                 << "  okDiscard       =" << state.okDiscard
                 << "  okHideClosed    =" << state.okHideClosed
                 << "  PASS            =" << (ok ? "YES" : "NO");
        QCoreApplication::exit(ok ? 0 : 1);
    });

    return app.exec();
}
