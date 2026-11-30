// SPDX-License-Identifier: LicenseRef-KYL-Open-1.0
// Copyright (C) 2026 Kaiyasi
#ifndef ARI_IME_CONSTANTS_H
#define ARI_IME_CONSTANTS_H

namespace ari_ime {

// Candidates shown per page. Must stay in sync across three places: chewing's
// candPerPage, the UI candidate list page size / selection keys, and the
// selection-mode paging math in Buffer.
inline constexpr int kCandPerPage = 9;

// libchewing's active composition window. Keep a reasonably long sentence in
// the contextual model before older characters are auto-committed internally;
// every scratch replay must stay within this size or its cursor offsets no
// longer line up with Buffer cells. 32 is below libchewing's portable maximum
// while giving noticeably more context than the historical 20-character value.
inline constexpr int kMaxCompositionChars = 32;

// Upper bound on the number of syllables in one phrase interval. Used as a loop
// guard when descending chewing's phrase intervals (longest phrase down to
// single characters).
inline constexpr int kMaxSyllables = 8;

} // namespace ari_ime

#endif // ARI_IME_CONSTANTS_H
