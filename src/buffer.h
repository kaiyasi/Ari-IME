// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kaiyasi
#ifndef ARI_IME_BUFFER_H
#define ARI_IME_BUFFER_H

#include <string>
#include <deque>
#include <unordered_map>
#include <utility>
#include <vector>

#include <fcitx-utils/key.h>

#include "layout.h"
#include "zhuyin.h"

// Result of feeding one key into the state machine, applied by the engine.
struct KeyResult {
    // Parameters carry an Arg suffix so they do not shadow the members
    // (-Wshadow); brace-initialization at every return site keeps working.
    KeyResult(bool handledArg = false, bool hasCommitArg = false,
              std::string commitTextArg = {}, bool updateUIArg = false,
              bool notifyModeArg = false, std::string notificationArg = {})
        : handled(handledArg), hasCommit(hasCommitArg),
          commitText(std::move(commitTextArg)), updateUI(updateUIArg),
          notifyMode(notifyModeArg), notification(std::move(notificationArg)) {}

    bool handled = false;      // If false, let the application handle the key.
    bool hasCommit = false;    // commitText should be committed to the client.
    std::string commitText;
    bool updateUI = false;     // Engine should refresh pre-edit + candidates.
    bool notifyMode = false;   // Engine should pop a transient 中/英 mode hint.
    std::string notification;  // Optional transient action result.
};

// Per-input-context state machine implementing ASUS-style simultaneous mixed
// input WITHOUT mode switching.
//
// English-first model: every raw key shows as itself in the pre-edit. Keys are
// only turned into Chinese once they actually form a complete, toned 注音
// syllable (e.g. "su" stays "su" until a tone arrives: "su3" -> 你). Nothing is
// ever auto-broken or committed mid-stream — the whole pre-edit (which may freely
// mix English and Chinese in any order, e.g. "acer螢幕") is held until the user
// presses Enter, the only key that commits to the application. Space is a 一聲
// for a pending bopomofo syllable, otherwise a literal space; it ends the current
// token but, like everything else, does not commit.
//
// To disambiguate the two regimes the state machine still tracks whether the
// current token is Chinese (greedily growing one syllable; a class collision
// flips it to English) or English (letters accumulate; only a tone peels the
// shortest trailing syllable off the tail, keeping brand names like "acer"
// intact).
//
// Layout of the pre-edit: a list of finalized cells_ (each one character, and
// each Chinese cell remembers its 注音 reading) followed by the live tail — the
// chewing run, then englishBuf_, then the in-progress raw syllable syl_. The
// live run gives chewing phrasing while contiguous Chinese is being typed; the
// moment English breaks it (or the user opens selection) the run is frozen into
// cells_. Because every Chinese cell keeps its reading, candidate re-selection
// works on ANY character in the string regardless of surrounding English: Down
// enters a selection mode whose cursor moves over the whole pre-edit.
//
// A forced pure-English mode (no 注音) is available as an optional layer over
// mixed input; text is still held in the pre-edit until Enter.
class Buffer {
public:
    KeyResult handleKey(const fcitx::Key &key);
    // Toggle forced pure-English mode while keeping any existing pre-edit.
    // The engine also uses this for its configurable, conflict-free shortcut.
    KeyResult toggleForcedEnglish();
    // Clear composition/candidates/caret state. User mode toggles such as
    // forced English persist until the user toggles them explicitly.
    void reset();

    // Insert clipboard / external text at the caret (Ctrl+V): drops in as literal
    // cells and leaves the caret right after them, so editing continues there.
    void pasteAtCaret(const std::string &text);

    // Reopen a short committed selection at its first Chinese character.
    // Literal graphemes remain editable cells around the Chinese runs.
    KeyResult beginReconversion(const std::string &text);

