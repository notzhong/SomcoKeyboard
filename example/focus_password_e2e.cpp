/**
 * @file    focus_password_e2e.cpp
 * @brief   Widget e2e: (1) username->password focus move leaves residual marked
 *          preedit in the username + closes keyboard (BUG 1); (2) a Chinese
 *          candidate commits into the password QLineEdit (BUG 2, should block).
 *
 * Harness mirrors example/widget_e2e.cpp: QWidget top-level + a normal
 * "username" QLineEdit (a TrackingEdit subclass so we can observe the marked
 * preedit overlay that plain text() hides) + a password QLineEdit. The shared
 * SomcoKeyboard QPA input method (QT_IM_MODULE=somcokeyboard) and a passive
 * QML probe exposing the InputEngine/InputContext singletons.
 *
 * Red on the current build, green after the fix.
 *
 * NOTE: this stripped Qt 5.15.2 build's QInputMethod has no isComposing()/
 *       hasComposition()/commitString(), and Qt::InputMethodQuery has no
 *       ImInputMethodComposing. So field-level composing is observed by
 *       intercepting QInputMethodEvent in a QLineEdit subclass (the marked
 *       preedit overlay the user sees) plus the committed text().
 *
 * Run:  QT_QPA_PLATFORM=offscreen ./bin/SomcoKeyboard_focus_password_e2e
 */

#include <QDebug>
#include <QApplication>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QQmlApplicationEngine>
#include <QLineEdit>
#include <QAbstractSpinBox>
#include <QMetaObject>
#include <QTimer>
#include <QWidget>

namespace
{
// QLineEdit subclass that records the last non-empty marked preedit it received
// (the "残留待选择的字母" the user reports). Plain text() does NOT contain the
// marked preedit, so a naive text() assertion cannot detect the residue; this
// subclass intercepts the QInputMethodEvent the engine sends to paint/overwrite
// that overlay.
class TrackingEdit : public QLineEdit
{
public:
    bool hasResidualPreedit() const { return hasPreedit; }
    QString lastPreedit() const { return m_lastPreedit; }
    void resetPreeditState() { hasPreedit = false; m_lastPreedit.clear(); }

    // The stripped Qt declares `explicit QLineEdit(QWidget* parent = nullptr)`;
    // C++ does not inherit constructors, so we must declare our own for
    // `new TrackingEdit(window)` to work.
    explicit TrackingEdit(QWidget* parent = nullptr) : QLineEdit(parent) {}

protected:
    // Note: this stripped Qt build's QLineEdit overrides QAbstractLineEdit with
    // `void inputMethodEvent(QInputMethodEvent*)` (no return value), so the
    // signature below must match it exactly on both Qt5 and Qt6 toolchains here.
    void inputMethodEvent(QInputMethodEvent* e) override
    {
        QLineEdit::inputMethodEvent(e);
        if (e)
        {
            const QString pre = e->preeditString();
            const QString commit = e->commitString();
            if (!pre.isEmpty())
            {
                // A marked preedit (the underlined pinyin) is present.
                hasPreedit = true;
                m_lastPreedit = pre;
            }
            else if (commit.isEmpty())
            {
                // A preedit-clear event (empty preedit, no commit): the engine
                // re-sends an empty QInputMethodEvent to reset the overlay.
                hasPreedit = false;
            }
            else
            {
                // A commitString replaced the marked range: overlay is gone.
                hasPreedit = false;
            }
        }
    }

private:
    bool hasPreedit{false};
    QString m_lastPreedit;
};

// --- Portable Q_INVOKABLE invokers (Qt5/Qt6), mirroring widget_e2e.cpp ---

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

bool callCommitHighlighted(QObject *engineObj)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "commitHighlighted");
#else
    return QMetaObject::invokeMethod(engineObj, "commitHighlighted",
                                     Qt::AutoConnection,
                                     QGenericReturnArgument());
#endif
}

bool  snapHasComposition(const QObject *e) { return e ? e->property("hasComposition").toBool() : false; }
int   snapNumCandidates(const QObject *e) { return e ? e->property("numCandidates").toInt() : -1; }
QString snapPreedit(const QObject *e)     { return e ? e->property("preedit").toString() : QString(); }
bool    snapRimeReady(const QObject *e)   { return e ? e->property("rimeReady").toBool() : false; }
int     snapLanguageMode(const QObject *e) { return e ? e->property("languageMode").toInt() : -1; }

