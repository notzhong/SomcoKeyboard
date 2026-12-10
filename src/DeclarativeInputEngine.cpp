#include "DeclarativeInputEngine.h"
#include "RimeEngine.h"

#include <QDebug>
#include <QDir>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QStandardPaths>
#include <QTextCharFormat>
#include <QTimer>
#include <qquickitem.h>
#include <qquickwindow.h>

// Chinese punctuation (full-width) helpers. The vendored librime 1.5.3 has no
// punctuator API, so ASCII punctuation in Chinese mode becomes its full-width
// form, committed via commitText(). Explicit UTF-8 byte sequences on purpose:
// this toolchain is unreliable with u/u16 literals; \x escapes are byte-exact.
static QString fullWidthForm(char c)
{
    switch (c) {
    case ',': return QString::fromUtf8("\xef\xbc\x8c"); // U+FF0C
    case '.': return QString::fromUtf8("\xe3\x80\x82"); // U+3002
    case '!': return QString::fromUtf8("\xef\xbc\x81"); // U+FF01
    case '?': return QString::fromUtf8("\xef\xbc\x9f"); // U+FF1F
    case ';': return QString::fromUtf8("\xe3\x80\x81"); // U+3001
    case ':': return QString::fromUtf8("\xef\xbc\x9a"); // U+FF1A
    case '"': return QString::fromUtf8("\xef\xbc\x82"); // U+FF02
    case '\'': return QString::fromUtf8("\xef\xbc\x87"); // U+FF07
    case '(': return QString::fromUtf8("\xef\xbc\x88"); // U+FF08
    case ')': return QString::fromUtf8("\xef\xbc\x89"); // U+FF09
    case '-': return QString::fromUtf8("\xef\xbc\x8d"); // U+FF0D
    case '/': return QString::fromUtf8("\xef\xbc\x8f"); // U+FF0F
    default: return QString();
    }
}

static bool isFullWidthPunct(char c)
{
    return !fullWidthForm(c).isEmpty();
}

// Publish the rime preedit to the focused text item as an IME marked string.
// The candidate strip shows candidates, not the typed pinyin, so without
// this the composition would be invisible. An empty string clears the
// marked text after commit/cancel.
static void sendPreeditToFocus(const QString& text)
{
    QObject* target = QGuiApplication::focusObject();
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
        case Qt::Key_Enter:
        case Qt::Key_Return:
            if (d->lastSnapshot.composing)
                return commitHighlighted();
            // Not composing: fall through to pass-through (space / newline).
            break;
        case Qt::Key_Backspace:
            if (d->lastSnapshot.composing)
            {
                // The rime preedit is segmented with spaces (e.g. "ni hao").
                // A raw resimulate of that string would feed rime a space
                // key-press, which commits the first word. Strip the spaces and
                // drop only the last pinyin character, then resimulate.
                // (Value-copy via `replace` so `lastSnapshot` is not mutated;
                // `left(n-1)` so the last-char drop is unambiguous.)
                QString pinyin = d->lastSnapshot.preedit.replace(" ", "");
                if (pinyin.length() > 1)
                    pinyin = pinyin.left(pinyin.length() - 1);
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
    QInputMethodEvent commitEvent{QString(), QList<QInputMethodEvent::Attribute>()};
    commitEvent.setCommitString(text);

    QObject *target = QGuiApplication::focusObject();
    if (!target)
        return false;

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
        sendPreeditToFocus(snap.preedit);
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

    // The smoketest binary sits in <build>/bin and the plugin (plus its
    // librime.so.1 + rime-data, copied there by the POST_BUILD rule) sits in
    // <build>/bin/platforminputcontexts/. applicationDirPath() is therefore the
    // right base to look for the data.
    const QString exeDir = QCoreApplication::applicationDirPath();
    QString sharedDir = exeDir + "/platforminputcontexts/rime-data";
    if (!QDir(sharedDir).exists())
        sharedDir = exeDir + "/rime-data";

    // Per-user data (user.yaml etc.). Fall back to a temp dir when the normal
    // app-data location is unavailable (e.g. a bare offscreen smoketest).
    QString userDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (userDir.isEmpty())
        userDir = QDir::tempPath();
    userDir.append("/SomcoKeyboard/rime-data");
    // mkdir() is a no-op-on-failure (e.g. already exists); just best-effort
    // ensure the per-user rime dir exists so rime's user.yaml can be written.
    QDir(userDir).mkdir(userDir);

    const bool ok = RimeEngine::instance().init(sharedDir, userDir);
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
        qWarning() << "Failed to initialize the rime engine; staying in English mode."
                   << "Looked at:" << sharedDir;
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


