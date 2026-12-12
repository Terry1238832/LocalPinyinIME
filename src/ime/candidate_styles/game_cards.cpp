// Cards (出牌, board 07): a hand of cards on green felt. Each candidate is a
// cream card with its number as the rank in the corner and a small suit
// diamond under the word; the current card is lifted out of the hand, tilted
// and ringed in gold. The scoring line counts real typing: chips (5 a letter,
// 10 per character committed) times the multiplier (one more per committed
// word), banked as money on send. Motion is a card table's: the hand deals in
// with a little bounce, the chosen card lifts.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kFelt = hex(0x2C4A42);
constexpr COLORREF kFeltRim = hex(0x3C6157);
constexpr COLORREF kTable = hex(0x0E201B);
constexpr COLORREF kCard = hex(0xF4EBDD);
constexpr COLORREF kCardHover = hex(0xFFF7EA);
constexpr COLORREF kCardEdge = hex(0xB8AC98);
constexpr COLORREF kCardInk = hex(0x1E3A33);
constexpr COLORREF kRank = hex(0xE0453B);
constexpr COLORREF kGold = hex(0xF2B33D);
constexpr COLORREF kBlue = hex(0x009DFF);
constexpr COLORREF kRed = hex(0xFE5F55);
constexpr COLORREF kRedHover = hex(0xFF7A72);
constexpr COLORREF kRedEdge = hex(0xA33A33);
constexpr COLORREF kMuted = hex(0xA9BDB3);
constexpr COLORREF kSuits[] = {kBlue, kRed, kGold, kBlue, kRed};

}  // namespace

CandidateLayoutResult layout_game_cards(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameCards;
    spec.margin = 20;
    spec.header = 33;
    spec.header_pad = 14;
    spec.footer = 42;
    spec.pad_left = 14;
    spec.pad_right = 14;
    spec.pad_top = 14;
    spec.pad_bottom = 10;
    spec.chip_height = 70;
    spec.chip_min = 58;
    spec.gap = 8;
    spec.lead = 13;
    spec.number = 0;
    spec.trail = 13;
    spec.corner_x = 5;
    spec.corner_y = 3;
    spec.corner_w = 12;
    spec.corner_h = 15;
    spec.font = 20;
    spec.weight = FW_BLACK;
    spec.min_width = 450;
    spec.button = 28;
    spec.corner_radius = 14;
    return layout_row(input, spec);
}

