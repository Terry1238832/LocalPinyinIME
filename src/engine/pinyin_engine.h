#pragma once

#include "candidate.h"
#include "candidate_ranker.h"
#include "dictionary.h"
#include "user_learning.h"
#include "context_model.h"
#include "word_model.h"
#include "neural_model.h"
#include "phrase_counts.h"
#include "custom_phrases.h"
#include "continuation_model.h"
#include "domain_lexicon.h"
#include "english_terms.h"
#include "input_options.h"

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <vector>

namespace localpinyin {

struct LanguageScores;

class PinyinEngine {
public:
    PinyinEngine();
    explicit PinyinEngine(DictionaryLoadMode dictionary_load_mode);

    bool load_dictionary(const std::wstring& path);
    bool load_dictionary_resource_directory(const std::wstring& directory,
                                            const std::wstring& user_lexicon_path = L"",
                                            UserLexiconCreateMode create_mode = UserLexiconCreateMode::CreateIfMissing);
    bool load_context_model(const std::wstring& path);
    bool load_continuation_model(const std::wstring& path);
    // English words and abbreviations for Chinese-English mixed input.
    bool load_english_terms(const std::wstring& path);
    // Calibration only (LocalPinyinImeEval --weights): replaces the sentence
    // decoding weights for every engine in the process. The IME never calls it.
    static bool set_evaluation_weights(const std::wstring& spec);
    // Fuzzy pinyin, spelling correction, mixed input, double pinyin and the
    // usage scenes; a changed choice of scenes loads their word packs.
    void set_input_options(const EngineInputOptions& options) noexcept;
    [[nodiscard]] const EngineInputOptions& input_options() const noexcept { return options_; }
    [[nodiscard]] std::vector<Candidate> predict(const std::wstring& preceding_text,
                                               size_t limit = kMaxCandidateCount) const;
    // Candidates for the typed keys (full pinyin, or double pinyin keys when
    // that scheme is on). A prefix candidate's consumed_pinyin counts typed
    // characters, whatever the scheme. With full pinyin, v and a sum, number
    // or date gives the typing tools' results instead (v55+15 → 70), and the
    // user's phrases (输入习惯) and sj/rq/xq (time, date, weekday) join in.
    [[nodiscard]] static bool is_tool_input(const std::wstring& typed);
    [[nodiscard]] std::vector<Candidate> lookup(const std::wstring& typed,
                                               const std::wstring& preceding_text = L"") const;
    // Candidates to page to after `shown` (what lookup gave): the other words
    // reading the whole input, then the words and characters of its first
    // syllables, longest reading first, so a rare homophone (第 10 个以后的单字)
    // can still be chosen. None repeats `shown`; `shown` plus these is at most
    // kMaxListedCandidates. Prefix choices carry consumed_pinyin like lookup's.
    [[nodiscard]] std::vector<Candidate> more_candidates(const std::wstring& typed,
                                                        const std::vector<Candidate>& shown) const;
    UserLexiconRefreshResult refresh_user_lexicon_if_needed(bool composition_active);
    // One short step of preparing indexes that would otherwise stall the
    // first keystroke of each initial; false once nothing is left to prepare.
    bool warm_up_step() const;
    // Typed pinyin with syllable separators for display, e.g. nihaoshij ->
    // ni'hao'shi'j. Typed apostrophes are kept; unparseable text is unchanged.
    [[nodiscard]] static std::wstring display_pinyin(const std::wstring& typed);
    // The typed keys as the candidate window shows them under the current
    // options: double pinyin as full pinyin, English terms set apart by spaces
    // (wo'yong python xie'dai'ma).
    [[nodiscard]] std::wstring display_input(const std::wstring& typed) const;
    void learn(const std::wstring& typed, const std::wstring& selected_word);
    // A committed candidate: `offered_first` when it was already the first
    // choice. Accepting the first choice teaches nothing new, and remembering
    // it would put it first in every other context too (他 after 她说 as
    // well), so it only refreshes a choice that was learned before.
    // `preceding_text`: the committed text before it, for the contextual record.
    void learn(const std::wstring& typed, const std::wstring& selected_word, bool offered_first,
               const std::wstring& preceding_text = L"");
    // 造词: a phrase the user built by choosing its pieces one after another
    // (量 + 甲 + 成 for liang, jia, cheng) is remembered for the whole typed
    // pinyin, unless the engine would already offer it first there. Returns
    // whether it was learned.
    bool learn_phrase(const std::wstring& typed, const std::wstring& phrase, const std::wstring& preceding_text = L"");
    // Ctrl+Delete on a candidate: forgets every learned choice of exactly this
    // text; when there is none, the learned phrases making up most of it (a
    // sentence put together from one). Returns how many were forgotten.
    size_t forget(const std::wstring& text);

private:
    void open_learning(const std::wstring& user_lexicon_path);
    // The user's phrases for the whole typed key: first, or second when
    // another candidate there was chosen since the phrase last was.
    void place_phrases(const std::wstring& pinyin, std::vector<Candidate>& ranked) const;
    // Emoji used from the tool panel, third for their names (latest first).
    void place_emoji(const std::wstring& pinyin, std::vector<Candidate>& ranked) const;
    void rebuild_context_model(const std::wstring& context_path);
    void refresh_learning() const;
    [[nodiscard]] std::vector<Candidate> lookup_pinyin(const std::wstring& pinyin, const std::wstring& preceding_text,
                                                      const EngineInputOptions& options) const;
    // Dictionary words for a complete key, with the chosen scenes applied.
    [[nodiscard]] const std::vector<Candidate>& characters_for_initial(const std::wstring& initial) const;
    [[nodiscard]] std::vector<Candidate> words_for(const std::wstring& pinyin) const;
    // The typed keys as full pinyin (the same text unless double pinyin is on).
    [[nodiscard]] std::wstring full_pinyin(const std::wstring& typed) const;
    Dictionary dictionary_;
    CandidateRanker ranker_;
    mutable UserLearning learning_;
    mutable CustomPhrases phrases_;
    mutable CustomPhrases emoji_;
    mutable ContextModel context_model_;
    WordModel word_model_;
    NeuralModel neural_model_;
    // Lexicon words newer than the language models' text (recent_words_zh.tsv).
    std::unordered_set<std::wstring> recent_words_;
    PhraseCounts phrase_counts_;
    InitialPhrases initial_phrases_;
    // Common characters by initial (w, zh), for sentences typed as initials.
    mutable std::unordered_map<std::wstring, std::vector<Candidate>> initial_characters_;
    mutable ContinuationModel continuation_model_;
    mutable size_t learning_revision_ = static_cast<size_t>(-1);
    // The previous keystroke's sentence lattice: typing one more letter
    // leaves every position more than a syllable before it unchanged, so
    // those are reused (see decode()). Anything that changes how input
    // reads bumps the epoch and discards it.
    struct DecodeCache;
    mutable std::shared_ptr<DecodeCache> decode_cache_;
    mutable std::shared_ptr<DecodeCache> initials_cache_;
    mutable std::shared_ptr<DecodeCache> slip_cache_;
    // The lattices of the sentences last read with a slip undone where the
    // input stops reading (lookup_pinyin): the next keystroke brings the same
    // corrections one letter longer.
    mutable std::vector<std::shared_ptr<DecodeCache>> correction_caches_;
    // Character-model scores already computed, kept while the model and the
    // learned choices stay the same (see pinyin_engine.cpp).
    mutable std::shared_ptr<LanguageScores> language_scores_;
    size_t decode_epoch_ = 0;
    std::wstring context_path_;
    EnglishTerms english_;
    EngineInputOptions options_;
    // dictionary/domains next to the loaded dictionary.
    std::wstring domain_directory_;
    DomainLexicon domains_;
};

}  // namespace localpinyin