    std::string preeditText() const;
    std::vector<std::string> candidates() const;
    // Bopomofo symbols of the live pending (incomplete) syllable; empty when
    // nothing is pending or the engine is down. Tone keys are stripped, so
    // the hint shows the untoned body only.
    std::string pendingSyllableHint() const;
    // Read-only recommendation data for diagnostics and tests. The frontend
    // does not display it automatically; Down opens the real picker explicitly.
    std::vector<std::string> previewCandidates();
    // Select a candidate on the currently visible page. Used by UI candidate
    // activation (mouse/touch) so it shares the same path as number-key picking.
    KeyResult selectCandidate(int pageIndex);
    // Same as above, but reject a delayed UI activation when the candidate page
    // has changed since the frontend created the callback. This prevents a stale
    // click from selecting the same numeric slot on a newer page.
    KeyResult selectCandidate(int pageIndex, const std::string &expectedText);
    int candidatePage() const;
    int candidatePageCount() const;
    // Index (within the current candidate page) of the highlighted candidate,
    // or -1 when no candidate window is open.
    int highlight() const;
    // Character index in the pre-edit currently being selected, or -1 when no
    // candidate window is open. Lets the UI highlight just that one character.
    int selectionChar() const;
    // Character index where the pre-edit caret belongs, or -1 for the very end.
    // Tracks the selected cell while selecting and the insertion point while
    // typing mid-string, so the caret never jumps to the end during insertion.
    int caretChar() const;
    bool isEditing() const { return selecting_; }
    bool isPicking() const { return selecting_ && candOpen_; }

    // --- Configuration (driven by the fcitx5 addon config) ---
    // Ordinary punctuation stays literal regardless of surrounding language.
    // When this is on, punctuation is forced full-width without a modifier.
    bool setFullWidthPunct(bool on) {
        if (fullWidthPunct_ == on) {
            return false;
        }
        fullWidthPunct_ = on;
        return true;
    }
    bool setChinesePunctuationShortcut(
        ari_ime::ChinesePunctuationShortcut shortcut) {
        if (punctuationShortcut_ == shortcut) {
            return false;
        }
        punctuationShortcut_ = shortcut;
        return true;
    }
    bool setSpaceCandidateMode(bool on) {
        if (spaceCandidateMode_ == on) {
            return false;
        }
        spaceCandidateMode_ = on;
        return true;
    }
    // ←/→ inside the candidate window: step to the neighbouring character, or
    // page through the focused character's candidates.
    bool setCandidateArrowKeys(ari_ime::CandidateArrowKeys keys) {
        if (candidateArrowKeys_ == keys) {
            return false;
        }
        candidateArrowKeys_ = keys;
        return true;
    }
    // ↑ on a literal character: fold it into a Chinese character, or replace
    // just that key with its Bopomofo symbol.
    bool setLiteralKeyReinterpret(ari_ime::LiteralKeyReinterpret how) {
        if (literalKeyReinterpret_ == how) {
            return false;
        }
        literalKeyReinterpret_ = how;
        return true;
    }
    // Where the caret lands after a candidate is chosen.
    bool setCaretAfterPick(ari_ime::CaretAfterPick where) {
        if (caretAfterPick_ == where) {
            return false;
        }
        caretAfterPick_ = where;
        return true;
    }
    bool setKeyboardLayout(ari_ime::KeyboardLayout layout);
    // The frontend disables learning for password and other sensitive fields.
    void setLearningAllowed(bool allowed) {
        learningAllowed_ = allowed && ari_ime::autoLearnEnabled();
        zhuyin_.setLearningAllowed(learningAllowed_);
        if (!learningAllowed_) {
            recentCommit_.clear();
        }
    }

    // Forced pure-English mode; lets the engine show the current 中/英 mode hint.
    bool isForcedEnglish() const { return forcedEnglish_; }
    bool isFullWidthPunct() const { return fullWidthPunct_; }
    // False when the 注音 engine failed to load; the engine degrades to
    // plain-English passthrough and the frontend can warn the user once.
    bool engineReady() const { return zhuyin_.ok(); }
    ari_ime::KeyboardLayout keyboardLayout() const { return layout_; }

private:
    enum class Token { Chinese, English };

