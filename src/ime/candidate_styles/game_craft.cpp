// Craft (字块合成, board 02): a crafting table in flat grey blocks. The pinyin
// letters fill a 3x3 crafting grid, consonants as grey cobble and vowels (with
// a following n or ng) as gold, so the syllables read at a glance; the arrow
// leads to the result slot holding the current choice. Candidates are item
// slots, sunk into the table; the current one gets a white frame. The bar
// below is experience: one level per 12 committed characters. Everything moves
// in whole pixels on 50 ms ticks.
#include "game_core.h"

#include <algorithm>
#include <cwctype>

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kTable = hex(0xC6C6C6);
constexpr COLORREF kSlot = hex(0x8B8B8B);
constexpr COLORREF kSlotHover = hex(0x9E9E9E);
constexpr COLORREF kDark = hex(0x373737);
constexpr COLORREF kWhite = hex(0xFFFFFF);
constexpr COLORREF kEdge = hex(0x555555);
constexpr COLORREF kOutline = hex(0x1F1F1F);
constexpr COLORREF kText = hex(0x3F3F3F);
constexpr COLORREF kShadow = hex(0x3F3F3F);
constexpr COLORREF kGold = hex(0xE8B92E);
constexpr COLORREF kGoldInk = hex(0x3A2A00);
constexpr COLORREF kGoldLight = hex(0xFFF1A8);
constexpr COLORREF kGoldDark = hex(0xB8860B);
constexpr COLORREF kCobble = hex(0x7D7D7D);
constexpr COLORREF kCobbleLight = hex(0x9A9A9A);
constexpr COLORREF kCobbleDark = hex(0x646464);
constexpr COLORREF kNumber = hex(0xFFD84A);
constexpr COLORREF kXp = hex(0x80FF20);
constexpr COLORREF kXpDark = hex(0x4FB010);

// The craft area left of the slots: insets, the grid, the arrow and the
// result slot (at least 52 wide), then a 3 px divider.
constexpr float kGrid = 3 * 20 + 2 * 2;
constexpr float kCraftFixed = 12 + kGrid + 6 + 22 + 6 + 10 + 3 + 6 + 4;

bool is_vowel(wchar_t ch) {
    ch = static_cast<wchar_t>(std::towlower(ch));
    return ch == L'a' || ch == L'e' || ch == L'i' || ch == L'o' || ch == L'u' || ch == L'v' || ch == 0xFC;
}

// Each letter of the pinyin: a final (vowel, and the n or ng after it) or not.
std::vector<std::pair<wchar_t, bool>> blocks(const std::wstring& query) {
    std::vector<std::pair<wchar_t, bool>> letters;
    for (const wchar_t ch : query)
        if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z')) letters.push_back({ch, false});
    for (size_t i = 0; i < letters.size(); ++i) {
        if (is_vowel(letters[i].first)) {
            letters[i].second = true;
            continue;
        }
        const wchar_t lower = static_cast<wchar_t>(std::towlower(letters[i].first));
        const bool after_vowel = i > 0 && letters[i - 1].second;
        const bool before_vowel = i + 1 < letters.size() && is_vowel(letters[i + 1].first);
        if (after_vowel && !before_vowel && (lower == L'n' || (lower == L'g' && i > 0 &&
            std::towlower(letters[i - 1].first) == L'n')))
            letters[i].second = true;
    }
    return letters;
}

// The result slot: the current word's width, 52 to 96 plan px.
int result_width(const CandidateLayoutInput& input, float s) {
    if (input.candidate_texts.empty()) return 52;
    const size_t chosen = (std::min)(input.selected_index, input.candidate_texts.size() - 1);
    int width = 0;
    const int font = static_cast<int>(20 * s + 0.5f);
    if (input.measure) width = input.measure(input.candidate_texts[chosen], font, FW_BOLD, CandidateFontFace::Ui);
    if (width <= 0) width = estimate_candidate_text_width_px(input.candidate_texts[chosen], font);
    return std::clamp(static_cast<int>(width / s + 0.5f) + 20, 52, 96);
}

