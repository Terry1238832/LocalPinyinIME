// Prime (黄金时段, board 04): a live game-show scoreboard. A black on-air bar
// carries the pinyin on a slanted red label, a blinking LIVE dot and the round
// (page). Candidates are pale pills with white number discs; the current one
// turns black with a gold disc. The prize bar counts this message's real
// typing: +100 a letter, +500 a committed word, -100 a deletion, banked on
// send; the vault fills 8% a committed character. The right of the bar is a
// sponsor slot left for the skin's author. Motion is a quick, soft broadcast
// ease: the board rises in, never bounces.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kWhite = hex(0xFFFFFF);
constexpr COLORREF kBlack = hex(0x111111);
constexpr COLORREF kRed = hex(0xD90F36);
constexpr COLORREF kGold = hex(0xFFC21A);
constexpr COLORREF kLive = hex(0xFF3B5C);
constexpr COLORREF kPill = hex(0xF4F2EC);
constexpr COLORREF kPillHover = hex(0xE9E5DA);
constexpr COLORREF kRule = hex(0xEEEAE1);
constexpr COLORREF kEdge = hex(0xE3DFD5);
constexpr COLORREF kText = hex(0x5E5B55);
constexpr COLORREF kSponsor = hex(0x8E8A82);
constexpr COLORREF kButtonHover = hex(0x2E2E2E);

std::wstring money(int value) {
    std::wstring digits = std::to_wstring((std::max)(0, value));
    for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) digits.insert(static_cast<size_t>(at), L",");
    return digits;
}

}  // namespace

CandidateLayoutResult layout_game_prime(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GamePrime;
    spec.margin = 22;
    spec.header = 34;
    spec.header_pad = 30;
    spec.footer = 34;
    spec.pad_left = 10;
    spec.pad_right = 10;
    spec.pad_top = 9;
    spec.pad_bottom = 9;
    spec.chip_height = 40;
    spec.gap = 6;
    spec.lead = 6;
    spec.number = 22;
    spec.number_gap = 8;
    spec.trail = 13;
    spec.min_width = 430;
    spec.button = 30;
    spec.corner_radius = 14;
    return layout_row(input, spec);
}

RECT marker_game_prime(const CandidateLayoutResult&, std::optional<size_t>) {
    return RECT{};
}

