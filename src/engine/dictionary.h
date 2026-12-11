#pragma once

#include "candidate.h"
#include "user_lexicon.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace localpinyin {

enum class DictionaryLoadMode {
    LoadDefaultResource,
    Empty
};

struct DictionaryStats {
    size_t source_rows = 0;
    size_t comment_rows = 0;
    size_t blank_rows = 0;
    size_t duplicate_rows = 0;
    size_t invalid_rows = 0;
    size_t valid_entries = 0;
};

struct DictionaryLayerStats {
    std::wstring layer_name;
    DictionaryStats stats;
    bool loaded = false;
    bool missing = false;
    bool created = false;
};

struct UserLexiconRefreshResult {
    bool checked = false;
    bool changed = false;
    bool skipped_active_composition = false;
    bool reloaded = false;
    bool failed = false;
    UserLexiconStats stats;
};

enum class UserLexiconCreateMode {
    CreateIfMissing,
    DoNotCreate
};

class Dictionary {
    friend class ContextModel;
    friend class ContinuationModel;
public:
    Dictionary();
    explicit Dictionary(DictionaryLoadMode mode);

    void clear();
    bool load_from_default_resource();
    bool load_from_resource_directory(const std::wstring& directory);
    bool load_from_resource_directory(const std::wstring& directory, const std::wstring& user_lexicon_path);
    bool load_from_layered_files(const std::wstring& core_path,
                                 const std::wstring& local_core_path,
                                 const std::wstring& user_lexicon_path,
                                 UserLexiconCreateMode create_mode = UserLexiconCreateMode::CreateIfMissing,
                                 const std::wstring& standard_path = L"");
    bool load_from_json_file(const std::wstring& path);
    bool load_from_tsv_file(const std::wstring& path);
    [[nodiscard]] std::vector<Candidate> lookup(const std::wstring& pinyin) const;
    [[nodiscard]] std::vector<Candidate> lookup_abbreviation(const std::wstring& initials) const;
    [[nodiscard]] std::vector<Candidate> lookup_completion(const std::wstring& prefix,
                                                          bool final_syllable_only = false) const;
    // Builds the completion index of one more initial (it is otherwise built
    // the first time a key starting with that letter is completed, which
    // takes tens of milliseconds per letter). False once every letter is built.
    bool warm_prediction_index_step() const;
    [[nodiscard]] bool reading_matches_boundaries(const std::wstring& pinyin, const std::wstring& word,
                                                  const std::vector<size_t>& boundaries) const;
    [[nodiscard]] static bool is_syllable(const std::wstring& pinyin);
    // True when `pinyin` begins (or is) a legal syllable, e.g. zh, shu, xia.
    [[nodiscard]] static bool is_syllable_prefix(const std::wstring& pinyin);
    // Keys `input` spells from `offset`, longest first; only those of at
    // least `shortest` letters when given.
    [[nodiscard]] std::vector<std::wstring> matching_pinyins_at(const std::wstring& input, size_t offset, size_t shortest = 1) const;
    // Keys reachable from `offset` when typed syllables stand for their fuzzy
    // partners (fuzzy_pinyin.h), as (key, typed length). Only keys that use at
    // least one partner; matching_pinyins_at finds the literal ones. Typed
    // apostrophes (`boundaries`) are respected.
    [[nodiscard]] std::vector<std::pair<std::wstring, size_t>> fuzzy_matches_at(
        const std::wstring& input, size_t offset, const std::vector<size_t>& boundaries, unsigned mask) const;
    // Keys reachable from `offset` when exactly one keystroke slip (typo_
    // correction.h: a key doubled, missed, swapped or its neighbour hit) is
    // undone inside them, as (key, typed length, slip cost). Letters missing
    // after the last typed one do not count: that is a syllable being typed;
    // nor does an extra last letter, but a doubled consonant. Only keys
    // ending at or after `first_end` that have a word at least
    // `min_frequency` common; no typed apostrophes. The slip's own letters
    // are input[slip_begin, slip_end).
    struct SlipMatch {
        std::wstring key;
        size_t length = 0;
        int cost = 0;
        size_t slip_begin = 0;
        size_t slip_end = 0;
    };
    [[nodiscard]] std::vector<SlipMatch> slip_matches_at(const std::wstring& input, size_t offset, size_t first_end = 0,
                                                        int min_frequency = 0) const;
    [[nodiscard]] bool has_key_with_prefix(const std::wstring& prefix) const;
    // A cheap existence test before copying a key's candidates.
    [[nodiscard]] bool has_key(const std::wstring& pinyin) const { return entries_.contains(pinyin); }
    UserLexiconRefreshResult refresh_user_lexicon_if_changed(bool composition_active);
    [[nodiscard]] size_t entry_count() const noexcept;
    [[nodiscard]] const DictionaryStats& stats() const noexcept { return stats_; }
    [[nodiscard]] const std::vector<DictionaryLayerStats>& layer_stats() const noexcept { return layer_stats_; }
    [[nodiscard]] const std::vector<std::wstring>& layer_log_messages() const noexcept { return layer_log_messages_; }
    [[nodiscard]] bool using_fallback() const noexcept { return using_fallback_; }
    [[nodiscard]] const std::wstring& loaded_resource_path() const noexcept { return loaded_resource_path_; }
    [[nodiscard]] static std::wstring default_resource_path();
    [[nodiscard]] static std::wstring default_local_core_resource_path();
    [[nodiscard]] static std::wstring default_user_lexicon_path();

private:
    enum class EntryAddMode {
        KeepExisting,
        ReplaceExisting,
        ReferenceFrequency
    };