    // One display unit of the pre-edit. Chinese cells remember the 注音 reading
    // that produced them, so any character — wherever it sits in the string and
    // whatever English surrounds it — can later be re-opened for candidate
    // re-selection. English cells hold one literal character (reading unused),
    // while punctuation cells can use Ari's dedicated symbol candidate list.
    struct Cell {
        bool chinese = false;
        std::string text;    // the displayed character (one codepoint)
        std::string reading; // canonical 注音 keys; trailing ' ' marks 一聲
        std::string typed{}; // keys as actually typed, in input order (may be
                             // out of canonical order); empty = use reading
        bool locked = false; // the user explicitly picked this character; pin it
                             // (as a single) whenever the run is re-fed, so it
                             // survives later picks elsewhere in the run.
        int selectionGroup = 0; // non-zero cells were picked together as one
                                // explicit word/phrase learning event.
        bool restoredRaw = false; // explicitly restored through the candidate list
        bool contextuallyRanked = false;
    };

    struct SelectionUndo {
        std::vector<Cell> cells;
        int nextSelectionGroup = 1;
    };

    // --- Typing path ---
    KeyResult handleAuto(const fcitx::Key &key);
    // `literal` keys (e.g. numeric-keypad digits) are never interpreted as 注音;
    // they break any pending syllable and go straight into the English tail.
    KeyResult handleChar(char c, bool literal = false);
    KeyResult handleLiteralChar(char c);
    // Feed a complete, canonicalised syllable body into the live chewing run,
    // extending it so chewing's phrasing spans contiguous Chinese. English in
    // front of it freezes the old run first, preserving order. `typed` carries
    // the keys as actually typed (may differ in order from `body`).
    void integrateSyllable(const std::string &body, const std::string &typed);
    // Abandon the current 注音 hypothesis WITHOUT committing: the in-progress
    // syllable plus `trailing` become the live English tail after the run.
    KeyResult flipToEnglish(char trailing, bool markInvalidPrefix = false);
    // While in an English token, a tone key may complete a trailing 注音
    // syllable (e.g. "acer" + "u/6" -> acer螢). Peel it off when the remaining
    // prefix is empty or a real English word, so English typing isn't hijacked.
    bool tryPeelEnglish(char tone, KeyResult &out);
    bool tryPeelEnglishTone1(KeyResult &out);
    KeyResult handleSpace();
    KeyResult handleEnter();
    std::string preferredLiteral() const;
    std::string compositionText() const;
    std::string rankedRunText() const;
    const std::vector<std::string> &contextAlternatives(const std::string &reading) const;
    KeyResult handleBackspace();
    KeyResult handleDelete();
    // On commit, learn every accepted Chinese run once, then give explicitly
    // selected words/phrases extra passes plus a small surrounding-context pass.
    // This keeps unchanged text as weak positive evidence while deliberate
    // corrections adapt substantially faster.
    void learnFromCells();
    bool learnRange(int start, int end, int passes);

    // --- Freezing the live tail (run / English / syllable) into cells_ ---
    void freezeRun();        // live chewing run -> Chinese cells (with readings)
    void freezeEnglish();    // englishBuf_ -> English cells
    void freezeSyllable();   // raw syl_ -> English cells
    void freezeAll();        // all three, in order
    void moveAutoCommit();   // pull chewing's auto-committed front chars into cells_
    bool cellLooksLiteralish(const Cell &cell) const;
    int literalContextBiasAt(int idx) const;

    // One re-selection candidate. For a Chinese candidate, `startOffset`,
    // `down` and `idx` say how to re-pick it from a freshly-fed run: park at the
    // interval start, press Down `down` times (0 = the longest phrase interval),
    // then choose global index `idx` within it. `down == -2` is an Ari punctuation
    // candidate and is applied directly to the focused cell; `down == -1` remains
    // the raw-key recovery entry.
    struct SelCand {
        std::string text;
        std::string display;
        int down = 0;
        int idx = 0;
        int startOffset = 0; // offset within the loaded run where this starts
        int order = 0;
    };
    int candidateScore(const SelCand &cand) const;
    void rankSelCands();