void paint_game_prime(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    const float radius = sc.f(14);
    // Appearing: rising 6 px and fading in over 80 ms.
    const float rise = beat.opened ? bezier(0.16f, 1.0f, 0.3f, 1.0f, progress(beat.ms, 80.0f)) : 1.0f;
    if (rise < 1.0f) {
        canvas.push_layer({}, rise);
        canvas.push_transform(0, 0, 0, 1, 1, 0, 0, sc.f(6) * (1.0f - rise));
    }

    canvas.rounded(inflate(panel, (std::max)(1, sc.px(1)), (std::max)(1, sc.px(1))), radius + sc.f(1), kEdge, kEdge);
    canvas.rounded(panel, radius, kWhite, kWhite);
    // The on-air bar: black, rounded on top only.
    const RECT bar{panel.left, panel.top, panel.right, layout.query_rect.bottom};
    canvas.push_layer(rect_points(bar));
    canvas.rounded(RECT{bar.left, bar.top, bar.right, bar.bottom + sc.px(20)}, radius, kBlack, kBlack);
    canvas.pop_layer();

    // The round on the right; LIVE beside the label while there is room; the
    // label takes the rest, keeping a long pinyin's end.
    const std::wstring_view anton = L"Anton;track=6";
    const int round_w = label(canvas, sc, L"ROUND " + page_text(layout), RECT{bar.left, bar.top, bar.right - sc.px(12),
                              bar.bottom}, kGold, 15, FW_NORMAL, anton, kRight);
    const int live_w = sc.px(13) + label_width(canvas, sc, L"LIVE", 11, FW_BOLD, L"Space Grotesk;track=14") + sc.px(12);
    const int text_w = label_width(canvas, sc, state.query, 18, FW_NORMAL, anton);
    const int tag_left = panel.left + sc.px(8);
    int tag_room = bar.right - sc.px(12) - round_w - sc.px(12) - tag_left;
    const bool show_live = tag_room - live_w >= (std::min)(text_w + sc.px(28), sc.px(140));
    if (show_live) tag_room -= live_w;
    const RECT tag{tag_left, bar.top, tag_left + (std::max)(sc.px(40), (std::min)(text_w + sc.px(28), tag_room)), bar.bottom};
    canvas.polygon(slanted(tag, sc.f(34) * 0.2126f), kRed);
    const RECT tag_text{tag.left + sc.px(14), tag.top, tag.right - sc.px(8), tag.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, tag_text.right - tag_text.left, 18, FW_NORMAL, anton), tag_text, kGold,
          18, FW_NORMAL, anton);
    if (show_live) {
        float x = tag.right + sc.f(12);
        const float mid = (bar.top + bar.bottom) / 2.0f;
        canvas.ellipse(x + sc.f(3.5f), mid, sc.f(3.5f), sc.f(3.5f), kLive);
        x += sc.f(7) + sc.f(6);
        label(canvas, sc, L"LIVE", RECT{static_cast<LONG>(x), bar.top, bar.right, bar.bottom}, kWhite, 11, FW_BOLD,
              L"Space Grotesk;track=14");
    }

    // The scoreboard pills.
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = state.hovered == item.candidate_index || state.pressed == item.candidate_index;
        const float pill = (item.bounds.bottom - item.bounds.top) / 2.0f;
        canvas.rounded(item.bounds, pill, chosen ? kBlack : hot ? kPillHover : kPill, chosen ? kBlack : hot ? kPillHover : kPill);
        const RECT& disc = item.number_bounds;
        const float d = (disc.bottom - disc.top) / 2.0f;
        canvas.rounded(disc, d, chosen ? kGold : kWhite, chosen ? kGold : kWhite);
        label(canvas, sc, std::to_wstring(item.page_number), disc, kBlack, 13, FW_NORMAL, font::kAnton, kCenter);
        candidate_text(context, item, item.text_bounds, chosen ? kWhite : kBlack);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        glyph_button(context, rect, direction, hot, pressed, enabled, kBlack, kButtonHover, kGold,
                     (rect.right - rect.left) / 2.0f, font::kGrotesk, 16, FW_BOLD);
    });
    gear(context, kWhite, kBlack, kRed, kPillHover, sc.f(15));

    // The prize bar.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    canvas.fill(RECT{foot.left, foot.top, foot.right, foot.top + (std::max)(1, sc.px(1))}, kRule);
    const RECT line{foot.left + sc.px(14), foot.top + sc.px(8), foot.right - sc.px(14), foot.bottom - sc.px(10)};
    int at = line.left;
    at += label(canvas, sc, L"本局", RECT{at, line.top, line.right, line.bottom}, kText, 11, FW_BOLD,
                L"Space Grotesk;track=4") + sc.px(6);
    at += label(canvas, sc, L"$ " + money(tally.cash), RECT{at, line.top, line.right, line.bottom}, kBlack, 15, FW_NORMAL,
                L"Anton;track=3") + sc.px(12);
    at += label(canvas, sc, L"金库", RECT{at, line.top, line.right, line.bottom}, kText, 11, FW_BOLD,
                L"Space Grotesk;track=4") + sc.px(6);
    const int vault = (std::min)(100, tally.message_chars * 8);
    const int lm = (line.top + line.bottom) / 2;
    const RECT track{at, lm - sc.px(4), at + sc.px(64), lm + sc.px(4)};
    canvas.rounded(track, sc.f(4), kRule, kRule);
    if (vault > 0) {
        canvas.push_layer(rect_points(RECT{track.left, track.top, track.left + (track.right - track.left) * vault / 100, track.bottom}));
        canvas.rounded(track, sc.f(4), kGold, kGold);
        canvas.pop_layer();
    }
    at = track.right + sc.px(6);
    at += label(canvas, sc, std::to_wstring(vault) + L"%", RECT{at, line.top, line.right, line.bottom}, kText, 11, FW_BOLD,
                L"Space Grotesk;track=4");
    // The sponsor slot, when there is room for it.
    const std::wstring sponsor = L"本候选窗由「你的品牌」冠名";
    if (line.right - at > label_width(canvas, sc, sponsor, 11, FW_MEDIUM, font::kGrotesk) + sc.px(12))
        label(canvas, sc, sponsor, line, kSponsor, 11, FW_MEDIUM, font::kGrotesk, kRight);

    if (rise < 1.0f) {
        canvas.pop_transform();
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
