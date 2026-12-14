#include "DeclarativeInputEngine.h"
#include "RimeEngine.h"

#include <QDebug>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QWidget>
#include <QTextCharFormat>
#include <QTimer>
#include <qquickitem.h>
#include <qquickwindow.h>

// Chinese punctuation (full-width) helpers. The vendored librime 1.5.3 has no
// punctuator API, so ASCII punctuation in Chinese mode becomes its full-width
// form, committed via commitText(). Using QChar numeric values keeps the map
// readable and byte-exact on every compiler.
static QString fullWidthForm(char c)
{
    switch (c) {
    case ',': return QString(QChar(0xFF0C)); // ，
    case '.': return QString(QChar(0x3002)); // 。
    case '!': return QString(QChar(0xFF01)); // ！
    case '?': return QString(QChar(0xFF1F)); // ？
    case ';': return QString(QChar(0xFF1B)); // ；
    case ':': return QString(QChar(0xFF1A)); // ：
    case '"': return QString(QChar(0xFF02)); // ＂
    case '\'': return QString(QChar(0xFF07)); // ＇
    case '(': return QString(QChar(0xFF08)); // （
    case ')': return QString(QChar(0xFF09)); // ）
    case '-': return QString(QChar(0xFF0D)); // －
    case '/': return QString(QChar(0xFF0F)); // ／
    case '@': return QString(QChar(0xFF20)); // ＠
    case '#': return QString(QChar(0xFF03)); // ＃
    case '%': return QString(QChar(0xFF05)); // ％
    case '&': return QString(QChar(0xFF06)); // ＆
    case '*': return QString(QChar(0xFF0A)); // ＊
    case '+': return QString(QChar(0xFF0B)); // ＋
    case '<': return QString(QChar(0xFF1C)); // ＜
    case '>': return QString(QChar(0xFF1E)); // ＞
    case '~': return QString(QChar(0xFF5E)); // ～
    case '`': return QString(QChar(0xFF40)); // ｀
    case '|': return QString(QChar(0xFF5C)); // ｜
    case '{': return QString(QChar(0xFF5B)); // ｛
    case '}': return QString(QChar(0xFF5D)); // ｝
    case '$': return QString(QChar(0xFF04)); // ＄
    case '=': return QString(QChar(0xFF1D)); // ＝
    case '[': return QString(QChar(0xFF3B)); // ［
    case ']': return QString(QChar(0xFF3D)); // ］
    case '_': return QString(QChar(0xFF3F)); // ＿
    case '\\': return QString(QChar(0xFF3C)); // ＼
    case '^': return QString(QChar(0xFF3E)); // ＾
    default: return QString();
    }
}

static bool isFullWidthPunct(char c)
{
    return !fullWidthForm(c).isEmpty();
}

// Publish the rime preedit to a text item as an IME marked string. The
// candidate strip shows candidates, not the typed pinyin, so without this the
// composition would be invisible. An empty string clears the marked text after
// commit/cancel.
//
// `item` is the explicit target; when null it falls back to
// QGuiApplication::focusObject() (the normal case, where the composing
// field is the focused object). Passing the composing field directly matters
// when focus has moved to a non-input item (e.g. the theme Button), which
// would ignore the event otherwise and leave the field stuck composing.
static void sendPreeditToItem(const QString& text, QObject* item = nullptr)
{
    QObject* target = item ? item : QGuiApplication::focusObject();
    if (!target)
        return;

    QList<QInputMethodEvent::Attribute> attributes;
    if (!text.isEmpty())
    {
        QTextCharFormat format;
        format.setUnderlineStyle(QTextCharFormat::SingleUnderline);

        attributes.append(QInputMethodEvent::Attribute(
            QInputMethodEvent::TextFormat, 0, text.length(), format));
        attributes.append(QInputMethodEvent::Attribute(
            QInputMethodEvent::Cursor, text.length(), 1, QVariant()));
    }
    QInputMethodEvent event(text, attributes);
    QCoreApplication::sendEvent(target, &event);
}

