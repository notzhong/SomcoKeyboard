# Glossary

Terms for the Chinese input method work on branch `chinese`.

**Input mode** — EN and ZH. EN is the current behavior (one synthetic `QKeyEvent` per key press). ZH routes keys through rime; EN bypasses rime entirely.

**Mode toggle** — the `LanguageKey.qml` key; switches EN↔ZH (Round 1 decision).

**Composition** — rime's in-progress pinyin string, not yet committed. Shown to the user as the preedit.

**Preedit** — the live pinyin buffer (`context.composition.preedit`); shown as marked text in the focused field.

**Candidate** — one word/character option for the current pinyin (e.g. `wo` → 我, 喔, 窝…); listed in the candidate strip.

**Candidate strip** — the inline row at the top of the keyboard showing the current rime page; the keyboard grows by the strip height while composing.

**Commit** — converting the composition (selected, or first if none) into real text inserted into the focused item.

**Punctuator** — rime's punctuation module; in ZH mode ASCII punctuation is converted to full-width Chinese (`,`→`，`, `.`→`。`).

**Schema** — a rime input scheme (dictionary+behavior config). `luna_pinyin` is the default schema; `cangjie5` ships in the data dir but is not used initially.

**Rime session** — the C-API per-connection state object (`create_session` → `process_key`/`get_context`/`commit_composition` → `destroy_session`). One instance + one session per process.

**Key encoding** — the vendored librime 1.5.3 build's `process_key(keycode, mask)` takes **ASCII character codes**, not XKB keycodes (verified: 97–122 = a–z compose; 65–90 = A–Z ASCII pass-through; ASCII punctuation → Chinese punct).

**Data dirs** — rime traits: `shared_data_dir` = dict/schema files (vendored `librime/share/rime-data`, installed next to the plugin); `user_data_dir` = per-user config/state (QStandardPaths user app-data dir).

**C API** — the C language API in `rime_api.h` (via `rime_get_api()`), as opposed to `rime-levers_api.h` (C++ levers API). The C API is the chosen integration path.

**Candidate popup** — new UI element above the keyboard (modeled on `AlternativeKeysPopup.qml`) listing rime candidates; click or digits 1–9 / arrow keys to navigate; Enter/Space to commit.

**Synthetic event** — the existing input mechanism: `InputEngine.virtualKeyClick()` synthesizes `Qt::Key`/text `QKeyEvent`s delivered to `QGuiApplication::focusObject()`. EN mode = all keys synthetic; ZH mode = rime decides, then synthetic events inject the result.