// CJK range check: true if `text` contains any Chinese character.
bool hasCjk(const QString &text)
{
    for (int i = 0; i < text.length(); ++i) {
        const QChar c = text.at(i);
        const ushort v = c.unicode();
        if ((v >= 0x4e00 && v <= 0x9fff) || (v >= 0x3400 && v <= 0x4dbf)
            || (v >= 0xf900 && v <= 0xfa8e) || (v >= 0x20000 && v <= 0x2ffff))
            return true;
    }
    return false;
}

struct Probe
{
    QObject *engineObj = nullptr;
    TrackingEdit *userField = nullptr;
    QLineEdit  *pwField   = nullptr;
    QApplication *app   = nullptr;
    QObject *rootObj = nullptr;
};

bool fieldHasCjk(const QLineEdit *f) { return f ? hasCjk(f->text()) : false; }
// True if the field shows any residual marked preedit (BUG 1 residue).
bool fieldHasResidue(const TrackingEdit *f) { return f ? f->hasResidualPreedit() : false; }
bool imVisible(const QApplication *app)
{
    return app && app->inputMethod() ? app->inputMethod()->isVisible() : false;
}

} // namespace

int main(int argc, char **argv)
{
    qputenv("QT_IM_MODULE", QByteArray("somcokeyboard"));
    if (qEnvironmentVariable("QT_QPA_PLATFORM").isEmpty())
        qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));

    QApplication app(argc, argv);

    // ---- Two x-project-like widget fields: normal username + password ----
    QWidget *window = new QWidget;
    window->setWindowTitle("focus-password-e2e");
    window->resize(900, 300);
    window->show();

    TrackingEdit *userField = new TrackingEdit(window);
    userField->setObjectName("user");
    userField->setGeometry(QRect(40, 40, 420, 40));
    userField->show();

    QLineEdit *pwField = new QLineEdit(window);
    pwField->setObjectName("pw");
    pwField->setEchoMode(QLineEdit::Password);
    pwField->setGeometry(QRect(40, 90, 420, 40));
    pwField->show();

    // Log the ImEnabled / ImHints each field reports, so the RED cause is visible.
    const bool uEn = userField->inputMethodQuery(Qt::ImEnabled).toBool();
    const int  uHi = userField->inputMethodQuery(Qt::ImHints).toInt();
    const bool pEn = pwField->inputMethodQuery(Qt::ImEnabled).toBool();
    const int  pHi = pwField->inputMethodQuery(Qt::ImHints).toInt();
    qDebug() << "INPUT DIAG user ImEnabled=" << (uEn ? 1 : 0) << "ImHints=" << uHi
             << " pw ImEnabled=" << (pEn ? 1 : 0) << "ImHints=" << pHi
             << "(ImHints 71 = ImhHiddenText|ImhSensitiveData)";

    // ---- Grab the shared QML singletons (InputEngine/InputContext) ----
    QQmlApplicationEngine qmlEngine;
    qmlEngine.addImportPath(QStringLiteral(":/"));
    qmlEngine.load(QUrl(QStringLiteral("qrc:/widget_e2e.qml")));
    QCoreApplication::processEvents();
    Probe p;
    p.app = &app;
    p.userField = userField;
    p.pwField   = pwField;
    p.rootObj = qmlEngine.rootObjects().isEmpty() ? nullptr : qmlEngine.rootObjects().last();

    QTimer::singleShot(600, [&qmlEngine, &app, &p, &userField, &pwField]() {
        if (!p.rootObj) {
            qWarning() << "FATAL: no probe root captured";
            QCoreApplication::exit(1);
            return;
        }
        p.engineObj = p.rootObj->property("engine").canConvert<QObject*>()
                         ? p.rootObj->property("engine").value<QObject*>()
                         : nullptr;
        qDebug() << "engine class=" << (p.engineObj ? p.engineObj->metaObject()->className() : "NULL");
        if (!p.engineObj) {
            qWarning() << "FATAL: could not grab InputEngine singleton";
            QCoreApplication::exit(1);
            return;
        }

        const auto dump = [&p]() {
            qDebug() << "  ["
                     << "imVisible=" << imVisible(p.app)
                     << " user.text=[" << p.userField->text() << "]"
                     << " user.cjk=" << fieldHasCjk(p.userField)
                     << " user.residue=" << fieldHasResidue(p.userField)
                     << " user.lastPreedit=[" << p.userField->lastPreedit() << "]"
                     << " pw.text=[" << p.pwField->text() << "]"
                     << " pw.cjk=" << fieldHasCjk(p.pwField)
                     << "| engine: compose=" << snapHasComposition(p.engineObj)
                     << " cand=" << snapNumCandidates(p.engineObj)
                     << " preedit=[" << snapPreedit(p.engineObj) << "]"
                     << " lang=" << snapLanguageMode(p.engineObj)
                     << " rimeReady=" << snapRimeReady(p.engineObj) << "]";
        };

        auto typeLetters = [&](const char *letters) {
            for (const char *l = letters; *l; ++l) {
                callVirtualKeyClick(p.engineObj,
                                    static_cast<Qt::Key>(Qt::Key_A + (*l - 'a')),
                                    QString(1, *l));
                QCoreApplication::processEvents();
            }
        };
        // Ensure the engine is in Chinese mode (switchLanguage() toggles; read
        // current mode and toggle an odd number of times as needed).
        auto ensureChinese = [&p]() {
            const int cur = snapLanguageMode(p.engineObj);
            if (cur != 1) {
                callSwitchLanguage(p.engineObj);
                QCoreApplication::processEvents();
            }
        };

        // =========================================================================
        // STEP A: username composes Chinese. (sanity: real composition)
        // =========================================================================
        qDebug() << "STEP A: focus username, compose 'nihao'";
        userField->setFocus();
        QCoreApplication::processEvents();
        ensureChinese();
        typeLetters("nihao");
        dump();
        const bool okACompose = snapHasComposition(p.engineObj)
                                  && snapNumCandidates(p.engineObj) > 0;
        qDebug() << "  STEP A okCompose=" << okACompose
                 << " (true = real Chinese composition in username)";

        // =========================================================================
        // STEP B: move focus to the password field (BUG 1 scenario).
        // Expected (fixed): username marked preedit DISCARDED (no residual),
        // keyboard stays open (password is an input field).
        // =========================================================================
        qDebug() << "STEP B: move focus to password (BUG 1)";
        pwField->setFocus();
        QCoreApplication::processEvents();
        dump();
        const bool okBNoResidualUser = !fieldHasResidue(p.userField)
                                          && p.userField->text() == QString()
                                          && !fieldHasCjk(p.userField)
                                          && !snapHasComposition(p.engineObj);
        qDebug() << "  STEP B okNoResidualUser=" << okBNoResidualUser
                 << " (true = username residual marked preedit gone, no composition)";

        // =========================================================================
        // STEP C: BUG 2 - password must NOT accept a committed Chinese candidate.
        // =========================================================================
        qDebug() << "STEP C: focus password, compose Chinese + commit (BUG 2)";
        // This stripped build's QWidget has no setFocus(bool); the 0-arg form
        // (setFocus(Qt::OtherFocusReason)) is used instead to release focus
        // from the username field.
        userField->setFocus();
        pwField->setFocus();
        QCoreApplication::processEvents();
        ensureChinese(); // ensure Chinese mode for the password
        typeLetters("ni");
        dump();
        const QString candidateBefore = snapPreedit(p.engineObj);
        // Commit the highlighted candidate (CJK for "ni" -> 你).
        bool commitDispatched = callCommitHighlighted(p.engineObj);
        QCoreApplication::processEvents();
        dump();
        const bool okCNoCjkInPw = !hasCjk(p.pwField->text());
        qDebug() << "  STEP C commitDispatched=" << commitDispatched
                 << " okNoCjkInPw=" << okCNoCjkInPw
                 << " (true = password rejected the Chinese candidate)";

        // =========================================================================
        // STEP D: sanity - a NORMAL field still accepts Chinese (regression).
        // =========================================================================
        qDebug() << "STEP D: sanity, normal field accepts Chinese";
        callSwitchLanguage(p.engineObj); // toggle out of Chinese (back to English)
        QCoreApplication::processEvents();
        userField->setFocus();
        QCoreApplication::processEvents();
        ensureChinese();
        typeLetters("ni");
        callCommitHighlighted(p.engineObj);
        QCoreApplication::processEvents();
        dump();
        const bool okDSanity = fieldHasCjk(p.userField);
        qDebug() << "  STEP D okSanityCjkInUser=" << okDSanity
                 << " (true = normal field accepts Chinese)";

        // =========================================================================
        // VERDICT
        // =========================================================================
        qDebug() << "============================================================";
        qDebug() << " BUG1 (focus-loss residual+keyboard): okNoResidualUser=" << okBNoResidualUser;
        qDebug() << " BUG2 (password accepts Chinese):      okNoCjkInPw=" << okCNoCjkInPw;
        qDebug() << " sanity (normal accepts Chinese):        okDSanity=" << okDSanity;
        const bool ok = okACompose && okBNoResidualUser && okCNoCjkInPw && okDSanity;
        qDebug() << " PASS=" << (ok ? "YES" : "NO");
        QCoreApplication::exit(ok ? 0 : 1);
    });

    return app.exec();
}