// Deliver a commitString IME event to the given item, inserting `text` at the
// cursor. `item` is the explicit target; when null it falls back to
// QGuiApplication::focusObject(). Passing the composing field directly matters
// when focus has moved to a non-input item or null, which would ignore the
// commit otherwise and lose the pinyin.
//
// A commitString event replaces the marked preedit range with the given
// string (the same mechanism commitText() uses to replace a candidate's preedit
// with the chosen candidate), so this is what "commit the residual pinyin as
// English text" means.
static bool sendCommitToItem(const QString& text, QObject* item = nullptr)
{
    if (text.isEmpty())
        return false;
    QObject* target = item ? item : QGuiApplication::focusObject();
    if (!target)
        return false;
    QInputMethodEvent commitEvent{QString(), QList<QInputMethodEvent::Attribute>()};
    commitEvent.setCommitString(text);
    return QCoreApplication::sendEvent(target, &commitEvent);
}


// Whether the focus target is a password/sensitive field, per the widget's
// Qt::InputMethodHints (ImhHiddenText | ImhSensitiveData). x-project's real
// input fields are widget QLineEdits, so the raw QObject* must be dispatched
// through the concrete class (QQuickItem and QWidget each declare
// inputMethodQuery(); a bare QObject does not in these builds). This queries
// the actual widget rather than the QQuickItem-only d->FocusItem, which is
// null for widget fields.
static bool isPasswordField(QObject* obj)
{
    if (!obj)
        return false;
    if (QQuickItem* qi = qobject_cast<QQuickItem*>(obj))
    {
        Qt::InputMethodHints hints(qi->inputMethodQuery(Qt::ImHints).toInt());
        return (hints & (Qt::ImhHiddenText | Qt::ImhSensitiveData)) != 0;
    }
    if (QWidget* w = qobject_cast<QWidget*>(obj))
    {
        Qt::InputMethodHints hints(w->inputMethodQuery(Qt::ImHints).toInt());
        return (hints & (Qt::ImhHiddenText | Qt::ImhSensitiveData)) != 0;
    }
    return false;
}

// True if `text` contains any CJK ideograph, matching the e2e hasCjk() ranges
// (main CJK block + extension A + compatibility). This is the gate that keeps
// committed Chinese candidates out of password fields. QChar::unicode() is 16-
// bit, so the 0x20000+ range is a no-op but is kept for parity with the test.
static bool textContainsCjk(const QString& text)
{
    for (int i = 0; i < text.length(); ++i)
    {
        const int u = text.at(i).unicode();
        if ((u >= 0x4e00 && u <= 0x9fff) || (u >= 0x3400 && u <= 0x4dbf)
            || (u >= 0xf900 && u <= 0xfa8e) || (u >= 0x20000 && u <= 0x2ffff))
            return true;
    }
    return false;
}
/**
 * Private data class
 */
struct DeclarativeInputEnginePrivate
{
    explicit DeclarativeInputEnginePrivate(DeclarativeInputEngine* _public);

    DeclarativeInputEngine* _this;
    bool Animating;
    QTimer* AnimatingFinishedTimer{nullptr};
    DeclarativeInputEngine::InputMode InputMode;
    QRect KeyboardRectangle;

    DeclarativeInputEngine::ShiftState shiftState{DeclarativeInputEngine::ShiftState::ShiftOff};
    bool symbolMode{false};
    bool autoCapitalize{false};

    // --- Chinese (pinyin) input state ---------------------------------------
    DeclarativeInputEngine::LanguageMode languageMode{DeclarativeInputEngine::LanguageMode::English};
    bool rimeReady{false};
    RimeEngine::Snapshot lastSnapshot;
};

