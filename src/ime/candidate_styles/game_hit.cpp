// Hit (连杀, board 13): a military loadout list, near-black with bone text and
// a gold accent. Candidates stack as rows with an olive tick at the left; the
// current one turns bone white with a gold edge and slides in. The service bar
// counts the streak of words committed as the first candidate, lights the
// 3/5/7 rewards as it passes them, and shows the rank and its progress
// (experience from committed words, a bonus on a streak, more on send).
// Motion is clipped and quick.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPanel = hex(0x0E0F0F);
constexpr COLORREF kBone = hex(0xECE9E0);
constexpr COLORREF kRow = hex(0x1A1B1B);
constexpr COLORREF kRowHover = hex(0x262826);
constexpr COLORREF kOlive = hex(0xA0A86E);
constexpr COLORREF kGold = hex(0xF2C230);
constexpr COLORREF kMuted = hex(0xA3A196);
constexpr COLORREF kDim = hex(0x77766E);

}  // namespace

CandidateLayoutResult layout_game_hit(const CandidateLayoutInput& input) {
    ColumnSpec spec;
    spec.style = CandidateStyle::GameHit;
    spec.margin = 30;
    spec.header = 31;
    spec.header_pad = 12;
    spec.footer = 40;
    spec.pad_left = 10;
    spec.pad_right = 10;
    spec.pad_top = 2;
    spec.pad_bottom = 6;
    spec.row_height = 34;
    spec.row_gap = 2;
    spec.lead = 10;
    spec.number = 8;
    spec.number_gap = 8;
    spec.trail = 12;
    spec.font = 18;
    spec.min_width = 310;  // the service bar: streak, rewards, rank and its bar
    spec.button = 26;
    spec.button_gap = 2;
    spec.button_right = 10;
    spec.header_extra = 84;  // the page, and the mono pinyin being wider than measured
    return layout_column(input, spec);
}

RECT marker_game_hit(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_hit(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    const auto ease = [](float t) { return bezier(0.2f, 0.9f, 0.3f, 1.0f, t); };

    // Appearing: from 10 px left, fading in.
    const float in = beat.opened ? ease(progress(beat.ms, 80.0f)) : 1.0f;
    if (in < 1.0f) {
        canvas.push_layer({}, in);
        canvas.push_transform(0, 0, 0, 1, 1, 0, -sc.f(10) * (1.0f - in), 0);
    }

    canvas.rounded_fill(panel, 0.0f, kPanel, 0.94f);
    frame(canvas, panel, blend(kPanel, kBone, 0.12f), (std::max)(1.0f, sc.f(1)));

    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(2), pinyin.right, layout.query_rect.bottom};
    const int page_w = label(canvas, sc, page_text(layout), head, kMuted, 17, FW_NORMAL, L"Bebas Neue;track=10", kRight);
    const int room = head.right - head.left - page_w - sc.px(10);
    label(canvas, sc, fit_tail(canvas, sc, state.query, room, 15, FW_MEDIUM, font::kJetBrains),
          RECT{head.left, head.top, head.left + room, head.bottom}, kGold, 15, FW_MEDIUM, font::kJetBrains);

    // The rows.
    const float slide = game_focus_curve(CandidateStyle::GameHit, focus_progress(state));
    const float fresh_t = beat.live() ? ease(progress(beat.ms, 100.0f)) : 1.0f;
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        int dx = 0;
        float opacity = 1.0f;
        if (chosen) dx = -sc.px(6 * (1.0f - slide));
        else if (fresh_t < 1.0f && beat.fresh(item.page_number - 1, item.display_text)) {
            dx = sc.px(8 * (1.0f - fresh_t));
            opacity = 0.4f + 0.6f * fresh_t;
        }
        const RECT b = offset(item.bounds, dx, 0);
        if (opacity < 1.0f) canvas.push_layer({}, opacity);
        if (chosen) {
            canvas.fill(b, kBone);
            canvas.fill(RECT{b.left, b.top, b.left + sc.px(3), b.bottom}, kGold);
        } else {
            canvas.rounded_fill(b, 0.0f, hot ? kRowHover : kRow, hot ? 1.0f : 0.8f);
            canvas.rounded_fill(RECT{b.left, b.top, b.left + sc.px(2), b.bottom}, 0.0f, kOlive, 0.4f);
        }
        const COLORREF ink = chosen ? kPanel : kBone;
        label(canvas, sc, std::to_wstring(item.page_number), offset(item.number_bounds, dx, 0), chosen ? kPanel : kMuted, 11,
              FW_MEDIUM, font::kJetBrains);
        candidate_text(context, item, offset(item.text_bounds, dx, 0), ink);
        if (opacity < 1.0f) canvas.pop_layer();
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        if (!enabled) canvas.push_layer({}, 0.3f);
        canvas.fill(rect, hot || pressed ? kRowHover : kRow);
        frame(canvas, rect, blend(kRow, kBone, 0.15f), (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, direction < 0 ? L"‹" : L"›", rect, kBone, 20, FW_NORMAL, font::kBebas, kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kPanel, kMuted, kGold, kRowHover, 0.0f);

    // The service bar.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    const RECT line{foot.left + sc.px(12), foot.top + sc.px(2), foot.right - sc.px(12), foot.bottom - sc.px(6)};
    const int mid = (line.top + line.bottom) / 2;
    int at = line.left;
    at += label(canvas, sc, L"连杀", RECT{at, line.top, line.right, line.bottom}, kMuted, 11, FW_MEDIUM,
                font::kJetBrains) + sc.px(10);
    const std::wstring streak = std::to_wstring(tally.streak);
    const int streak_w = (std::max)(sc.px(16), label_width(canvas, sc, streak, 24, FW_NORMAL, font::kBebas));
    label(canvas, sc, streak, RECT{at, line.top, at + streak_w, line.bottom}, kBone, 24, FW_NORMAL, font::kBebas);
    at += streak_w + sc.px(10);
    for (const int reward : {3, 5, 7}) {
        const RECT cell{at, mid - sc.px(10), at + sc.px(20), mid + sc.px(10)};
        const bool on = tally.streak >= reward;
        if (on) canvas.fill(cell, kGold);
        else frame(canvas, cell, blend(kPanel, kBone, 0.2f), (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, std::to_wstring(reward), cell, on ? kPanel : kDim, 15, FW_NORMAL, font::kBebas, kCenter);
        at = cell.right + sc.px(3);
    }
    const RECT xp{line.right - sc.px(90), mid - sc.px(2), line.right, mid + sc.px(2)};
    canvas.fill(xp, kRowHover);
    const int share = (std::max)(0, (std::min)(100, (tally.rank_xp - 1200) / 8));
    if (share > 0) canvas.fill(RECT{xp.left, xp.top, xp.left + (xp.right - xp.left) * share / 100, xp.bottom}, kGold);
    label(canvas, sc, L"军衔 " + std::to_wstring(tally.rank),
          RECT{at + sc.px(10), line.top, xp.left - sc.px(10), line.bottom}, kMuted, 11, FW_MEDIUM, font::kJetBrains, kRight);

    if (in < 1.0f) {
        canvas.pop_transform();
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
