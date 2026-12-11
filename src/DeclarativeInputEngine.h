/**
 * \file DeclarativeInputEngine.h
 *
 * \brief Declaration of CDeclarativeInputEngine
 *
 * \author Uwe Kindler
 * \date 08/01/2015
 *
 * Copyright (c) 2015 Uwe Kindler
 */

#pragma once

#include <QObject>
#include <QMetaType>
#include <QRect>
#include <QVariant>
#include <qqml.h>

struct DeclarativeInputEnginePrivate;

/**
 * The input engine provides input context information and is responsible
 * for routing input events to focused QML items.
 * The InputEngine can be accessed as singleton instance from QML
 */
class DeclarativeInputEngine : public QObject
{
    Q_OBJECT
    QML_SINGLETON

    // clang-format off
    /** The geometry of the currently visible keyboard in screen coordinates. */
    Q_PROPERTY(QRect keyboardRectangle READ keyboardRectangle WRITE setKeyboardRectangle NOTIFY keyboardRectangleChanged FINAL)

    /** Indicates whether the keyboard is currently animating (e.g., opening or closing). */
    Q_PROPERTY(bool animating READ isAnimating WRITE setAnimating NOTIFY animatingChanged FINAL)

    /** Current input mode, e.g., Letters or DigitsOnly. \sa InputMode */
    Q_PROPERTY(InputMode inputMode READ inputMode WRITE setInputMode NOTIFY inputModeChanged FINAL)

    /** True if the next character should be uppercase (shift pressed). */
    Q_PROPERTY(bool uppercase READ isUppercase NOTIFY shiftStateChanged FINAL)

    /** True if the keyboard is in symbol mode (e.g., showing punctuation). */
    Q_PROPERTY(bool symbolMode READ isSymbolMode WRITE setSymbolMode NOTIFY isSymbolModeChanged FINAL)

    Q_PROPERTY(ShiftState shiftState READ shiftState WRITE setShiftState NOTIFY shiftStateChanged FINAL)

    /** Whether the keyboard automatically capitalizes the first letter of a sentence. */
    Q_PROPERTY(bool autoCapitalize READ isAutoCapitalize WRITE setAutoCapitalize NOTIFY isAutoCapitalizeChanged)

    // --- Chinese (pinyin) input state ---------------------------------------
    /** The active input language. \sa LanguageMode */
    Q_PROPERTY(LanguageMode languageMode READ languageMode NOTIFY languageModeChanged FINAL)

    /** True while a pinyin composition is in progress. */
    Q_PROPERTY(bool hasComposition READ hasComposition NOTIFY hasCompositionChanged FINAL)

    /** The in-progress pinyin string (preedit). */
    Q_PROPERTY(QString preedit READ preedit NOTIFY preeditChanged FINAL)

    /**
     * Candidates of the current page, as a list of maps:
     * [ { "text": candidate text, "comment": pinyin/comment }, ... ].
     * Drives the inline candidate strip.
     */
    Q_PROPERTY(QVariantList candidates READ candidates NOTIFY candidatesChanged FINAL)

    /** Index of the highlighted candidate within the current page. */
    Q_PROPERTY(int highlightedIndex READ highlightedIndex NOTIFY highlightedIndexChanged FINAL)

    /** Number of candidates on the current page. */
    Q_PROPERTY(int numCandidates READ numCandidates NOTIFY numCandidatesChanged FINAL)

    /** Number of candidates shown per page. */
    Q_PROPERTY(int pageSize READ pageSize NOTIFY pageSizeChanged FINAL)

    /** 0-based index of the visible candidate page. */
    Q_PROPERTY(int pageNumber READ pageNumber NOTIFY pageNumberChanged FINAL)

    /** True when the visible candidate page is the last one. */
    Q_PROPERTY(bool isLastPage READ isLastPage NOTIFY isLastPageChanged FINAL)

    /** Digit key bindings used to select the current page's candidates. */
    Q_PROPERTY(QString selectKeys READ selectKeys NOTIFY selectKeysChanged FINAL)