DeclarativeInputEnginePrivate::DeclarativeInputEnginePrivate(DeclarativeInputEngine* _public)
    : _this(_public), Animating(false), InputMode(DeclarativeInputEngine::Letters)
{
}

DeclarativeInputEngine::DeclarativeInputEngine(QObject* parent) : QObject(parent), d(new DeclarativeInputEnginePrivate(this))
{
    d->AnimatingFinishedTimer = new QTimer(this);
    d->AnimatingFinishedTimer->setSingleShot(true);
    d->AnimatingFinishedTimer->setInterval(100);
    connect(d->AnimatingFinishedTimer, &QTimer::timeout, this, &DeclarativeInputEngine::animatingFinished);
}

DeclarativeInputEngine::~DeclarativeInputEngine() { delete d; }

bool DeclarativeInputEngine::virtualKeyClick(Qt::Key key, const QString& text, Qt::KeyboardModifiers modifiers)
{
    // --- Chinese (pinyin) mode ---------------------------------------------
    // Route keys through the rime engine instead of passing raw QKeyEvents
    // to the focused item.
    if (d->languageMode == LanguageMode::Chinese && d->rimeReady)
    {
        // Compose: lowercase a-z feed one letter into the pinyin buffer.
        if (key >= Qt::Key_A && key <= Qt::Key_Z)
        {
            const char c = text.length() == 1 ? text.toUtf8().at(0)
                                              : static_cast<char>('a' + (key - Qt::Key_A));
            if (c >= 'a' && c <= 'z')
            {
                RimeEngine::instance().processChar(c);
                refreshSnapshot();
                return true;
            }
            // Uppercase A-Z: ASCII pass-through below.
        }

        // Candidate selection: digits while composing pick the displayed
        // candidate whose select-key equals the digit (0-based index).
        if (key >= Qt::Key_0 && key <= Qt::Key_9 && d->lastSnapshot.composing)
        {
            const QString digit = text.length() == 1 ? text
                                                     : QString(QChar('0' + (key - Qt::Key_0)));
            const int idx = d->lastSnapshot.selectKeys.indexOf(QChar(digit.at(0)));
            if (idx >= 0)
                return commitCandidate(idx);
            // Digit not on this page's select-keys: no plain-digit insert while
            // composing (rime treats digits as no-ops otherwise).
            return false;
        }

        // Punctuation: commit the highlighted candidate if composing, then
        // insert the full-width form.
        if (text.length() == 1)
        {
            const char c = static_cast<char>(text.toUtf8().at(0));
            if (isFullWidthPunct(c))
            {
                if (d->lastSnapshot.composing && !commitHighlighted())
                    return false;
                return commitText(fullWidthForm(c));
            }
        }

        switch (key)
        {
        case Qt::Key_Space:
            if (d->lastSnapshot.composing)
                return commitHighlighted();
            // Not composing: fall through to the synthetic space event.
            break;
        case Qt::Key_Enter:
        case Qt::Key_Return:
            if (d->lastSnapshot.composing)
                return commitHighlighted();
            // Newlines are only ever inserted through commitText(); never via
            // a synthetic QKeyEvent.
            return commitText(QString(1, QChar(0x0a)));
        case Qt::Key_Backspace:
            if (d->lastSnapshot.composing)
            {
                // The rime preedit is segmented with spaces (e.g. "ni hao").
                // A raw resimulate of that string would feed rime a space
                // key-press, which commits the first word. Strip the spaces and
                // drop exactly one pinyin character, then resimulate. Dropping
                // the only remaining character leaves an empty buffer, which
                // resimulate() turns into a cleared composition.
                QString pinyin = d->lastSnapshot.preedit;
                pinyin.remove(QLatin1Char(' '));
                if (!pinyin.isEmpty())
                    pinyin.chop(1);
                RimeEngine::instance().resimulate(pinyin);
                refreshSnapshot();
                return true;
            }
            // Not composing: real backspace below.
            break;
        case Qt::Key_Escape:
            if (d->lastSnapshot.composing)
            {
                cancelComposition();
                return true;
            }
            // Not composing: pass through.
            break;
        default:
            break;
        }
    }

    // EN mode / non-special keys: simulate a QKeyEvent (press + release).
    QKeyEvent pressEvent(QEvent::KeyPress, key, Qt::KeyboardModifiers(modifiers), text);
    QKeyEvent releaseEvent(QEvent::KeyRelease, key, Qt::KeyboardModifiers(modifiers), text);

    QObject *target = QGuiApplication::focusObject();
    bool r1 = QCoreApplication::sendEvent(target, &pressEvent);
    bool r2 = QCoreApplication::sendEvent(target, &releaseEvent);
    return r1 && r2;
}

