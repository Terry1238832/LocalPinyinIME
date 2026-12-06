#pragma once

#include <cstddef>
#include <string>
#include <algorithm>
#include <limits>

namespace localpinyin {

// The first page: what the engine ranks with every model (and what the
// evaluation counts as "top nine").
inline constexpr size_t kMaxCandidateCount = 9;
// Everything that can be paged to after it (PinyinEngine::more_candidates):
// the input's other whole words, then the first syllable's words and characters.
inline constexpr size_t kMaxListedCandidates = 99;

struct Candidate {
    std::wstring text;
    int base_score = 0;
    int user_frequency = 0;
    int exact_match_bonus = 0;
    int complete_segmentation_bonus = 0;
    int segmentation_penalty = 0;
    // Zero consumes the entire composition. Prefix candidates specify a raw
    // character count (including apostrophes) so the TSF host retains the rest.
    size_t consumed_pinyin = 0;
    // Reference unigram prior used by sentence decoding; the visible default
    // word order remains governed by the project/user base_score.
    int decoding_frequency = 0;
    // Explicit personal dictionary provenance, including built-in overrides.
    bool is_user_lexicon_entry = false;
    // A spelling correction of the typed keys (a keyboard slip), not a
    // reading of them; fuzzy pinyin readings are ordinary readings.
    bool correction = false;
    // A word of a usage scene the user chose (常用场景).
    bool domain = false;
    // Sentences: characters (bit i: text[i], first 64) inside a word of the
    // recent list that the character model scored up to its floor; the
    // neural model scores them no lower than its own floor either.
    unsigned long long floored = 0;

    [[nodiscard]] int total_score() const noexcept {
        const long long score = static_cast<long long>(base_score) + user_frequency + exact_match_bonus + complete_segmentation_bonus - segmentation_penalty;
        return static_cast<int>(std::clamp(score, static_cast<long long>(std::numeric_limits<int>::min()), static_cast<long long>(std::numeric_limits<int>::max())));
    }
};

}  // namespace localpinyin
