// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kaiyasi
#ifndef ARI_IME_ZHUYIN_H
#define ARI_IME_ZHUYIN_H

#include <string>
#include <unordered_map>
#include <deque>
#include <unordered_set>
#include <utility>
#include <vector>

#include "layout.h"
#include "user_data.h"

struct ChewingContext;

// One portable entry in libchewing's personal phrase dictionary. The reading
// is libchewing's canonical Unicode Bopomofo sequence (for example ㄋㄧˇ),
// rather than a layout-specific key sequence; keeping it alongside the phrase
// lets the command-line dictionary tool move learned mappings without copying
// a version-specific binary dictionary file.
struct UserPhrase {
    std::string phrase;
    std::string reading;
};

// Thin RAII wrapper around a libchewing context, configured from the current
// keyboard layout. The engine feeds raw QWERTY keys; chewing maps them to
// bopomofo via that layout and performs candidate lookup, intelligent phrasing
// and automatic per-user learning.
class Zhuyin {
public:
    Zhuyin();
    ~Zhuyin();

    Zhuyin(const Zhuyin &) = delete;
    Zhuyin &operator=(const Zhuyin &) = delete;

    // False when the libchewing context failed to initialise (missing system
    // dictionary, etc.). The engine should then degrade to plain-English
    // passthrough instead of silently swallowing keys.
    bool ok() const { return ctx_ != nullptr; }

    // Clear all internal buffers but keep settings + learned user dictionary.
    void resetAll();
    void setKeyboardLayout(ari_ime::KeyboardLayout layout);
    // Apply the current field/settings policy to libchewing's own learner.
    void setLearningAllowed(bool allowed);

    // Feed a single raw key (a printable ASCII character, e.g. 's', 'u', '3').
    void feedKey(char c);

    // Reset, then feed every key in the sequence. Use to (re)interpret a whole
    // English buffer as bopomofo, e.g. "su3" -> ㄋㄧˇ.
    void feedSequence(const std::string &keys);

    // True when chewing has converted bopomofo into Chinese characters sitting
    // in the pre-edit buffer (i.e. a complete syllable was formed).
    bool hasConverted() const;
    // True when there is a pending (incomplete) bopomofo syllable.
    bool hasBopomofo() const;
    bool hasAnything() const { return hasConverted() || hasBopomofo(); }

    // Converted characters followed by any pending bopomofo, for pre-edit
    // display (e.g. "你" or "ㄋㄧ").
    std::string preedit() const;

    // Pending (not yet converted) bopomofo symbols only.
    // Empty when nothing is pending; never includes converted text.
    std::string bopomofoString() const;

    // --- Key forwarding (中文模式 / 注音優先): drive chewing directly. ---
    void handleDefault(int key); // printable ASCII -> bopomofo / selection
    void handleSpace();
    void handleEnter();
    void handleEsc();
    void handleBackspace();
    void handleDelete();
    void handleUp();
    void handleDown();
    void handleLeft();
    void handleRight();
    void handleHome();
    void handleEnd();

    // Whether the last forwarded keystroke was absorbed / ignored by chewing.
    // When ignored, the engine should let the application handle the key.
    bool absorbed() const;
    bool ignored() const;

    // Candidate selection window control.
    bool openCandidates();
    void closeCandidates();
    int candidateCount() const;
    std::string candidate(int index) const;
    void chooseCandidate(int index);
    // Candidates on chewing's current page only (≤ candPerPage), so number keys
    // 1-9 line up with what chewing will select.
    std::vector<std::string> pageCandidates() const;

    // Remove every personal-dictionary reading for an exact phrase. Built-in
    // dictionary entries are unaffected. Returns the number removed, or -1.
    int forgetUserPhrase(const std::string &phrase);
    // Enumerate personal phrase mappings. An empty result means there are no
    // entries or that the engine could not enumerate them.
    std::vector<UserPhrase> userPhrases();
    // Add one personal phrase mapping. Returns the number added, 0 when the
    // mapping already exists, or -1 on failure.
    int addUserPhrase(const std::string &phrase, const std::string &reading);
    // Persist a phrase that the user explicitly selected in the current
    // composition. This records Ari's preference without confusing it with
    // libchewing's broad learned-frequency dictionary.
    bool rememberPreferredPhrase(const std::string &phrase);
    bool prefersPhrase(const std::string &phrase) const;
    bool rememberLiteral(const std::string &text);
    bool prefersLiteral(const std::string &text) const;
    // Apply explicit/imported preferences when an older libchewing build does
    // not rank user phrases ahead of its built-in dictionary. This is a no-op
    // on libchewing >= 0.10, which handles that precedence natively.
    int promoteUserPhrases();
    // Phrase segments recognized in the current pre-edit, as [from, to)
    // character offsets. Used for Ctrl+Arrow navigation.
    std::vector<std::pair<int, int>> phraseIntervals();

    // Current edit-cursor position (in characters) within the converted buffer.
    int cursorPos() const;

    // Reverse-lookup one raw reading per grapheme in a short selected text.
    // Empty entries mean that libchewing has no candidate for that character;
    // callers must treat the result as an all-or-nothing operation.
    std::vector<std::string> readingsForText(const std::string &text);

    // Pagination info / control for a manually-highlighted candidate cursor.
    int candPerPage() const;
    int candCurrentPage() const;
    int candTotalPage() const;
    void nextPage();
    void prevPage();

    // Drop the pending (incomplete) bopomofo syllable, keeping converted chars.
    void cleanBopomofo();

    // Force whatever is in the pre-edit buffer into the commit buffer.
    void forceCommitPreedit();

    bool hasCommit() const;
    // Returns the committed string and acknowledges chewing's output buffers.
    std::string takeCommit();

private:
    // Load Ari's explicit/imported phrase preferences once per context. The
    // cache is separate from libchewing's broad learned dictionary.
    bool loadUserPhraseCache();

    ChewingContext *ctx_ = nullptr;
    bool learningAllowed_ = true;
    ari_ime::KeyboardLayout layout_ = ari_ime::currentKeyboardLayout();
    bool userPhraseCacheLoaded_ = false;
    std::unordered_set<std::string> userPhraseTexts_;
    // On legacy libchewing, only sidecar entries that also exist in the
    // library's personal dictionary may be promoted. This prevents stale or
    // hand-written sidecar text from overriding the normal language model.
    std::unordered_set<std::string> userPhraseMappings_;
    // External committed text may need a bounded reverse lookup. Cache the
    // first valid reading per character so repeated reconversion stays quick;
    // readings learned from Ari's own cells are kept separately in Buffer.
    // Insertion order is kept so eviction is FIFO.
    std::unordered_map<std::string, std::string> reverseReadings_;
    std::deque<std::string> reverseReadingsOrder_;
};

#endif // ARI_IME_ZHUYIN_H