bool DeclarativeInputEngine::commitText(const QString& text)
{
    QObject* target = QGuiApplication::focusObject();
    if (!target)
        return false;

    // Reject committed CJK candidates in password/sensitive fields (BUG 2).
    // Full-width punctuation and newlines are non-CJK and pass through, so
    // only genuine Chinese commits are blocked. The target is a raw QObject
    // (a widget QLineEdit in x-project); the concrete class dispatch is in
    // isPasswordField().
    if (isPasswordField(target) && textContainsCjk(text))
        return false;

    QInputMethodEvent commitEvent{QString(), QList<QInputMethodEvent::Attribute>()};
    commitEvent.setCommitString(text);

    return QCoreApplication::sendEvent(target, &commitEvent);
}

QRect DeclarativeInputEngine::keyboardRectangle() const { return d->KeyboardRectangle; }

void DeclarativeInputEngine::setKeyboardRectangle(const QRect& Rect)
{
    setAnimating(true);
    d->AnimatingFinishedTimer->start();
    d->KeyboardRectangle = Rect;
    emit keyboardRectangleChanged();
}

bool DeclarativeInputEngine::isAnimating() const { return d->Animating; }

void DeclarativeInputEngine::setAnimating(bool Animating)
{
    if (d->Animating != Animating)
    {
        d->Animating = Animating;
        emit animatingChanged();
    }
}

void DeclarativeInputEngine::animatingFinished() { setAnimating(false); }

DeclarativeInputEngine::InputMode DeclarativeInputEngine::inputMode() const { return d->InputMode; }

void DeclarativeInputEngine::setInputMode(DeclarativeInputEngine::InputMode mode)
{
    if (mode != d->InputMode)
    {
        d->InputMode = mode;
        emit inputModeChanged();
    }
}

bool DeclarativeInputEngine::isUppercase() const { return d->shiftState == ShiftState::ShiftOn || d->shiftState == ShiftState::CapsLock; }

DeclarativeInputEngine::ShiftState DeclarativeInputEngine::shiftState() const { return d->shiftState; }

void DeclarativeInputEngine::setShiftState(ShiftState state)
{
    if (state != d->shiftState)
    {
        d->shiftState = state;
        emit shiftStateChanged();
    }
}

bool DeclarativeInputEngine::isSymbolMode() const { return d->symbolMode; }

void DeclarativeInputEngine::setSymbolMode(bool symbolMode)
{
    if (d->symbolMode != symbolMode)
    {
        d->symbolMode = symbolMode;
        emit isSymbolModeChanged();
    }
}

bool DeclarativeInputEngine::isAutoCapitalize() const { return d->autoCapitalize; }

void DeclarativeInputEngine::setAutoCapitalize(bool autoCapitalize)
{
    if (d->autoCapitalize != autoCapitalize)
    {
        d->autoCapitalize = autoCapitalize;
        emit isAutoCapitalizeChanged();
    }
}

// ---------------------------------------------------------------------------
// Chinese (pinyin) properties + rime lifecycle.
// ---------------------------------------------------------------------------