    /** Name of the active rime schema (e.g. "pinyin"). */
    Q_PROPERTY(QString schemaName READ schemaName NOTIFY schemaNameChanged FINAL)

    /** True once the rime engine has initialized (Chinese input is ready). */
    Q_PROPERTY(bool rimeReady READ rimeReady NOTIFY rimeReadyChanged FINAL)

    // clang-format on

public:
    /**
     * Input modes that determine which character set is active.
     */
    enum InputMode
    {
        Letters,   ///< Alphabetic keys (letters)
        DigitsOnly ///< Numeric keypad (digits only)
    };
    Q_ENUM(InputMode)

    enum ShiftState
    {
        ShiftOff,
        ShiftOn,
        CapsLock
    };
    Q_ENUM(ShiftState)

    enum LanguageMode
    {
        English,  ///< Latin letters only (ASCII pass-through).
        Chinese   ///< Pinyin composition via the rime engine.
    };
    Q_ENUM(LanguageMode)

    /**
     * Constructs a declarative input engine with the given parent.
     */
    explicit DeclarativeInputEngine(QObject* parent = nullptr);

    /**
     * Destructor.
     */
    virtual ~DeclarativeInputEngine();

    /**
     * Returns the current keyboard rectangle in screen coordinates.
     */
    QRect keyboardRectangle() const;

    /**
     * Returns true if the keyboard is currently animating.
     */
    bool isAnimating() const;

    /**
     * Sets the animating status. Used during UI transitions to prevent
     * interference with ongoing animations.
     */
    void setAnimating(bool animating);

    /**
     * Returns the current input mode.
     * \see InputMode for possible values.
     */
    InputMode inputMode() const;

    /**
     * Sets the current input mode.
     * \see InputMode for possible values.
     */
    void setInputMode(InputMode mode);

    /**
     * Returns true if uppercase (shift) is active.
     */
    bool isUppercase() const;

    ShiftState shiftState() const;

    void setShiftState(ShiftState state);

    /**
     * Returns whether auto-capitalization is enabled.
     */
    bool isAutoCapitalize() const;

    /**
     * Sets whether auto-capitalization is enabled.
     * \param autoCapitalize - true to enable, false to disable.
     */
    void setAutoCapitalize(bool autoCapitalize);

    /**
     * Returns true if symbol mode is active.
     */
    bool isSymbolMode() const;

    /**
     * Sets the symbol mode state.
     */
    void setSymbolMode(bool symbolMode);

    /**
     * Simulates a key click on the virtual keyboard. Not yet fully implemented.
     * \param key          Qt key code
     * \param text         Text generated by the key
     * \param modifiers    Keyboard modifiers (Shift, Ctrl, etc.)
     * \return true if the event was accepted by the input engine
     */
    Q_INVOKABLE bool virtualKeyClick(Qt::Key key, const QString& text, Qt::KeyboardModifiers modifiers);

    /**
      * Commits a precomposed string to the focused text item via a QInputMethodEvent
      * (the IME CommitCharacter path). This is the correct way to insert multi-character
      * text (e.g. Chinese candidates) that a single QKeyEvent cannot express.
      * \param text The commit string to insert (may be multi-char, including newline).
      * \return true if the event was delivered/accepted by the focused item.
    */
    Q_INVOKABLE bool commitText(const QString& text);
    /**
     * Toggles between English and Chinese (pinyin) input modes.
     * Switching to Chinese lazily initializes the rime engine (librime).
     * If the rime data cannot be found, a warning is emitted and the engine
     * remains in English mode.
     */
    Q_INVOKABLE void switchLanguage();
    /**
     * Selects and commits the candidate at the given index within the current
     * candidate page (0-based, matches InputEngine.selectKeys order).
     * \param index 0-based candidate index within the current page.
     * \return true if a candidate was committed.
     */
    Q_INVOKABLE bool commitCandidate(int index);
    /**
     * Flips the candidate menu by \a delta pages (-1 previous, +1 next).
     * \return true if the visible page changed.
     */
    Q_INVOKABLE bool pageCandidates(int delta);
    /**
     * Commits the currently highlighted candidate (as SPACE/ENTER would).
     * \return true if a candidate was committed.
     */
    Q_INVOKABLE bool commitHighlighted();
    /**
     * Cancels the current pinyin composition (as ESCAPE would).
     */
    Q_INVOKABLE void cancelComposition();

