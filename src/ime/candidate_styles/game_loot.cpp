// Loot (撤离背包, board 09): a dark tactical inventory with an orange edge.
// Each candidate is an item: its key tag, the word, and below it the grid
// footprint the word would take (one cell a character, up to 4x2) in the
// colour of its rarity. The header says whether the current word still fits.
// The backpack bar packs this message's committed words into a 7x4 grid: cells
// used, and when it is full, what no longer fits; Enter (send) is the
// extraction that empties it. Motion is a scope's: stepped fades and a lock-on
// ring that closes in on the current item.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPanel = hex(0x141917);
constexpr COLORREF kOrange = hex(0xFF8A1F);
constexpr COLORREF kOrangeLight = hex(0xFFB066);
constexpr COLORREF kRule = hex(0x2F3836);
constexpr COLORREF kText = hex(0xD8D4C8);
constexpr COLORREF kMuted = hex(0x8F978C);
constexpr COLORREF kTagEdge = hex(0x6F7A6C);
constexpr COLORREF kTrack = hex(0x2B3230);
constexpr COLORREF kTrackEdge = hex(0x3A4441);
constexpr COLORREF kGood = hex(0x9CC06A);
constexpr COLORREF kFull = hex(0xFF5A3C);
constexpr COLORREF kDark = hex(0x141719);

struct Rarity {
    COLORREF fill, line;
};

Rarity rarity(int area) {
    switch (area) {
        case 1: return {hex(0x34393B), hex(0xA7AEB0)};
        case 2: return {hex(0x2C4224), hex(0x86C553)};
        case 3: return {hex(0x213A55), hex(0x4E9BE0)};
        case 4: return {hex(0x36274F), hex(0xA77BE6)};
        case 6: return {hex(0x45361A), hex(0xE0A83A)};
        default: return {hex(0x4A1E1B), hex(0xE5553F)};
    }
}

int characters(const std::wstring& text) {
    int count = 0;
    for (const wchar_t ch : text)
        if (!IS_LOW_SURROGATE(ch)) ++count;
    return count;
}

// A footprint `fp` with its top-left at (x, y): 7 px cells with grid lines.
void footprint(ModernRenderer& canvas, const Scale& sc, float x, float y, GameFootprint fp) {
    const Rarity r = rarity(fp.columns * fp.rows);
    const float cell = sc.f(7);
    const RECT area = box(x, y, x + cell * fp.columns, y + cell * fp.rows);
    canvas.fill(area, r.fill);
    const float line = (std::max)(1.0f, sc.f(1));
    for (int c = 1; c <= fp.columns; ++c)
        canvas.fill(box(x + cell * c - line, y, x + cell * c, y + cell * fp.rows), r.line);
    for (int row = 1; row <= fp.rows; ++row)
        canvas.fill(box(x, y + cell * row - line, x + cell * fp.columns, y + cell * row), r.line);
    frame(canvas, area, r.line, line);
}

}  // namespace

CandidateLayoutResult layout_game_loot(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameLoot;
    spec.margin = 30;
    spec.header = 31;
    spec.header_pad = 12;
    spec.footer = 30;
    spec.pad_left = 10;
    spec.pad_right = 10;
    spec.pad_top = 6;
    spec.pad_bottom = 8;
    spec.chip_height = 52;
    spec.gap = 4;
    spec.lead = 11;
    spec.number = 14;
    spec.number_gap = 6;
    spec.trail = 11;
    spec.min_width = 440;
    spec.button = 24;
    return layout_row(input, spec);
}

