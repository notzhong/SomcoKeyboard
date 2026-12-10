/**
 * \file RimeEngine.h
 *
 * \brief Thin wrapper around the librime (v1.5.3) C API used for the Chinese
 *      (pinyin) input mode.
 *
 * Process-wide singleton used by \c DeclarativeInputEngine. One instance plus
 * a single rime session that lives for the process lifetime. It is lazily
 * initialized on the first switch to Chinese.
 *
 * \note Key semantics (verified against the vendored 1.5.3):
 *       - a-z (lowercase)   -> compose pinyin
 *       - A-Z (uppercase)   -> ASCII pass-through (rime no-op)
 *       - 0-9               -> select candidate while composing, otherwise
 *                               insert as a plain digit
 *       - punctuation         -> full-width via DeclarativeInputEngine's map
 *       - SPACE               -> commit the selected candidate (if composing)
 *       - ENTER               -> commit (newline via commitText when idle)
 *       - BACKSPACE           -> drop last pinyin letter (resimulate; clears
 *                               the composition when it was the only letter)
 *                               or synthetic backspace when idle
 *       - ESCAPE              -> cancel the current composition
 *       - digits/BS/CR/ESC/TAB passed to process_key are no-ops, hence
 *       selection is driven explicitly via select_candidate_on_current_page
 *       (0-based displayed index, confirmed in the smoke tests).
 */

#pragma once

#include <rime_api.h>

#include <QList>
#include <QVariant>
#include <QString>

#include <memory>
#include <string>

class RimeEngine
{
public:
    /** A snapshot of the current composition + candidate menu. */
    struct Snapshot
    {
        bool composing = false;
        QString preedit;
        int highlighted = 0;
        int numCandidates = 0;
        int pageSize = 0;
        int pageNumber = 0;
        bool isLastPage = true;
        QString selectKeys;
        // Each element is a QVariantMap { "text": QString, "comment": QString }.
        QList<QVariant> candidates;
        QString schemaId;
        QString schemaName;
    };

    /**
     * @brief Process-wide singleton.
     */
    static RimeEngine& instance();

    /**
     * @brief One-time initialization. Must be called before any other use.
     *
     * Runs the mandatory librime lifecycle: setup -> initialize ->
     * start_maintenance -> join_maintenance_thread -> create_session, then
     * enables the schema's zh_simp simplifier so candidates are Simplified
     * Chinese (the bundled luna_pinyin schema defaults to Traditional).
     *
     * The shared data directory is resolved from (in order) the
     * SOMCO_RIME_DATA_DIR environment variable, the plugin's own directory,
     * the application directory and the Qt plugin directory. The per-user
     * data directory comes from QStandardPaths.
     *
     * @return true if a session was successfully created. A failed init can
     *         be retried once the data directory becomes available.
     */
    bool init();

    /** Returns true after a successful init(). */
    bool isInitialized() const;

    /** Feeds a single (ASCII) character into the pinyin buffer. */
    void processChar(char c);

    /**
     * @brief Commits the current composition.
     * @return the committed text, or an empty string when there was nothing
     *         to commit.
     */
    QString commit();

    /** Discards the current composition (Escape). */
    void cancel();

    /**
     * @brief Selects the candidate at the given 0-based displayed index on
     *        the current page and commits it.
     * @param pageIndex 0-based displayed index within the current page.
     * @return the committed text, or an empty string on error.
     */
    QString select(int pageIndex);

    /**
     * @brief Flips the candidate menu by \a delta pages.
     * @param delta -1 for the previous page, +1 for the next page.
     * @return true if rime accepted the paging key.
     *
     * Sends the X11 Page_Up / Page_Down keysyms, which librime's Selector
     * handles natively (src/rime/gear/selector.cc).
     */
    bool page(int delta);

    /**
     * @brief Clears the composition and re-simulates \a pinyin.
     *
     * Used for Backspace: drop the last letter of the pinyin buffer.
     */
    void resimulate(const QString& pinyin);

    /** Returns a copy of the current context (composition + candidate menu). */
    Snapshot snapshot() const;

    // Lightweight scalar/string getters (each calls snapshot() const).
    QString preedit() const;
    bool hasComposition() const;
    int highlightedIndex() const;
    int numCandidates() const;
    int pageSize() const;
    QString selectKeys() const;
    QList<QVariant> candidates() const;
    QString schemaId() const;
    QString schemaName() const;

    /**
     * @brief Releases the session and finalizes librime.
     *
     * Process-wide teardown. Safe to call multiple times.
     */
    void shutdown();

private:
    RimeEngine() = default;
    ~RimeEngine();
    RimeEngine(const RimeEngine&) = delete;
    RimeEngine& operator=(const RimeEngine&) = delete;

    RimeApi* m_api = nullptr;
    RimeSessionId m_session = 0;

    // Must stay alive for the process lifetime (librime stores the const char*
    // pointers from the traits struct).
    std::unique_ptr<rime_traits_t> m_traits;
    std::unique_ptr<std::string> m_appName;
    std::unique_ptr<std::string> m_sharedDir;
    std::unique_ptr<std::string> m_userDir;
};