void DeclarativeInputEngine::refreshSnapshot()
{
    const RimeEngine::Snapshot old = d->lastSnapshot;

    RimeEngine::Snapshot snap;
    if (d->languageMode == LanguageMode::Chinese && d->rimeReady)
        snap = RimeEngine::instance().snapshot();
    // Otherwise snap stays at its defaults (idle, no candidates).

    // Publish the new snapshot *before* emitting the change signals: QML
    // bindings and signal handlers re-read the properties synchronously
    // while the signal is being emitted, so they must already see the new
    // values (otherwise e.g. hasComposition stays stale in QML).
    d->lastSnapshot = snap;

    if (snap.composing != old.composing)
        emit hasCompositionChanged();
    if (snap.preedit != old.preedit)
    {
        sendPreeditToItem(snap.preedit);
        emit preeditChanged();
    }
    if (snap.candidates != old.candidates)
        emit candidatesChanged();
    if (snap.highlighted != old.highlighted)
        emit highlightedIndexChanged();
    if (snap.numCandidates != old.numCandidates)
        emit numCandidatesChanged();
    if (snap.pageSize != old.pageSize)
        emit pageSizeChanged();
    if (snap.pageNumber != old.pageNumber)
        emit pageNumberChanged();
    if (snap.isLastPage != old.isLastPage)
        emit isLastPageChanged();
    if (snap.selectKeys != old.selectKeys)
        emit selectKeysChanged();
    if (snap.schemaName != old.schemaName)
        emit schemaNameChanged();
}

DeclarativeInputEngine::LanguageMode DeclarativeInputEngine::languageMode() const
{
    return d->languageMode;
}

bool DeclarativeInputEngine::hasComposition() const
{
    return d->lastSnapshot.composing;
}

QString DeclarativeInputEngine::preedit() const
{
    return d->lastSnapshot.preedit;
}

QVariantList DeclarativeInputEngine::candidates() const
{
    return d->lastSnapshot.candidates;
}

int DeclarativeInputEngine::highlightedIndex() const
{
    return d->lastSnapshot.highlighted;
}

int DeclarativeInputEngine::numCandidates() const
{
    return d->lastSnapshot.numCandidates;
}

int DeclarativeInputEngine::pageSize() const
{
    return d->lastSnapshot.pageSize;
}

int DeclarativeInputEngine::pageNumber() const
{
    return d->lastSnapshot.pageNumber;
}

bool DeclarativeInputEngine::isLastPage() const
{
    return d->lastSnapshot.isLastPage;
}

QString DeclarativeInputEngine::selectKeys() const
{
    return d->lastSnapshot.selectKeys;
}

QString DeclarativeInputEngine::schemaName() const
{
    return d->lastSnapshot.schemaName;
}

bool DeclarativeInputEngine::rimeReady() const
{
    return d->rimeReady;
}

void DeclarativeInputEngine::switchLanguage()
{
    // Back to English: discard any in-progress composition.
    if (d->languageMode == LanguageMode::Chinese)
    {
        d->languageMode = LanguageMode::English;
        if (d->rimeReady)
            RimeEngine::instance().cancel();
        emit languageModeChanged();
        refreshSnapshot();
        return;
    }

    // Switch to Chinese: lazily initialize the rime engine on first request.
    if (d->rimeReady)
    {
        d->languageMode = LanguageMode::Chinese;
        emit languageModeChanged();
        refreshSnapshot();
        return;
    }

    // RimeEngine resolves rime-data from SOMCO_RIME_DATA_DIR, the plugin's own
    // directory, the application directory and the Qt plugin directory. This
    // keeps working both in the build tree and when the plugin is installed.
    const bool ok = RimeEngine::instance().init();
    if (ok)
    {
        d->rimeReady = true;
        d->languageMode = LanguageMode::Chinese;
        emit rimeReadyChanged();
        emit languageModeChanged();
        refreshSnapshot();
    }
    else
    {
        qWarning() << "Failed to initialize the rime engine; staying in English mode.";
    }
}