void sunk(ModernRenderer& canvas, const RECT& rect, COLORREF fill, float width) {
    canvas.fill(rect, fill);
    bevel(canvas, rect, kDark, kWhite, width);
}

void shadowed(ModernRenderer& canvas, const Scale& sc, std::wstring_view text, const RECT& rect, COLORREF ink,
              COLORREF shadow, float size, int weight, std::wstring_view family, UINT flags, float drop) {
    const int d = (std::max)(1, sc.px(drop));
    label(canvas, sc, text, offset(rect, d, d), shadow, size, weight, family, flags);
    label(canvas, sc, text, rect, ink, size, weight, family, flags);
}

}  // namespace

CandidateLayoutResult layout_game_craft(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameCraft;
    spec.margin = 16;
    spec.header = 26;
    spec.header_pad = 12;
    spec.footer = 26;
    spec.min_width = 420;
    // The crafting area gives way when the screen leaves too little room
    // for the item slots beside it.
    const auto frame = candidate_layout::Frame::begin(input);
    const int work = frame ? frame->work_width() : 0;
    const float s = fit_scale(scale_for(input), work, spec.min_width, spec.margin);
    const float craft = kCraftFixed + static_cast<float>(result_width(input, s));
    const float room = work > 0 ? work / s - 2 * spec.margin : 1e6f;
    spec.pad_left = room >= craft + 300.0f ? craft : 10.0f;
    spec.pad_right = 10;
    spec.pad_top = 15;
    spec.pad_bottom = 15;
    spec.chip_height = 48;
    spec.chip_min = 48;
    spec.gap = 4;
    spec.lead = 13;
    spec.number = 0;
    spec.trail = 13;
    spec.corner_x = 4;
    spec.corner_y = 3;
    spec.corner_w = 12;
    spec.corner_h = 11;
    spec.button = 26;
    spec.button_gap = 2;
    return layout_row(input, spec);
}