RECT marker_game_loot(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_loot(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;

    // Appearing: four 20 ms steps, 0, .3, .6, .8.
    float fade = 1.0f;
    if (beat.opened && beat.ms < 80.0f) fade = beat.ms < 20.0f ? 0.0f : beat.ms < 40.0f ? 0.3f : beat.ms < 60.0f ? 0.6f : 0.8f;
    if (fade < 1.0f) canvas.push_layer({}, fade);

    canvas.rounded_fill(panel, 0.0f, kPanel, 0.96f);
    frame(canvas, panel, blend(kPanel, kOrange, 0.4f), (std::max)(1.0f, sc.f(1)));

    const GameTally& tally = game_tally();
    const GameBag bag = pack_game_bag(tally.message_words);
    const CandidateItemLayout* current = candidate_paint::selected_item(layout);
    const GameFootprint want = game_footprint(current ? characters(current->display_text) : 1);
    const bool ok = bag.fits(want);
    const bool full = bag.over > 0 || !ok || bag.used >= kGameBagColumns * kGameBagRows;
    const bool blink = beat.live() && beat.ms < 50.0f;  // footprints blink once on a refresh

    // The header: the pinyin, and on the right the current word's footprint.
    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(2), panel.right - sc.px(12), layout.query_rect.bottom - sc.px(1)};
    const std::wstring_view red_hat = L"Red Hat Mono;track=6";
    const int text_w = label_width(canvas, sc, state.query, 15, FW_MEDIUM, red_hat);
    const std::wstring fit = std::to_wstring(want.columns) + L"×" + std::to_wstring(want.rows) +
                             (ok ? L" · 放得下" : L" · 放不下");
    int right = head.right;
    const int fit_w = label_width(canvas, sc, fit, 11, FW_MEDIUM, font::kRedHatMono);
    label(canvas, sc, fit, RECT{right - fit_w, head.top, right, head.bottom}, ok ? kGood : kFull, 11, FW_MEDIUM,
          font::kRedHatMono);
    right -= fit_w + sc.px(7);
    if (current) {
        const float w = sc.f(7) * want.columns, h = sc.f(7) * want.rows;
        if (!blink) footprint(canvas, sc, right - w, (head.top + head.bottom) / 2.0f - h / 2.0f, want);
        right -= static_cast<int>(w) + sc.px(7);
    }
    const std::wstring chosen_word = L"选中占格";
    const int chosen_w = label_width(canvas, sc, chosen_word, 11, FW_MEDIUM, font::kRedHatMono);
    if (right - chosen_w - sc.px(10) - pinyin.left >= (std::min)(text_w, sc.px(160))) {
        label(canvas, sc, chosen_word, RECT{right - chosen_w, head.top, right, head.bottom}, kMuted, 11, FW_MEDIUM,
              font::kRedHatMono);
        right -= chosen_w;
    }
    const RECT pinyin_line{head.left, head.top, right - sc.px(10), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 15, FW_MEDIUM, red_hat),
          pinyin_line, kOrange, 15, FW_MEDIUM, red_hat);
    canvas.fill(RECT{panel.left, layout.query_rect.bottom - (std::max)(1, sc.px(1)), panel.right, layout.query_rect.bottom},
                kRule);

    // The items.
    const float lock = game_focus_curve(CandidateStyle::GameLoot, focus_progress(state));
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        const RECT& b = item.bounds;
        if (chosen) {
            canvas.rounded_fill(b, 0.0f, kOrange, 0.1f);
            corner_ticks(canvas, b, sc.f(8), sc.f(2), 0.0f, kOrange);
            if (lock < 1.0f) {
                const int out = sc.px(12 - 6 * lock);
                frame(canvas, inflate(b, out, out), kOrange, (std::max)(1.0f, sc.f(1)));
            }
        } else if (hot) {
            canvas.rounded_fill(b, 0.0f, hex(0xFFFFFF), 0.04f);
        }
        // The key tag and the word share the upper line; the footprint is below.
        const int up = sc.px(10);
        const RECT tag = offset(item.number_bounds, 0, -up);
        const int tag_mid = (tag.top + tag.bottom) / 2;
        const RECT tag_box{tag.left, tag_mid - sc.px(7), tag.right, tag_mid + sc.px(7)};
        if (chosen) canvas.fill(tag_box, kOrange);
        else frame(canvas, tag_box, kTagEdge, (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, std::to_wstring(item.page_number), tag_box, chosen ? kDark : kMuted, 10, FW_MEDIUM,
              font::kRedHatMono, kCenter);
        candidate_text(context, item, offset(item.text_bounds, 0, -up), chosen ? kOrangeLight : kText);
        if (!blink)
            footprint(canvas, sc, static_cast<float>(item.number_bounds.left), (b.top + b.bottom) / 2.0f + sc.f(5.5f),
                      game_footprint(characters(item.display_text)));
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        const RECT tall{rect.left + sc.px(2), rect.top - sc.px(1), rect.right - sc.px(2), rect.bottom + sc.px(1)};
        if (!enabled) canvas.push_layer({}, 0.3f);
        if (hot || pressed) canvas.rounded_fill(tall, 0.0f, kOrange, 0.13f);
        frame(canvas, tall, kTrackEdge, (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, direction < 0 ? L"‹" : L"›", tall, kOrange, 22, FW_SEMIBOLD, font::kTeko, kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kPanel, kMuted, kOrange, blend(kPanel, kOrange, 0.13f), 0.0f);

    // The backpack bar.
    const RECT& foot = layout.footer_rect;
    canvas.fill(RECT{foot.left, foot.top, foot.right, foot.top + (std::max)(1, sc.px(1))}, kRule);
    const RECT line{foot.left + sc.px(12), foot.top + sc.px(3), foot.right - sc.px(12), foot.bottom - sc.px(4)};
    const int mid = (line.top + line.bottom) / 2;
    int at = line.left;
    at += label(canvas, sc, L"背包", RECT{at, line.top, line.right, line.bottom}, kMuted, 11, FW_MEDIUM,
                font::kRedHatMono) + sc.px(10);
    const std::wstring extract = bag.over > 0 ? L"+" + std::to_wstring(bag.over) + L" 件没装下 · Enter 撤离"
                                 : full ? L"快满了 · Enter 撤离" : L"Enter = 撤离";
    const std::wstring used = std::to_wstring(bag.used) + L"/28 格";
    const int extract_w = (std::max)(sc.px(150), label_width(canvas, sc, extract, 11, FW_MEDIUM, font::kRedHatMono));
    const int used_w = label_width(canvas, sc, used, 11, FW_MEDIUM, font::kRedHatMono);
    label(canvas, sc, extract, line, full ? kOrange : kMuted, 11, FW_MEDIUM, font::kRedHatMono, kRight);
    const int used_right = line.right - extract_w - sc.px(10);
    label(canvas, sc, used, RECT{used_right - used_w, line.top, used_right, line.bottom}, full ? kFull : kText, 11, FW_MEDIUM,
          font::kRedHatMono);
    const RECT track{at, mid - sc.px(4), used_right - used_w - sc.px(10), mid + sc.px(4)};
    if (track.right > track.left) {
        canvas.fill(track, kTrack);
        const int fill_right = track.left + (track.right - track.left) * (std::min)(28, bag.used) / 28;
        if (fill_right > track.left) canvas.fill(RECT{track.left, track.top, fill_right, track.bottom}, full ? kFull : kGood);
        frame(canvas, track, kTrackEdge, (std::max)(1.0f, sc.f(1)));
    }

    if (fade < 1.0f) canvas.pop_layer();
}

}  // namespace localpinyin::candidate_styles