    /**
     * Delivers the "composition cleared" IME event (empty preedit) to the
     * given item, resetting its pinyin preedit overlay and composing state.
     *
     * Used when focus moves to a non-input item during a composition: the
     * field that holds the preedit is no longer QGuiApplication::focusObject,
     * so cancelComposition() alone (which routes events via the focus object)
     * would not reset the field.
     */
    void clearPreeditOnItem(QObject* item);

    /**
     * Commits the current pinyin preedit as plain English text to the given
     * item, then cancels the composition and clears the item's preedit.
     *
     * Used when the composing field loses focus / the keyboard is hidden: the
     * residual pinyin must land as real text (not be frozen as a preedit) so
     * the user does not lose what they typed. The preedit is captured before
     * any state change, inserted via a commitString event delivered to the item
     * directly (not through QGuiApplication::focusObject, which may be a
     * non-input item or null at this point), and the rime composition is then
     * cancelled. Idempotent: a no-op when there is no active composition.
     */
    void commitPreeditToItem(QObject* item);

    /**
     * Informs the engine about the current keyboard rectangle. This should be
     * called whenever the keyboard's geometry changes (e.g., during resizing
     * or repositioning).
     */
    Q_INVOKABLE void setKeyboardRectangle(const QRect& Rect);


    // --- Chinese (pinyin) property accessors -----------------------------------

    LanguageMode languageMode() const;

    bool hasComposition() const;

    QString preedit() const;

    QVariantList candidates() const;

    int highlightedIndex() const;

    int numCandidates() const;

    int pageSize() const;

    int pageNumber() const;

    bool isLastPage() const;

    QString selectKeys() const;

    QString schemaName() const;

    bool rimeReady() const;

signals:
    /** Emitted when the keyboard rectangle changes. */
    void keyboardRectangleChanged();

    /** Emitted when the animating property changes. */
    void animatingChanged();

    /** Emitted when the input mode changes. */
    void inputModeChanged();

    /** Emitted when the shift state changes. */
    void shiftStateChanged();

    /** Emitted when the symbol mode state changes. */
    void isSymbolModeChanged();

    /** Emitted when the auto-capitalization setting changes. */
    void isAutoCapitalizeChanged();
    /** Emitted when the language mode changes. */
    void languageModeChanged();
    /** Emitted when the pinyin composition state changes. */
    void hasCompositionChanged();
    /** Emitted when the preedit changes. */
    void preeditChanged();
    /** Emitted when the candidate list changes. */
    void candidatesChanged();
    /** Emitted when the highlighted candidate index changes. */
    void highlightedIndexChanged();
    /** Emitted when the number of candidates changes. */
    void numCandidatesChanged();
    /** Emitted when the page size changes. */
    void pageSizeChanged();
    /** Emitted when the visible candidate page changes. */
    void pageNumberChanged();
    /** Emitted when the last-page state changes. */
    void isLastPageChanged();
    /** Emitted when the candidate select keys change. */
    void selectKeysChanged();
    /** Emitted when the active schema name changes. */
    void schemaNameChanged();
    /** Emitted when the rime readiness state changes. */
    void rimeReadyChanged();

private:
    DeclarativeInputEnginePrivate* d;

    friend struct DeclarativeInputEnginePrivate;
    void refreshSnapshot();

private slots:
    /**
     * Internal slot called when an animation finishes.
     * Used to update the animating property accordingly.
     */
    void animatingFinished();
};