RECT marker_game_craft(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_craft(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    // Appearing: one 50 ms tick 4 px low.
    const bool rising = beat.opened && beat.ms < 50.0f;
    if (rising) canvas.push_transform(0, 0, 0, 1, 1, 0, 0, sc.f(4));

    // The table: a 3 px dark outline, light and dark bevels.
    const int ring = sc.px(3);
    canvas.fill(inflate(panel, ring, ring), kOutline);
    canvas.fill(panel, kTable);
    bevel(canvas, panel, kWhite, kEdge, sc.f(3));

    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(7), pinyin.right, layout.query_rect.bottom};
    const std::wstring recipe = L"合成 3×3 · " + page_text(layout);
    const int recipe_w = label(canvas, sc, recipe, head, kEdge, 10, FW_NORMAL, font::kSilkscreen, kRight);
    const RECT pinyin_line{head.left, head.top, head.right - recipe_w - sc.px(12), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 15, FW_NORMAL, font::kSilkscreen),
          pinyin_line, kText, 15, FW_NORMAL, font::kSilkscreen);

    // The crafting grid: the last nine letters typed (it gives way on a narrow screen).
    const RECT& row = layout.candidate_area_rect;
    const int body_top = layout.query_rect.bottom;
    const int body_bottom = layout.footer_rect.top;
    if (row.left - panel.left > sc.px(100)) {
        const int cell = sc.px(20), cell_gap = sc.px(2);
        const int grid = cell * 3 + cell_gap * 2;
        const int grid_left = panel.left + sc.px(12);
        const int grid_top = (body_top + body_bottom) / 2 - grid / 2;
        const auto letters = blocks(state.query);
        const size_t first = letters.size() > 9 ? letters.size() - 9 : 0;
        for (size_t slot = 0; slot < 9; ++slot) {
            const int gx = grid_left + static_cast<int>(slot % 3) * (cell + cell_gap);
            const int gy = grid_top + static_cast<int>(slot / 3) * (cell + cell_gap);
            RECT c{gx, gy, gx + cell, gy + cell};
            sunk(canvas, c, kSlot, sc.f(2));
            const size_t index = first + slot;
            if (index >= letters.size()) continue;
            const bool final_part = letters[index].second;
            RECT block = inflate(c, -sc.px(2), -sc.px(2));
            // The newest block lands at half size for one tick.
            if (index + 1 == letters.size() && beat.live() && beat.ms < 50.0f) block = inflate(c, -cell / 4, -cell / 4);
            canvas.fill(block, final_part ? kGold : kCobble);
            const int dot = (std::max)(1, sc.px(4)), dot_h = final_part ? (std::max)(1, sc.px(2)) : dot;
            canvas.fill(RECT{c.left + sc.px(5), c.top + sc.px(5), c.left + sc.px(5) + dot, c.top + sc.px(5) + dot_h},
                        final_part ? kGoldLight : kCobbleLight);
            canvas.fill(RECT{c.left + sc.px(11), c.top + sc.px(final_part ? 13.0f : 11.0f), c.left + sc.px(11) + dot,
                             c.top + sc.px(final_part ? 13.0f : 11.0f) + dot_h}, final_part ? kGoldDark : kCobbleDark);
            const wchar_t ch[2] = {letters[index].first, 0};
            shadowed(canvas, sc, ch, c, final_part ? kGoldInk : kWhite, final_part ? kGoldLight : hex(0x2A2A2A), 10,
                     FW_NORMAL, font::kSilkscreen, kCenter, 1);
        }
        // The arrow, in whole 2 px blocks.
        const int ax = grid_left + grid + sc.px(6), ay = (body_top + body_bottom) / 2 - sc.px(8);
        const int u2 = (std::max)(1, sc.px(2));
        canvas.fill(RECT{ax, ay + 3 * u2, ax + 7 * u2, ay + 5 * u2}, kSlot);
        for (int i = 0; i < 4; ++i)
            canvas.fill(RECT{ax + (7 + i) * u2, ay + i * u2, ax + (8 + i) * u2, ay + (8 - i) * u2}, kSlot);
        // The result slot: the current choice.
        const int result_left = ax + sc.px(22) + sc.px(6);
        const int divider = row.left - sc.px(4) - sc.px(6) - sc.px(3);
        const RECT result{result_left, (body_top + body_bottom) / 2 - sc.px(26), divider - sc.px(10),
                          (body_top + body_bottom) / 2 + sc.px(26)};
        sunk(canvas, result, kSlot, sc.f(2));
        if (const CandidateItemLayout* chosen = candidate_paint::selected_item(layout))
            shadowed(canvas, sc, fit_head(canvas, sc, chosen->display_text, result.right - result.left - sc.px(10), 20, FW_BOLD,
                                          font::kYaHei), result, kWhite, kShadow, 20, FW_BOLD, font::kYaHei, kCenter, 2);
        canvas.fill(RECT{divider, body_top, divider + sc.px(3), body_bottom}, kSlot);
    }

    // The item slots.
    const float pop = beat.live() ? steps(1, progress(beat.ms, 50.0f)) : 1.0f;
    const float focus = game_focus_curve(CandidateStyle::GameCraft, focus_progress(state));
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = state.hovered == item.candidate_index || state.pressed == item.candidate_index;
        if (chosen) {
            // The frame: 3 px white, 2 px dark beyond it; it lands in two ticks.
            const int grow = focus < 1.0f ? sc.px(2) : 0;
            canvas.fill(inflate(item.bounds, sc.px(5) - grow, sc.px(5) - grow), kOutline);
            canvas.fill(inflate(item.bounds, sc.px(3) - grow, sc.px(3) - grow), kWhite);
        }
        canvas.fill(item.bounds, !chosen && hot ? kSlotHover : kSlot);
        bevel(canvas, item.bounds, kDark, kWhite, sc.f(chosen ? 3.0f : 2.0f));
        RECT text = item.text_bounds;
        const bool fresh = beat.fresh(item.page_number - 1, item.display_text);
        if (fresh && pop < 1.0f) {
            // New items pop in at three quarters for one tick.
            const int cx = (text.left + text.right) / 2;
            canvas.push_transform(0, static_cast<float>(cx), (text.top + text.bottom) / 2.0f, 0.75f);
        }
        const int d = (std::max)(1, sc.px(2));
        candidate_text(context, item, offset(text, d, d), kShadow);
        candidate_text(context, item, text, kWhite);
        if (fresh && pop < 1.0f) canvas.pop_transform();
        shadowed(canvas, sc, std::to_wstring(item.page_number), item.number_bounds, kNumber, kShadow, 9, FW_NORMAL,
                 font::kSilkscreen, kLeft, 1);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        if (!enabled) canvas.push_layer({}, 0.3f);
        canvas.fill(rect, hot || pressed ? kSlotHover : kSlot);
        bevel(canvas, rect, pressed ? kDark : kWhite, pressed ? kWhite : kDark, sc.f(2));
        label(canvas, sc, direction < 0 ? L"‹" : L"›", rect, kWhite, 14, FW_NORMAL, font::kSilkscreen, kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kTable, kText, kOutline, kSlotHover, 0.0f);

    // Experience: a level per 12 committed characters.
    const GameTally& tally = game_tally();
    const RECT& bar = layout.footer_rect;
    const RECT line{bar.left + sc.px(12), bar.top + sc.px(2), bar.right - sc.px(12), bar.bottom - sc.px(10)};
    const std::wstring level = std::to_wstring(tally.chars / 12);
    const int level_w = (std::max)(sc.px(12), label_width(canvas, sc, level, 14, FW_NORMAL, font::kSilkscreen));
    const RECT level_rect{line.left, line.top, line.left + level_w, line.bottom};
    for (const auto& d : {std::pair{1, 1}, std::pair{-1, -1}, std::pair{1, -1}, std::pair{-1, 1}})
        label(canvas, sc, level, offset(level_rect, d.first * (std::max)(1, sc.px(1)), d.second * (std::max)(1, sc.px(1))),
              kOutline, 14, FW_NORMAL, font::kSilkscreen, kCenter);
    label(canvas, sc, level, level_rect, kXp, 14, FW_NORMAL, font::kSilkscreen, kCenter);
    const std::wstring chars = L"本条 " + std::to_wstring(tally.message_chars) + L" 字";
    const std::wstring xp = std::to_wstring(tally.chars % 12) + L" / 12";
    const int chars_w = label_width(canvas, sc, chars, 10, FW_NORMAL, font::kSilkscreen);
    const int xp_w = label_width(canvas, sc, xp, 10, FW_NORMAL, font::kSilkscreen);
    label(canvas, sc, chars, RECT{line.right - chars_w, line.top, line.right, line.bottom}, kEdge, 10, FW_NORMAL,
          font::kSilkscreen);
    const int xp_right = line.right - chars_w - sc.px(10);
    label(canvas, sc, xp, RECT{xp_right - xp_w, line.top, xp_right, line.bottom}, kText, 10, FW_NORMAL, font::kSilkscreen);
    const int mid = (line.top + line.bottom) / 2;
    const RECT track{level_rect.right + sc.px(10), mid - sc.px(4), xp_right - xp_w - sc.px(10), mid + sc.px(4)};
    if (track.right > track.left) {
        canvas.fill(inflate(track, (std::max)(1, sc.px(1)), (std::max)(1, sc.px(1))), kOutline);
        const float share = (tally.chars % 12) / 12.0f;
        const int fill_right = track.left + static_cast<int>((track.right - track.left) * share);
        if (fill_right > track.left) {
            canvas.fill(RECT{track.left, track.top, fill_right, track.bottom}, kXp);
            canvas.fill(RECT{track.left, track.bottom - sc.px(3), fill_right, track.bottom}, kXpDark);
        }
    }
    if (rising) canvas.pop_transform();
}

}  // namespace localpinyin::candidate_styles
