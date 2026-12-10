#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QWindow>
#include <QQuickItem>
#include <QMetaObject>
#include <QTimer>
#include <QDebug>
#if QT_VERSION_MAJOR >= 6
  // qputenv()/qEnvironmentVariable() live in <qtenvironmentvariables.h> in Qt6.
#include <qtenvironmentvariables.h>
#endif


namespace {

// Call the Q_INVOKABLE virtualKeyClick on the InputEngine singleton:
//   bool virtualKeyClick(Qt::Key key, const QString& text,
//                        Qt::KeyboardModifiers modifiers)
bool callKeyClick(QObject *engineObj, Qt::Key key, const QString &text,
                  Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    // Qt6 has a variadic template form: invokeMethod(obj, method, args...)
    return QMetaObject::invokeMethod(engineObj, "virtualKeyClick",
                                     key, text, mods);
#else
    // Qt5 has a fixed-arity form using QGenericArgument. Qt builds the method
    // signature from each argument's *name*, so the type name must be supplied
    // (matching the MOC-generated signature) and the data pointer is what gets
    // read. This mirrors the MOC's own invokeMethod code.
    return QMetaObject::invokeMethod(engineObj, "virtualKeyClick",
                                     Qt::AutoConnection,
                                     QGenericReturnArgument(),
                                     QGenericArgument("Qt::Key", &key),
                                     QGenericArgument("QString", &text),
                                     QGenericArgument("Qt::KeyboardModifiers", &mods));
#endif
}

// Call the Q_INVOKABLE commitText on the InputEngine singleton:
//   bool commitText(const QString& text)
// This drives the IME CommitCharacter path (QInputMethodEvent) which is the
// correct mechanism for multi-character commits (Chinese) and newlines.
bool callCommitText(QObject *engineObj, const QString &text)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "commitText", text);
#else
    // Qt5 fixed-arity form using QGenericArgument (type name + data pointer).
    return QMetaObject::invokeMethod(engineObj, "commitText",
                                     Qt::AutoConnection,
                                     QGenericReturnArgument(),
                                     QGenericArgument("QString", &text));
#endif
}

// Call the Q_INVOKABLE switchLanguage (no args, void) on the InputEngine.
// Returns true if the call was dispatched (the method itself is void).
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

// Call the Q_INVOKABLE commitCandidate(int) on the InputEngine.
bool callCommitCandidate(QObject *engineObj, int index)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "commitCandidate", index);
#else
    return QMetaObject::invokeMethod(engineObj, "commitCandidate",
                                      Qt::AutoConnection,
                                      QGenericReturnArgument(),
                                      QGenericArgument("int", &index));
#endif
}

// Call the Q_INVOKABLE pageCandidates(int) on the InputEngine.
bool callPageCandidates(QObject *engineObj, int delta)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "pageCandidates", delta);
#else
    return QMetaObject::invokeMethod(engineObj, "pageCandidates",
                                      Qt::AutoConnection,
                                      QGenericReturnArgument(),
                                      QGenericArgument("int", &delta));
#endif
}

// Call the Q_INVOKABLE commitHighlighted on the InputEngine.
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

// Call the Q_INVOKABLE cancelComposition on the InputEngine.
bool callCancelComposition(QObject *engineObj)
{
    if (!engineObj)
        return false;
#if QT_VERSION_MAJOR >= 6
    return QMetaObject::invokeMethod(engineObj, "cancelComposition");
#else
    return QMetaObject::invokeMethod(engineObj, "cancelComposition",
                                      Qt::AutoConnection,
                                      QGenericReturnArgument());
#endif
}

// The Chinese test string "你好", built via the UTF-16 literal (portable).
const QString zhText() { return QString::fromUtf16(u"你好"); }

// Portable newline display: takes by value because Qt 6's QString::replace
// is non-const (Qt 5's is const).
static QString displayNewlines(QString s)
{
    return s.replace(QChar(0x0a), QString("\\n"));
}

// [Unit C] Pinned Chinese literals for the ZH assertion steps (portable UTF-16).
const QString zhYouha()   { return QString::fromUtf16(u"你哈"); }
const QString zhWoPunct() { return QString::fromUtf16(u"我。"); }
const QString zhZhongguo() { return QString::fromUtf16(u"中国"); }