    void load_minimal_fallback();
    bool user_lexicon_file_changed() const;
    void remember_user_lexicon_write_time();
    void revert_user_lexicon_entries();
    bool add_user_lexicon_entry(const UserLexiconEntry& entry, DictionaryStats& layer_stats);
    bool load_user_lexicon_layer(const std::wstring& path,
                                 DictionaryLayerStats& layer,
                                 bool create_if_missing);
    void recompute_stats_from_layers();
    bool load_tsv_file_into(const std::wstring& path,
                            DictionaryStats& layer_stats,
                            EntryAddMode mode);
    DictionaryLayerStats load_layer(const std::wstring& layer_name,
                                    const std::wstring& path,
                                    EntryAddMode mode,
                                    bool required,
                                    bool create_if_missing);
    bool add_entry(const std::wstring& pinyin,
                   const std::wstring& word,
                   int base_frequency,
                   EntryAddMode mode = EntryAddMode::KeepExisting);
    void add_entry(const std::wstring& pinyin, const std::vector<std::wstring>& words);
    struct PredictionPartition {
        std::vector<std::wstring> sorted_keys;
        std::unordered_map<std::wstring, std::vector<std::wstring>> short_prefix_index;
    };
    const PredictionPartition& rebuild_prediction_index(wchar_t first_letter) const;
    struct PredictionReading {
        size_t character_count = 0;
        size_t final_syllable_begin = 0;
        std::wstring initials;
    };
    const PredictionReading& prediction_reading(const std::wstring& key, size_t character_count) const;
    // Abbreviation lookup by one letter per character; with `tokens`, each
    // syllable must also begin with its token (zh, ch, sh).
    std::vector<Candidate> lookup_abbreviation_letters(const std::wstring& initials,
                                                       const std::vector<std::wstring>* tokens) const;

    std::unordered_map<std::wstring, std::vector<Candidate>> entries_;
    size_t max_key_length_ = 0;
    mutable bool prediction_index_dirty_ = true;
    mutable std::unordered_map<wchar_t, PredictionPartition> prediction_partitions_;
    mutable std::unordered_map<std::wstring, std::vector<std::wstring>> initials_index_;
    mutable std::unordered_map<std::wstring, std::vector<PredictionReading>> prediction_readings_;
    size_t entry_count_ = 0;
    DictionaryStats stats_;
    std::vector<DictionaryLayerStats> layer_stats_;
    std::vector<std::wstring> layer_log_messages_;
    bool using_fallback_ = false;
    std::wstring loaded_resource_path_;
    struct UserLexiconOverlay {
        std::wstring pinyin;
        std::wstring word;
        bool had_previous = false;
        int previous_score = 0;
        int previous_decoding_frequency = 0;
        bool previous_user_lexicon_entry = false;
    };
    std::wstring user_lexicon_path_;
    std::vector<UserLexiconOverlay> user_lexicon_overlays_;
    std::filesystem::file_time_type user_lexicon_write_time_{};
    bool has_user_lexicon_write_time_ = false;
};

}  // namespace localpinyin