RECT marker_game_cards(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_cards(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    const float radius = sc.f(14);

    // Appearing: up 10 px from 96%, bouncing.
    const float in = beat.opened ? bezier(0.3f, 1.6f, 0.5f, 1.0f, progress(beat.ms, 80.0f)) : 1.0f;
    canvas.push_transform(0, (panel.left + panel.right) / 2.0f, static_cast<float>(panel.bottom), 0.96f + 0.04f * in,
                          0.96f + 0.04f * in, 0, 0, sc.f(10) * (1.0f - in));

    canvas.rounded(offset(panel, 0, sc.px(6)), radius, kTable, kTable);
    canvas.rounded(panel, radius, kFelt, kFeltRim, sc.f(2));

    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(6), panel.right - sc.px(14), layout.query_rect.bottom};
    const int hand_w = label(canvas, sc, L"手牌 " + page_text(layout), head, kMuted, 18, FW_NORMAL, font::kVt323, kRight);
    const RECT pinyin_line{head.left, head.top, head.right - hand_w - sc.px(10), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 24, FW_NORMAL, L"VT323;track=6"),
          pinyin_line, kGold, 24, FW_NORMAL, L"VT323;track=6");

    // The hand; the chosen card is drawn last, on top.
    const float lift = game_focus_curve(CandidateStyle::GameCards, focus_progress(state));
    const float deal = beat.live() ? progress(beat.ms, 80.0f) : 1.0f;
    const float deal_out = 1.0f - (1.0f - deal) * (1.0f - deal);  // ease-out
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& item : layout.items) {
            const bool chosen = item.featured;
            if ((pass == 1) != chosen) continue;
            const bool hot = state.hovered == item.candidate_index || state.pressed == item.candidate_index;
            const RECT& b = item.bounds;
            const float cx = (b.left + b.right) / 2.0f, cy = (b.top + b.bottom) / 2.0f;
            float angle = 0.0f, rise = 0.0f;
            if (chosen) {
                angle = -2.0f * lift;
                rise = -sc.f(10) * lift;
            } else if (deal < 1.0f && beat.fresh(item.page_number - 1, item.display_text)) {
                angle = -3.0f * (1.0f - deal_out);
                rise = -sc.f(6) * (1.0f - deal_out);
            }
            canvas.push_transform(angle, cx, cy, 1, 1, 0, 0, rise);
            const float r = sc.f(8);
            if (chosen) {
                canvas.rounded(offset(b, 0, sc.px(10)), r, kTable, kTable);
                canvas.rounded(inflate(b, sc.px(3), sc.px(3)), r + sc.f(3), kGold, kGold);
            } else {
                canvas.rounded(offset(b, 0, sc.px(4)), r, kCardEdge, kCardEdge);
            }
            canvas.rounded(b, r, !chosen && hot ? kCardHover : kCard, !chosen && hot ? kCardHover : kCard);
            label(canvas, sc, std::to_wstring(item.page_number), item.number_bounds, kRank, 17, FW_NORMAL, font::kVt323);
            // The word with its suit under it, centered together.
            const int pip = sc.px(7);
            const int up = sc.px(4) + pip / 2 + sc.px(1);
            candidate_text(context, item, offset(item.text_bounds, 0, -up), kCardInk);
            const float py = cy - up + sc.f(10) + sc.f(4) + pip / 2.0f + sc.f(1);
            const float half = pip * 0.7071f;
            canvas.polygon({{cx, py - half}, {cx + half, py}, {cx, py + half}, {cx - half, py}},
                           kSuits[(item.page_number - 1) % 5]);
            canvas.pop_transform();
        }
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        RECT tall{rect.left, rect.top - sc.px(3), rect.right, rect.bottom + sc.px(3)};
        if (!enabled) canvas.push_layer({}, 0.3f);
        canvas.rounded(offset(tall, 0, sc.px(3)), sc.f(6), kRedEdge, kRedEdge);
        canvas.rounded(pressed ? offset(tall, 0, sc.px(2)) : tall, sc.f(6), hot ? kRedHover : kRed, hot ? kRedHover : kRed);
        label(canvas, sc, direction < 0 ? L"‹" : L"›", pressed ? offset(tall, 0, sc.px(2)) : tall, hex(0xFFFFFF), 22,
              FW_NORMAL, font::kVt323, kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kFelt, kMuted, kGold, kFeltRim, sc.f(6));

    // The scoring line.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    const RECT line{foot.left + sc.px(14), foot.top + sc.px(4), foot.right - sc.px(14), foot.bottom - sc.px(10)};
    const int mid = (line.top + line.bottom) / 2;
    const float pop = beat.live() && beat.ms < 120.0f ? 1.25f - 0.25f * bezier(0.3f, 1.6f, 0.5f, 1.0f, progress(beat.ms, 120.0f))
                                                      : 1.0f;
    int at = line.left;
    const auto tile = [&](const std::wstring& text, COLORREF fill, int min_w, UINT flags, float scale) {
        const int w = (std::max)(sc.px(static_cast<float>(min_w)), label_width(canvas, sc, text, 18, FW_NORMAL, font::kVt323)) +
                      sc.px(18);
        const RECT t{at, mid - sc.px(13), at + w, mid + sc.px(13)};
        if (scale != 1.0f) canvas.push_transform(0, (t.left + t.right) / 2.0f, (t.top + t.bottom) / 2.0f, scale);
        canvas.rounded(t, sc.f(6), fill, fill);
        label(canvas, sc, text, RECT{t.left + sc.px(9), t.top, t.right - sc.px(9), t.bottom}, hex(0xFFFFFF), 18, FW_NORMAL,
              font::kVt323, flags);
        if (scale != 1.0f) canvas.pop_transform();
        at = t.right + sc.px(8);
    };
    tile(std::to_wstring(tally.chips), kBlue, 44, kRight, pop);
    at += label(canvas, sc, L"×", RECT{at, line.top, line.right, line.bottom}, kCard, 18, FW_BOLD, font::kVt323) + sc.px(8);
    tile(std::to_wstring(tally.mult), kRed, 22, kCenter, 1.0f);
    at += sc.px(4);
    label(canvas, sc, L"= " + std::to_wstring(tally.chips * tally.mult), RECT{at, line.top, line.right, line.bottom}, kMuted,
          18, FW_NORMAL, font::kVt323);
    label(canvas, sc, L"$ " + std::to_wstring(tally.money), line, kGold, 18, FW_NORMAL, font::kVt323, kRight);
    canvas.pop_transform();
}

}  // namespace localpinyin::candidate_styles