    // --- Editing mode: a caret over cells_ with two sub-states ---
    // Caret mode (candOpen_ == false): the caret sits BETWEEN characters; arrows
    // move it, printable keys (digits included) insert as ordinary input, ↓/↑
    // open the candidate window to re-pick the character right of the caret
    // (or the last character when the caret is at the end).
    // Picking mode (candOpen_ == true): the classic candidate window over one
    // cell; ↑↓ navigate, number keys pick, Esc returns to caret mode.
    // Freeze + enter caret mode. Callers that are opening a known whole phrase
    // (for example reconversion) may start at its first cell; normal navigation
    // keeps the existing end-of-preedit behavior.
    KeyResult enterSelection(const fcitx::Key &key, bool startAtBeginning = false);
    KeyResult handleSelecting(const fcitx::Key &key);
    KeyResult handleCaret(const fcitx::Key &key);    // caret mode dispatch
    KeyResult handlePicking(const fcitx::Key &key);  // candidate-window dispatch
    // Open the candidate window to re-pick the cell at `cell` (or, for an English
    // cell on ↑, reinterpret it back into 注音). Enters picking mode.
    KeyResult openCandidatesAt(int cell, bool reinterpret);
    void loadCellCandidates();              // build phrase+single candidates here
    void buildPunctuationCandidates();      // build Ari's symbol candidates here
    void appendSymbolKeyPunctuationCandidates();
    // Feed the contiguous Chinese run [start..end] into chewing and park the
    // cursor on character `offset`. Returns the run length.
    int feedRun(int start, int end, int offset);
    // After a fresh feed, chewing shows its own default conversion. Re-pick the
    // cells' chosen text as single-character choices so the user's earlier picks
    // are restored and locked. With onlyLocked the pass touches just the cells the
    // user explicitly picked (used when re-opening selection, so other characters
    // keep their phrase candidates); otherwise it forces every differing cell
    // (used before commit so autoLearn records exactly the displayed text).
    void relockRun(int start, int end, bool onlyLocked);
    // The maximal contiguous Chinese run of cells containing `idx`.
    void chineseRunAround(int idx, int &start, int &end) const;
    // Choose chewing candidate `globalIdx` (chewing's choose is page-relative, so
    // page there first). Assumes the candidate window is at the right interval.
    void chooseGlobalCandidate(int globalIdx);
    // Collect chewing's candidates at the cursor — longest phrase interval first,
    // down to single characters — into selCands_.
    void buildSelCands();
    int visibleCandidateCount() const;
    // Write chewing's current buffer back over the run's cell texts.
    void applyRunToCells();
    KeyResult moveSelCursor(int delta);     // step to the adjacent cell
    KeyResult moveCaretByPhrase(int direction);
    std::vector<int> phraseBoundaries();
    KeyResult pickCandidate(int pageIndex); // pick a candidate on the current page
    // Close the candidate window after a completed pick and stay in caret mode
    // with the caret parked at cell index `caret` — the cell just after the text
    // the pick rewrote. Correction is a mid-string operation, so by default the
    // caret stays where the user was working instead of snapping back to the
    // end; CaretAfterPick::EndOfText restores the append-at-end behavior.
    void finishPickAt(int caret);
    // Move `delta` candidate pages. `wrap` cycles past either end (what ←/→ do
    // under CandidateArrowKeys::ChangePage, matching libchewing's own window
    // and ↓/↑ here); PageUp/PageDown pass false and stop at the ends.
    KeyResult changeCandidatePage(int delta, bool wrap);
    KeyResult forgetHighlightedCandidate();
    void rememberSelectionUndo();
    void clearSelectionUndo();
    KeyResult undoSelection();
    // Type while selecting: leave selection and resume the NORMAL typing path
    // right at the cursor cell. Everything from the cursor onward is parked in
    // tail_ so the keystroke (and whatever follows) composes exactly as it would
    // at the end of the line — 注音 auto-splitting, candidates, English — only
    // the result lands before the parked tail, which reconnects on commit /
    // re-selection. This is the mid-string insertion point. `pos` is the cell
    // index to insert before.
    KeyResult beginInsert(int pos, const fcitx::Key &key);
    // Fold the live typing tail into cells_, then re-append the parked tail_,
    // reuniting the pre-edit into one cells_ list (used before commit and before
    // re-entering selection).
    void mergeTail();
    // ↑ on an English cell: gather this cell plus the next few cells' raw keys
    // and, if they form a 注音 syllable, merge them into one Chinese cell and
    // open its candidates — recovering "catsu3" -> cat + 你 when the syllable's
    // 聲母 was wrongly absorbed into the English run.
    KeyResult reinterpretFromCell();
    // ↑ under LiteralKeyReinterpret::BopomofoSymbol: replace the single literal
    // 注音 key at `cell` with the symbol it stands for (1 -> ㄅ), as ordinary
    // text. Deliberately does NOT resume composition — the symbol is a finished
    // character and the next keystroke continues after it.
    KeyResult showBopomofoForCell(int cell);
    // ↑ on a Chinese cell: explode it back into its raw 注音 keys as English
    // cells (你 -> s u 3), for when the literal keys were what was wanted.
    KeyResult revertCellToEnglish();
    void exitSelection();

