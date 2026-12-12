#include "game_tally.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace localpinyin {
namespace {

// Speed looks back at most this far.
constexpr ULONGLONG kSpeedWindowMs = 10000;

int characters(std::wstring_view word) noexcept {
    int count = 0;
    for (const wchar_t ch : word)
        if (ch < 0xDC00 || ch > 0xDFFF) ++count;  // a surrogate pair is one character
    return count;
}

}  // namespace

void GameTally::stamp(ULONGLONG now) {
    keys_.push_back(now);
    while (!keys_.empty() && now - keys_.front() > kSpeedWindowMs) keys_.pop_front();
}

void GameTally::key(ULONGLONG now) {
    stamp(now);
}

void GameTally::letter(ULONGLONG now) {
    stamp(now);
    tape_frames += 6;
    cash += 100;
    chips += 5;
    const int multiplier = (std::min)(9, 1 + combo / 4);
    ++combo;
    combo_points += 25 * multiplier;
    upload = (std::min)(99, upload + 3);
}

void GameTally::pick(std::wstring_view word, size_t index, ULONGLONG now) {
    stamp(now);
    const int length = characters(word);
    if (length <= 0) return;
    message_chars += length;
    message_words.push_back(length);
    chars += length;
    ++picks;
    ++message_picks;
    if (index == 0) {
        ++first_picks;
        ++message_first_picks;
    } else {
        ++promoted;
        learned_.push_back(std::hash<std::wstring_view>{}(word));
        if (learned_.size() > 256) learned_.pop_front();
    }
    tape_frames += 24;
    cash += 500;
    ink = (std::min)(30, ink + length);
    ++mult;
    chips += length * 10;
    const int multiplier = (std::min)(9, 1 + combo / 4);
    ++combo;
    combo_points += 100 * multiplier;
    ++streak;
    rank_xp += 50 + (streak >= 3 ? 25 : 0);
    if (rank_xp >= 2000) {
        ++rank;
        rank_xp -= 800;
    }
    upload = (std::min)(99, upload + 8);
}

void GameTally::erase(ULONGLONG now) {
    stamp(now);
    ++message_erased;
    if (!message_words.empty() && --message_words.back() <= 0) message_words.pop_back();
    message_chars = (std::max)(0, message_chars - 1);
    cash = (std::max)(0, cash - 100);
    combo = 0;
    combo_points = 0;
    streak = 0;
    ++traces;
}

bool GameTally::learned(std::wstring_view word) const {
    const size_t hash = std::hash<std::wstring_view>{}(word);
    return std::find(learned_.begin(), learned_.end(), hash) != learned_.end();
}

void GameTally::send(ULONGLONG now) {
    stamp(now);
    rank_xp += 100 + streak * 20;
    if (rank_xp >= 2000) {
        ++rank;
        rank_xp -= 800;
    }
    if (ink >= 30) ink = 0;
    money += (std::max)(1, static_cast<int>(std::lround(chips * mult / 100.0)));
    chips = 10;
    mult = 1;
    cash = 0;
    combo = 0;
    combo_points = 0;
    upload = 0;
    ++nodes;
    ++message_number;
    message_chars = 0;
    message_erased = 0;
    message_words.clear();
    message_picks = 0;
    message_first_picks = 0;
}

int GameTally::keys_per_minute(ULONGLONG now, ULONGLONG window_ms) const {
    if (window_ms == 0) return 0;
    const auto recent = std::count_if(keys_.begin(), keys_.end(),
                                      [&](ULONGLONG at) { return now >= at && now - at < window_ms; });
    return static_cast<int>(std::lround(static_cast<double>(recent) * 60000.0 / static_cast<double>(window_ms)));
}

GameTally& game_tally() noexcept {
    static GameTally tally;
    return tally;
}

GameFootprint game_footprint(int length) noexcept {
    switch (length) {
        case 1: return {1, 1};
        case 2: return {2, 1};
        case 3: return {3, 1};
        case 4: return {2, 2};
        case 5:
        case 6: return {3, 2};
        default: return length <= 0 ? GameFootprint{1, 1} : GameFootprint{4, 2};
    }
}

bool GameBag::fits(GameFootprint footprint) const noexcept {
    for (int row = 0; row + footprint.rows <= kGameBagRows; ++row)
        for (int column = 0; column + footprint.columns <= kGameBagColumns; ++column) {
            bool free = true;
            for (int y = row; free && y < row + footprint.rows; ++y)
                for (int x = column; free && x < column + footprint.columns; ++x) free = !cells[y][x];
            if (free) return true;
        }
    return false;
}

GameBag pack_game_bag(const std::vector<int>& words) noexcept {
    GameBag bag;
    for (const int word : words) {
        const GameFootprint footprint = game_footprint(word);
        bool placed = false;
        for (int row = 0; !placed && row + footprint.rows <= kGameBagRows; ++row)
            for (int column = 0; !placed && column + footprint.columns <= kGameBagColumns; ++column) {
                bool free = true;
                for (int y = row; free && y < row + footprint.rows; ++y)
                    for (int x = column; free && x < column + footprint.columns; ++x) free = !bag.cells[y][x];
                if (!free) continue;
                for (int y = row; y < row + footprint.rows; ++y)
                    for (int x = column; x < column + footprint.columns; ++x) bag.cells[y][x] = true;
                bag.used += footprint.columns * footprint.rows;
                placed = true;
            }
        if (!placed) ++bag.over;
    }
    return bag;
}

}  // namespace localpinyin