bool DeclarativeInputEngine::commitCandidate(int index)
{
    if (d->languageMode != LanguageMode::Chinese || !d->rimeReady)
        return false;
    const RimeEngine::Snapshot snap = d->lastSnapshot;
    if (index < 0 || index >= snap.numCandidates)
        return false;
    const QString committed = RimeEngine::instance().select(index);
    if (committed.isEmpty())
        return false;
    if (!commitText(committed))
        return false;
    refreshSnapshot();
    return true;
}

bool DeclarativeInputEngine::pageCandidates(int delta)
{
    if (d->languageMode != LanguageMode::Chinese || !d->rimeReady
        || !d->lastSnapshot.composing)
        return false;
    const int before = d->lastSnapshot.pageNumber;
    if (!RimeEngine::instance().page(delta))
        return false;
    refreshSnapshot();
    return d->lastSnapshot.pageNumber != before;
}

bool DeclarativeInputEngine::commitHighlighted()
{
    return commitCandidate(d->lastSnapshot.highlighted);
}

void DeclarativeInputEngine::cancelComposition()
{
    if (d->languageMode == LanguageMode::Chinese && d->rimeReady)
    {
        RimeEngine::instance().cancel();
        refreshSnapshot();
    }
}

// Deliver the "composition cleared" IME event (empty preedit) to the given
// item, resetting its preedit overlay and composing state.
//
// cancelComposition() clears the engine's rime state and has refreshSnapshot()
// send the empty preedit via QGuiApplication::focusObject(). When focus has
// already moved to a non-input item (the theme Button), that object ignores IME
// events and the field that actually holds the preedit is never reset, leaving
// it stuck with a phantom "composing" underline. This re-sends the empty
// preedit to the composing field itself.
void DeclarativeInputEngine::clearPreeditOnItem(QObject* item)
{
    if (!item)
        return;
    sendPreeditToItem(QString(), item);
}

// Commit the current pinyin preedit as plain English text to the given item,
// then cancel the composition and clear the item's preedit overlay.
//
// Used when the composing field loses focus (true null branch) or the keyboard
// is hidden: the residual pinyin is delivered as real text (not discarded) so
// the user does not lose what they typed. The preedit is captured verbatim
// (word spaces preserved, e.g. "ni hao") *before* any state change, inserted via
// a commitString event delivered to the composing item directly (not through
// QGuiApplication::focusObject, which may be a non-input item or null here),
// and the rime composition is then cancelled. Idempotent: a no-op when there is
// no active composition.
void DeclarativeInputEngine::commitPreeditToItem(QObject* item)
{
    if (!item)
        return;
    if (d->languageMode != LanguageMode::Chinese || !d->rimeReady
        || !hasComposition())
        return;

    // Capture the raw pinyin before any state change (verbatim rime preedit,
    // word spaces preserved, e.g. "ni hao" for N,I,H,A,O).
    const QString preedit = d->lastSnapshot.preedit;
    if (preedit.isEmpty())
        return;

    // Land the residual pinyin as plain English text: deliver a commitString
    // event to the composing field directly. This replaces the marked preedit
    // range with the pinyin string, leaving the typed text in place as real
    // document text rather than a frozen or discarded preedit.
    sendCommitToItem(preedit, item);

    // Discard the rime composition and re-publish the snapshot so the QML
    // properties (hasComposition/preedit/candidates) and the empty-preedit IME
    // event update to the idle state.
    RimeEngine::instance().cancel();
    refreshSnapshot();

    // Re-send the "composition cleared" event to the field itself so its
    // inputMethodComposing state / preedit overlay reset: the focus object is a
    // non-input object or null here and ignores IME events, so the focus-object
    // routed clear from refreshSnapshot() never reaches the composing field.
    clearPreeditOnItem(item);
}