// [Unit C] Helpers: first candidate text, and the snapshot preedit/composition.
QString firstCandidateText(QObject *engineObj)
{
    if (!engineObj)
        return QString();
    const QVariantList cands =
        engineObj->property("candidates").value<QVariantList>();
    if (cands.isEmpty())
        return QString();
    const QVariant v = cands.at(0);
    if (v.canConvert<QVariantMap>())
        return v.value<QVariantMap>().value("text").toString();
    return QString();
}

QString snapshotPreedit(QObject *engineObj)
{
    if (!engineObj)
        return {};
    return engineObj->property("preedit").toString();
}

bool snapshotComposing(QObject *engineObj)
{
    return engineObj ? engineObj->property("hasComposition").toBool() : false;
}

} // namespace

int main(int argc, char **argv)
{
    qputenv("QT_IM_MODULE", QByteArray("somcokeyboard"));
    if (qEnvironmentVariable("QT_QPA_PLATFORM").isEmpty())
        qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));

    QGuiApplication app(argc, argv);

    const QString qmlName = qEnvironmentVariable("SMOKETE_QML");
    const QUrl qmlUrl(QStringLiteral("qrc:/")
                      + (qmlName.isEmpty()
                              ? QStringLiteral("smoketest.qml")
                              : qmlName));

    QQmlApplicationEngine qmlEngine;
    qmlEngine.addImportPath(":/");

    QObject *rootObj = nullptr;
    QObject::connect(&qmlEngine, &QQmlApplicationEngine::objectCreated, &app,
                     [qmlUrl, &rootObj](QObject *obj, const QUrl &url) {
        if (obj && url == qmlUrl && !rootObj)
            rootObj = obj;
    }, Qt::QueuedConnection);

    qmlEngine.load(qmlUrl);

    QTimer::singleShot(800, [&rootObj, &qmlEngine, &app]() {
        if (!rootObj && !qmlEngine.rootObjects().isEmpty())
            rootObj = qmlEngine.rootObjects().first();

        if (!rootObj) {
            qWarning() << "FATAL: no root window object captured";
            QCoreApplication::exit(1);
            return;
        }

        QVariant tfVariant = rootObj->property("tf");
        QVariant engVariant = rootObj->property("engine");
        QObject *tfObj = tfVariant.canConvert<QObject*>()
                            ? tfVariant.value<QObject*>()
                            : nullptr;
        QObject *engineObj = engVariant.canConvert<QObject*>()
                                ? engVariant.value<QObject*>()
                                : nullptr;

        qDebug() << "root class=" << rootObj->metaObject()->className()
                 << " tf class=" << (tfObj ? tfObj->metaObject()->className() : "NULL")
                 << " tf objName=" << (tfObj ? tfObj->objectName() : "")
                 << " engine class=" << (engineObj ? engineObj->metaObject()->className() : "NULL")
                 << " inputMethod=" << (app.inputMethod() ? "yes" : "no");

        if (!tfObj || !engineObj) {
            qWarning() << "FATAL: could not grab tf/engine objects";
            QCoreApplication::exit(1);
            return;
        }

        struct StepState
        {
            QObject *rootObj = nullptr;
            QObject *tfObj = nullptr;
            QObject *engineObj = nullptr;
            int step = 0;
            const int totalSteps = 14; // 0..13 (0-5 EN, 6-13 ZH)

            // [Unit C] Pinned ZH assertions, set in their respective steps.
            bool okCandidate0 = true;        // step 7: candidate[0] == 你好
            bool okPreedit = true;           // step 7/8: marked text while composing
            bool okCommitDelta = true;       // step 8: commitHighlighted delta == 你好
            bool okPunctDelta = true;        // step 9: punctuation delta == 我。
            bool okBackspaceShrunk = true;   // step 10: preedit shrinks after backspace
            bool okBackspaceCandidate = true;// step 10: candidate[0] == 你哈
            bool okBackspaceCleared = true;  // step 10: deleting the last letter clears
            bool okEscapeCancel = true;      // step 11: escape -> no composition
            bool okPaging = true;            // step 12: page down/up changes page
            bool okSimplified = true;        // step 13: ZH defaults to Simplified
            bool okStrip = true;             // steps 7/8: strip grows/shrinks panel
            bool okEnterStable = true;       // step 5: raw Enter does not insert text
        };
        StepState *state = new StepState;
        state->rootObj = rootObj;
        state->tfObj = tfObj;
        state->engineObj = engineObj;

        const QString displayNL = QString("\\n");

        auto logState = [state, displayNL]() {
            const QString text = state->tfObj->property("text").toString();
            qDebug() << "  text=[" << displayNewlines(text) << "]"
                     << " tf.focus=" << state->tfObj->property("focus").toBool();
        };

        // [ZH diag] Dump the current rime snapshot so the authoritative first
        // candidate can be pinned (do not guess codepoints).
        auto printSnapshot = [state]() {
            const QString preedit = state->engineObj->property("preedit").toString();
            const bool hasComp = state->engineObj->property("hasComposition").toBool();
            const bool rimeReady = state->engineObj->property("rimeReady").toBool();
            const QString langMode = state->engineObj->property("languageMode").toString();
            const int hi = state->engineObj->property("highlightedIndex").toInt();
            const int nc = state->engineObj->property("numCandidates").toInt();
            const int ps = state->engineObj->property("pageSize").toInt();
            const QString sk = state->engineObj->property("selectKeys").toString();
            const QString sn = state->engineObj->property("schemaName").toString();
            const QVariantList cands =
                state->engineObj->property("candidates").value<QVariantList>();
            qDebug() << "  [snapshot] rimeReady=" << rimeReady
                     << " languageMode=" << langMode
                     << " hasComposition=" << hasComp
                     << " preedit=[" << preedit << "]"
                     << " highlightedIndex=" << hi
                     << " numCandidates=" << nc
                     << " pageSize=" << ps
                     << " selectKeys=" << sk
                     << " schemaName=" << sn;
            qDebug() << "  [candidates] (" << cands.size() << "):";
            for (int i = 0; i < cands.size(); ++i) {
                const QVariant v = cands.at(i);
                QString txt;
                if (v.canConvert<QVariantMap>())
                    txt = v.value<QVariantMap>().value("text").toString();
                qDebug() << "  [candidates]   " << i << ": text=[" << txt
                         << "] raw=[" << v.toString() << "]";
            }
        };

        QTimer *tickTimer = new QTimer(&app);
        QObject::connect(tickTimer, &QTimer::timeout,
                         [state, tickTimer, logState, displayNL, printSnapshot]() {
            qDebug() << "=== step " << state->step << " ===";
            switch (state->step) {
            case 0: {
                // setFocus is not in the QML meta-object (QFocusable is private
                // in Qt6), so call it directly on the QQuickItem.
                QQuickItem *qti = qobject_cast<QQuickItem*>(state->tfObj);
                if (!qti) {
                    qWarning() << "FATAL: tf is not a QQuickItem";
                    delete state;
                    QCoreApplication::exit(1);
                    return;
                }
                qti->setFocus(true);
                break;
            }
            case 1: {
                // Single char via QKeyEvent (EN path)
                callKeyClick(state->engineObj, Qt::Key_A, "a");
                break;
            }
            case 2: {
                // Multi-char EN text via REPEATED single-char QKeyEvents using the
                // REAL letter keys (the actual path from Key.qml: btnKey + text).
                static const struct { Qt::Key k; char t; } realKeys[] = {
                    { Qt::Key_H, 'H' }, { Qt::Key_E, 'e' },
                    { Qt::Key_L, 'l' }, { Qt::Key_L, 'l' },
                    { Qt::Key_O, 'o' },
                };
                for (auto &p : realKeys)
                    callKeyClick(state->engineObj, p.k, QString::fromLatin1(&p.t));
                break;
            }
            case 3: {
                // Multi-char ZH text via IME commit (QInputMethodEvent commitString).
                callCommitText(state->engineObj, zhText());
                break;
            }
            case 4: {
                // Newline via IME commit (QInputMethodEvent commitString).
                callCommitText(state->engineObj, QString(1, QChar(0x0a)));
                break;
            }
            case 5: {
                // QKeyEvent(Enter) -- verifies that a raw QKeyEvent Enter does NOT
                // itself insert a newline in QQuickTextInput (it only commits the
                // platform IME). We check the text is unchanged from step 4.
                const QString before = state->tfObj->property("text").toString();
                callKeyClick(state->engineObj, Qt::Key_Enter, "");
                const QString after = state->tfObj->property("text").toString();
                state->okEnterStable = (before == after);
                qDebug() << "  enter-stable=" << state->okEnterStable;
                break;
            }
            case 6: {
                // [ZH diag] Switch to Chinese (lazy rime init on first call).
                const bool sw = callSwitchLanguage(state->engineObj);
                qDebug() << "  [ZH] switchLanguage dispatch=" << sw
                         << " rimeReady="
                         << state->engineObj->property("rimeReady").toBool()
                         << " schemaName="
                         << state->engineObj->property("schemaName").toString();
                break;
            }
            case 7: {
                // [ZH] Compose "nihao" (n,i,h,a,o) via pinyin keys; pin candidate[0].
                const struct { Qt::Key k; char t; } zhKeys[] = {
                    { Qt::Key_N, 'n' }, { Qt::Key_I, 'i' },
                    { Qt::Key_H, 'h' }, { Qt::Key_A, 'a' }, { Qt::Key_O, 'o' },
                };
                for (auto &p : zhKeys)
                    callKeyClick(state->engineObj, p.k, QString::fromLatin1(&p.t));
                printSnapshot();
                state->okCandidate0 = (firstCandidateText(state->engineObj) == zhText());
                state->okPreedit = state->tfObj->property("inputMethodComposing").toBool();
                qDebug() << "  [ZH] inputMethodComposing=" << state->okPreedit;
                // The inline candidate strip must grow the keyboard by
                // 44px strip + 8px gap while the composition is active.
                {
                    QObject *panel =
                        state->rootObj->property("panel").value<QObject*>();
                    QObject *strip = panel
                        ? panel->findChild<QObject*>("candidateStrip")
                        : nullptr;
                    const bool stripOk =
                        panel && strip
                        && qFuzzyCompare(panel->property("height").toDouble(), 392.0)
                        && strip->property("visible").toBool()
                        && qFuzzyCompare(strip->property("height").toDouble(), 44.0);
                    qDebug() << "  [strip] panelHeight="
                             << (panel ? panel->property("height") : QVariant())
                             << " visible="
                             << (strip ? strip->property("visible") : QVariant())
                             << " stripHeight="
                             << (strip ? strip->property("height") : QVariant())
                             << " ok=" << stripOk;
                    state->okStrip = stripOk;
                }
                break;
            }
            case 8: {
                // [ZH] Commit the highlighted (0th) candidate; pin its delta.
                const QString before = state->tfObj->property("text").toString();
                const bool ch = callCommitHighlighted(state->engineObj);
                const QString after = state->tfObj->property("text").toString();
                const QString delta = after.mid(before.length());
                qDebug() << "  [ZH] commitHighlighted dispatch=" << ch
                         << " delta=[" << displayNewlines(delta) << "]";
                printSnapshot();
                state->okCommitDelta = (ch && (delta == zhText()));
                state->okPreedit = state->okPreedit
                    && !state->tfObj->property("inputMethodComposing").toBool();
                // After the commit the strip disappears and the panel shrinks
                // back to its idle height.
                {
                    QObject *panel =
                        state->rootObj->property("panel").value<QObject*>();
                    QObject *strip = panel
                        ? panel->findChild<QObject*>("candidateStrip")
                        : nullptr;
                    state->okStrip = state->okStrip
                        && panel && strip
                        && qFuzzyCompare(panel->property("height").toDouble(), 340.0)
                        && !strip->property("visible").toBool();
                }
                break;
            }
            case 9: {
                // [ZH diag] Compose "wo" then punctuation '.' -> commit 我 + full-width 。
                const struct { Qt::Key k; char t; } woKeys[] = {
                    { Qt::Key_W, 'w' }, { Qt::Key_O, 'o' },
                };
                for (auto &p : woKeys)
                    callKeyClick(state->engineObj, p.k, QString::fromLatin1(&p.t));
                printSnapshot();
                const QString before = state->tfObj->property("text").toString();
                const bool pc = callKeyClick(state->engineObj, Qt::Key_Period, ".");
                const QString after = state->tfObj->property("text").toString();
                const QString punctDelta = after.mid(before.length());
                qDebug() << "  [ZH] punct dispatch=" << pc
                         << " delta=[" << displayNewlines(punctDelta) << "]";
                printSnapshot();
                state->okPunctDelta = (pc && (punctDelta == zhWoPunct()));
                break;
            }
            case 10: {
                // [ZH diag] Compose "nihao", press Backspace -> drops last pinyin.
                const struct { Qt::Key k; char t; } zhKeys[] = {
                    { Qt::Key_N, 'n' }, { Qt::Key_I, 'i' },
                    { Qt::Key_H, 'h' }, { Qt::Key_A, 'a' }, { Qt::Key_O, 'o' },
                };
                for (auto &p : zhKeys)
                    callKeyClick(state->engineObj, p.k, QString::fromLatin1(&p.t));
                printSnapshot();
                const QString preBefore = snapshotPreedit(state->engineObj);
                const bool bs = callKeyClick(state->engineObj, Qt::Key_Backspace, "");
                qDebug() << "  [ZH] backspace dispatch=" << bs
                         << " preedit [" << displayNewlines(preBefore)
                         << "]";
                printSnapshot();
                const QString preAfter = snapshotPreedit(state->engineObj);
                state->okBackspaceShrunk =
                    (bs && (preAfter != preBefore) && (preAfter == "ni ha"));
                state->okBackspaceCandidate = (firstCandidateText(state->engineObj)
                                               == zhYouha());
                // Delete the remaining four letters ("ni ha"). The final
                // Backspace removes the only letter in the buffer, which must
                // clear the composition rather than re-simulate it.
                for (int i = 0; i < 4; ++i)
                    callKeyClick(state->engineObj, Qt::Key_Backspace, "");
                printSnapshot();
                state->okBackspaceCleared =
                    !snapshotComposing(state->engineObj)
                    && snapshotPreedit(state->engineObj).isEmpty();
                qDebug() << "  [ZH] backspace cleared="
                         << state->okBackspaceCleared;
                break;
            }
            case 11: {
                // [ZH diag] Compose "nihao", press Escape -> cancel composition.
                const struct { Qt::Key k; char t; } zhKeys[] = {
                    { Qt::Key_N, 'n' }, { Qt::Key_I, 'i' },
                    { Qt::Key_H, 'h' }, { Qt::Key_A, 'a' }, { Qt::Key_O, 'o' },
                };
                for (auto &p : zhKeys)
                    callKeyClick(state->engineObj, p.k, QString::fromLatin1(&p.t));
                const bool esc = callKeyClick(state->engineObj, Qt::Key_Escape, "");
                qDebug() << "  [ZH] escape dispatch=" << esc;
                printSnapshot();
                state->okEscapeCancel = (esc && !snapshotComposing(state->engineObj));
                break;
            }
            case 12: {
                // [ZH] Paging: compose "ni", page forward, then back. The
                // candidate strip's ‹ › buttons call this Q_INVOKABLE.
                callKeyClick(state->engineObj, Qt::Key_N, "n");
                callKeyClick(state->engineObj, Qt::Key_I, "i");
                printSnapshot();
                const int pageBefore = state->engineObj->property("pageNumber").toInt();
                const QString candBefore = firstCandidateText(state->engineObj);
                const bool down = callPageCandidates(state->engineObj, 1);
                const int pageAfterDown = state->engineObj->property("pageNumber").toInt();
                const QString candDown = firstCandidateText(state->engineObj);
                printSnapshot();
                const bool up = callPageCandidates(state->engineObj, -1);
                const int pageAfterUp = state->engineObj->property("pageNumber").toInt();
                const QString candUp = firstCandidateText(state->engineObj);
                printSnapshot();
                qDebug() << "  [ZH] paging down=" << down << " page" << pageBefore
                         << "->" << pageAfterDown << " cand=[" << candBefore
                         << "]->[" << candDown << "]";
                qDebug() << "  [ZH] paging up=" << up << " page" << pageAfterDown
                         << "->" << pageAfterUp << " cand=[" << candUp << "]";
                state->okPaging = (pageBefore == 0 && down && pageAfterDown == 1
                                   && candDown != candBefore
                                   && up && pageAfterUp == 0
                                   && candUp == candBefore);
                // Clean up: cancel "ni" and return to English so the final
                // text assertions remain deterministic.
                callCancelComposition(state->engineObj);
                callSwitchLanguage(state->engineObj);
                break;
            }
            case 13: {
                // [ZH] Simplified Chinese is the default: "zhongguo" must
                // yield 中国, not the luna_pinyin schema's traditional 中國.
                callSwitchLanguage(state->engineObj);
                const struct { Qt::Key k; char t; } zgKeys[] = {
                    { Qt::Key_Z, 'z' }, { Qt::Key_H, 'h' }, { Qt::Key_O, 'o' },
                    { Qt::Key_N, 'n' }, { Qt::Key_G, 'g' }, { Qt::Key_G, 'g' },
                    { Qt::Key_U, 'u' }, { Qt::Key_O, 'o' },
                };
                for (auto &p : zgKeys)
                    callKeyClick(state->engineObj, p.k, QString::fromLatin1(&p.t));
                printSnapshot();
                const QString cand = firstCandidateText(state->engineObj);
                state->okSimplified = (cand == zhZhongguo());
                qDebug() << "  [ZH] simplified candidate=[" << cand
                         << "] expected=[" << zhZhongguo()
                         << "] ok=" << state->okSimplified;
                callCancelComposition(state->engineObj);
                callSwitchLanguage(state->engineObj);
                break;
            }
            default:
                break;
            }
            logState();

            if (state->step + 1 >= state->totalSteps) {
                const QString text = state->tfObj->property("text").toString();
                const QString nl = displayNewlines(text);
                qDebug() << "FINAL TEXT=[" << nl << "]";
                const bool okA = text.contains("a");
                const bool okHello = text.contains("Hello");
                const bool okZh = text.contains(zhText());
                const bool okNewline = text.contains(QChar(0x0a));
                const bool okCand0 = state->okCandidate0;
                const bool okCommit = state->okCommitDelta;
                const bool okPunct = state->okPunctDelta;
                const bool okBackspace = state->okBackspaceShrunk &&
                                         state->okBackspaceCandidate &&
                                         state->okBackspaceCleared;
                const bool okEscape = state->okEscapeCancel;
                const bool okPaging = state->okPaging;
                const bool okSimplified = state->okSimplified;
                const bool okPreedit = state->okPreedit;
                const bool okStrip = state->okStrip;
                const bool okEnterStable = state->okEnterStable;
                // Pin the whole result, not just substrings: a stray newline
                // or suffix must fail the smoke test.
                const QString expected = "aHello" + zhText() + QChar(0x0a)
                    + zhText() + zhWoPunct();
                const bool okExact = (text == expected);
                const bool allOk =
                    okA && okHello && okZh && okNewline && okExact
                    && okCand0 && okCommit && okPunct && okBackspace && okEscape
                    && okPaging && okSimplified && okPreedit && okStrip
                    && okEnterStable;
                qDebug() << "OK_a=" << okA << " OK_Hello=" << okHello
                         << " OK_zh=" << okZh << " OK_newline=" << okNewline
                         << " OK_exact=" << okExact
                         << " OK_candidate0=" << okCand0
                         << " OK_preedit=" << okPreedit
                         << " OK_commit=" << okCommit
                         << " OK_punct=" << okPunct
                         << " OK_backspace=" << okBackspace
                         << " OK_escape=" << okEscape
                         << " OK_enter=" << okEnterStable
                         << " OK_paging=" << okPaging
                         << " OK_simplified=" << okSimplified
                         << " OK_strip=" << okStrip
                         << " ALL_OK=" << allOk;
                delete state;
                QCoreApplication::exit(allOk ? 0 : 1);
            }
            ++state->step;
            tickTimer->start(400);
        });
        tickTimer->start(400);
    });

    return app.exec();
}
