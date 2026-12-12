#pragma once

// What the game styles' readouts count. Every number comes from real typing
// in this input method, in this process: letters typed, words committed,
// committed characters deleted (Backspace with nothing being composed) and
// messages sent (Enter with nothing being composed). Nothing is stored or
// leaves the process; a new process starts every count afresh.

#include <windows.h>

#include <deque>
#include <string_view>
#include <vector>

namespace localpinyin {

class GameTally {
public:
    // A pinyin letter typed into the composition.
    void letter(ULONGLONG now);
    // Any other key the input method handled (a digit, Space, Backspace in
    // the composition…): it only counts toward typing speed.
    void key(ULONGLONG now);
    // A word committed: `index` is its place in the whole candidate list
    // (0 = the first candidate).
    void pick(std::wstring_view word, size_t index, ULONGLONG now);
    // A committed character deleted.
    void erase(ULONGLONG now);
    // The message sent.
    void send(ULONGLONG now);

    // Keys in the last `window_ms`, as keys per minute.
    [[nodiscard]] int keys_per_minute(ULONGLONG now, ULONGLONG window_ms) const;

    // The current message (since the last send).
    int message_number = 1;
    int message_chars = 0;
    int message_erased = 0;
    // Each word committed in this message, in characters; a deletion trims
    // the last one.
    std::vector<int> message_words;
    // Words committed in this message, and how many were the first candidate.
    int message_picks = 0;
    int message_first_picks = 0;
    // All words committed, and how many of them were the first candidate.
    int picks = 0;
    int first_picks = 0;
    // Committed words that were not the first candidate (the engine learns
    // them, so they come first next time).
    int promoted = 0;
    int chars = 0;

    // The styles' own scores, kept by the rules their readouts describe.
    int tape_frames = 0;          // 24 frames a second: 6 a letter, 24 a word
    int cash = 0;                 // +100 a letter, +500 a word, -100 a deletion; banked on send
    int ink = 0;                  // the special: +1 a character, ready at 30, spent on send
    int chips = 10, mult = 1, money = 0;
    int combo = 0, combo_points = 0;
    int streak = 0, rank = 1, rank_xp = 1200;
    int upload = 0, nodes = 0, traces = 0;

    // Whether `word` was committed from below the first place (the engine
    // learned it). Only hashes of the last 256 such words are kept.
    [[nodiscard]] bool learned(std::wstring_view word) const;

    void reset() { *this = GameTally{}; }

private:
    void stamp(ULONGLONG now);
    std::deque<ULONGLONG> keys_;
    std::deque<size_t> learned_;
};

// The process's tally: the text service feeds it, the candidate window reads it.
GameTally& game_tally() noexcept;

// The footprint of a committed word in a bag of 1x1 cells: 1 character 1x1,
// 2 2x1, 3 3x1, 4 2x2, 5-6 3x2, longer 4x2.
struct GameFootprint {
    int columns = 1;
    int rows = 1;
};
[[nodiscard]] GameFootprint game_footprint(int characters) noexcept;

// The bag: 7 columns by 4 rows. Each word of the message is placed at the
// first free spot (row by row) that fits it; `over` words did not fit.
struct GameBag {
    int used = 0;
    int over = 0;
    bool fits(GameFootprint footprint) const noexcept;
    bool cells[4][7] = {};
};
inline constexpr int kGameBagColumns = 7;
inline constexpr int kGameBagRows = 4;
[[nodiscard]] GameBag pack_game_bag(const std::vector<int>& words) noexcept;

}  // namespace localpinyin