    bool forcedEnglish_ = false;
    bool fullWidthPunct_ = false;
    ari_ime::ChinesePunctuationShortcut punctuationShortcut_ =
        ari_ime::ChinesePunctuationShortcut::ControlShift;
    bool spaceCandidateMode_ = false;
    ari_ime::CandidateArrowKeys candidateArrowKeys_ =
        ari_ime::CandidateArrowKeys::MoveCursor;
    ari_ime::CaretAfterPick caretAfterPick_ =
        ari_ime::CaretAfterPick::NextCharacter;
    ari_ime::LiteralKeyReinterpret literalKeyReinterpret_ =
        ari_ime::LiteralKeyReinterpret::Syllable;
    bool learningAllowed_ = ari_ime::autoLearnEnabled();
    ari_ime::KeyboardLayout layout_ = ari_ime::KeyboardLayout::Default;
    Token token_ = Token::Chinese;
    std::vector<Cell> cells_;             // finalized pre-edit, before the live tail
    std::vector<Cell> tail_;              // cells parked AFTER the live tail while
                                          // inserting mid-string; empty otherwise
    std::vector<std::string> runReadings_; // readings parallel to the live run chars
    std::vector<std::string> runTyped_;    // keys as typed, parallel to runReadings_;
                                           // empty entries fall back to readings
    std::string englishBuf_;             // live English tail, after the chewing run
    // A one-key leading ASCII fragment from a failed 注音 hypothesis. If the
    // rest of the buffer later forms a complete Chinese syllable, that key may
    // be discarded as an accidental prefix. Longer failed hypotheses are kept
    // unless the duplicate-key path below can prove a one-key removal.
    std::size_t invalidPrefixLength_ = 0;
    // Length of the first failed raw hypothesis, including the key that broke
    // it. When that failure was caused by a repeated key, one occurrence in
    // this short prefix may be removed if the resulting body converts.
    std::size_t invalidSequenceLength_ = 0;
    char duplicateKey_ = 0;
    std::string syl_;                    // raw keys of the in-progress 注音 syllable
    bool selecting_ = false;             // editing mode active (caret or picking)
    bool candOpen_ = false;              // picking mode: candidate window is open
    int caretPos_ = 0;                   // caret BETWEEN cells, range [0, size]
    int selCursor_ = 0;                  // index into cells_ being re-selected
    int selRunStart_ = 0;                // contiguous Chinese run under the cursor
    int selRunEnd_ = 0;                  // (inclusive)
    bool runLoaded_ = false;             // zhuyin_ holds [start..end] with its locks
    int nextSelectionGroup_ = 1;         // groups phrase picks for weighted learning
    std::vector<SelectionUndo> selectionUndo_; // recent candidate choices only
    std::vector<SelCand> selCands_;      // merged phrase+single candidate list
    int selPage_ = 0;                    // page (of 9) within selCands_
    int highlight_ = 0;                  // highlighted candidate within the page
    // Readings from text Ari has already composed in this input context. They
    // make the common reconversion path immediate; unknown external text falls
    // back to the bounded libchewing reverse lookup. Insertion order is kept
    // so eviction is FIFO rather than an arbitrary unordered_map element.
    std::unordered_map<std::string, std::string> knownReadings_;
    std::deque<std::string> knownReadingsOrder_;
    std::vector<Cell> recentCommit_; // latest short commit in this context only
    Zhuyin zhuyin_;                      // live Chinese run; scratch while selecting
};

#endif // ARI_IME_BUFFER_H
