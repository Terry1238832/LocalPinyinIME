// Crosshair (准星, board 10): a slate tactical HUD. Candidates are weapon slots
// with their number in the corner; the current slot carries a lime crosshair
// whose four arms sit just outside it. When the candidates change, the arms
// kick out and settle back, farther the faster you type (the spread). The bar
// counts this message's headshot rate (committed words that were the first
// candidate), the spread from typing speed over the last 1.5 s, and keys a
// minute.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPanel = hex(0x1B2027);
constexpr COLORREF kRim = hex(0x2A323C);
constexpr COLORREF kSlot = hex(0x232A33);
constexpr COLORREF kSlotChosen = hex(0x2E3742);
constexpr COLORREF kInk = hex(0xE8ECEF);
constexpr COLORREF kMuted = hex(0x8B98A5);
constexpr COLORREF kLime = hex(0x7CFC00);
constexpr COLORREF kPinyin = hex(0xB8F27A);
constexpr COLORREF kAmber = hex(0xE4AE39);
constexpr COLORREF kRed = hex(0xE0443E);
constexpr float kKick[] = {2, 5, 9, 14};

int spread_level(int kpm) {
    return kpm >= 300 ? 3 : kpm >= 180 ? 2 : kpm >= 80 ? 1 : 0;
}

}  // namespace

CandidateLayoutResult layout_game_crosshair(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameCrosshair;
    spec.margin = 30;
    spec.header = 27;
    spec.header_pad = 12;
    spec.footer = 32;
    spec.pad_left = 14;
    spec.pad_right = 14;
    spec.pad_top = 10;
    spec.pad_bottom = 12;
    spec.chip_height = 50;
    spec.chip_min = 58;
    spec.gap = 8;
    spec.lead = 12;
    spec.number = 0;
    spec.trail = 12;
    spec.corner_x = 5;
    spec.corner_y = 4;
    spec.corner_w = 10;
    spec.corner_h = 10;
    spec.min_width = 450;
    spec.button = 26;
    spec.corner_radius = 4;
    return layout_row(input, spec);
}

RECT marker_game_crosshair(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_crosshair(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    const GameTally& tally = game_tally();
    const ULONGLONG now = GetTickCount64();

    // Appearing: down 4 px and in over 80 ms.
    const float in = beat.opened ? 1.0f - (1.0f - progress(beat.ms, 80.0f)) * (1.0f - progress(beat.ms, 80.0f)) : 1.0f;
    if (in < 1.0f) {
        canvas.push_layer({}, in);
        canvas.push_transform(0, 0, 0, 1, 1, 0, 0, -sc.f(4) * (1.0f - in));
    }

    canvas.rounded(inflate(panel, (std::max)(1, sc.px(1)), (std::max)(1, sc.px(1))), sc.f(5), kRim, kRim);
    canvas.rounded_fill(panel, sc.f(4), kPanel, 0.95f);

    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(4), panel.right - sc.px(12), layout.query_rect.bottom};
    // The key hint gives way to a long pinyin; the page stays.
    const std::wstring_view azeret = L"Azeret Mono;track=4", exo = L"Exo 2;track=4";
    const std::wstring hint = page_text(layout) + L" · 数字键 = 武器槽";
    const int text_w = label_width(canvas, sc, state.query, 15, FW_MEDIUM, azeret);
    const int hint_w = label_width(canvas, sc, hint, 11, FW_SEMIBOLD, exo);
    const bool full_hint = head.right - head.left - hint_w - sc.px(10) >= (std::min)(text_w, sc.px(160));
    const int right_w = label(canvas, sc, full_hint ? hint : page_text(layout), head, kMuted, 11, FW_SEMIBOLD, exo, kRight);
    const RECT pinyin_line{head.left, head.top, head.right - right_w - sc.px(10), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 15, FW_MEDIUM, azeret), pinyin_line,
          kPinyin, 15, FW_MEDIUM, azeret);

    // The slots.
    const int kpm = tally.keys_per_minute(now, 1500);
    const int level = spread_level(kpm);
    float settle = 1.0f;
    if (beat.live() && beat.ms < 180.0f) settle = bezier(0.2f, 0.8f, 0.2f, 1.0f, progress(beat.ms, 180.0f));
    settle = (std::min)(settle, game_focus_curve(CandidateStyle::GameCrosshair, focus_progress(state)));
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        const RECT& b = item.bounds;
        canvas.rounded(b, sc.f(3), chosen ? kSlotChosen : hot ? kRim : kSlot, chosen ? blend(kSlotChosen, kInk, 0.25f)
                                                                                     : hot ? kRim : kSlot);
        label(canvas, sc, std::to_wstring(item.page_number), item.number_bounds, chosen ? kLime : kMuted, 10, FW_MEDIUM,
              font::kAzeret);
        candidate_text(context, item, item.text_bounds, kInk);
    }
    // The crosshair over the current slot (drawn after, over its neighbours).
    if (const CandidateItemLayout* chosen = candidate_paint::selected_item(layout)) {
        const RECT& b = chosen->bounds;
        const float kick = sc.f(kKick[level]) * (1.0f - settle);
        const float cx = (b.left + b.right) / 2.0f, cy = (b.top + b.bottom) / 2.0f;
        const float arm = sc.f(9), thick = sc.f(2), gap = sc.f(2), edge = (std::max)(1.0f, sc.f(1));
        const auto bar = [&](float l, float t, float r, float bt) {
            canvas.rounded_fill(box(l - edge, t - edge, r + edge, bt + edge), 0.0f, hex(0x000000), 0.67f);
            canvas.fill(box(l, t, r, bt), kLime);
        };
        bar(b.left - gap - arm - kick, cy - thick / 2, b.left - gap - kick, cy + thick / 2);
        bar(b.right + gap + kick, cy - thick / 2, b.right + gap + arm + kick, cy + thick / 2);
        bar(cx - thick / 2, b.top - gap - arm - kick, cx + thick / 2, b.top - gap - kick);
        bar(cx - thick / 2, b.bottom + gap + kick, cx + thick / 2, b.bottom + gap + arm + kick);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        const RECT tall{rect.left, rect.top - sc.px(2), rect.right, rect.bottom + sc.px(2)};
        glyph_button(context, tall, direction, hot, pressed, enabled, kSlot, kSlotChosen, kInk, sc.f(3), font::kExo, 16,
                     FW_BOLD);
    });
    gear(context, kPanel, kMuted, kLime, kSlotChosen, sc.f(3));

    // The bar.
    const RECT& foot = layout.footer_rect;
    canvas.fill(RECT{foot.left, foot.top, foot.right, foot.top + (std::max)(1, sc.px(1))}, kRim);
    const RECT line{foot.left + sc.px(12), foot.top + sc.px(4), foot.right - sc.px(12), foot.bottom - sc.px(7)};
    const int mid = (line.top + line.bottom) / 2;
    const int rate = tally.message_picks ? (tally.message_first_picks * 100 + tally.message_picks / 2) / tally.message_picks : 0;
    int at = line.left;
    const auto text = [&](const std::wstring& value, COLORREF color) {
        at += label(canvas, sc, value, RECT{at, line.top, line.right, line.bottom}, color, 11, FW_MEDIUM, font::kAzeret) +
              sc.px(10);
    };
    text(L"爆头率", kMuted);
    text(std::to_wstring(rate) + L"%", kInk);
    const RECT track{at, mid - sc.px(2), at + sc.px(70), mid + sc.px(2)};
    canvas.fill(track, kRim);
    if (rate > 0) canvas.fill(RECT{track.left, track.top, track.left + (track.right - track.left) * rate / 100, track.bottom}, kLime);
    at = track.right + sc.px(10);
    at += label(canvas, sc, L"散布 ", RECT{at, line.top, line.right, line.bottom}, kMuted, 11, FW_MEDIUM, font::kAzeret);
    constexpr const wchar_t* kSpread[] = {L"稳", L"轻微", L"中", L"大"};
    label(canvas, sc, kSpread[level], RECT{at, line.top, line.right, line.bottom}, level == 3 ? kRed : level == 2 ? kAmber : kInk,
          11, FW_MEDIUM, font::kAzeret);
    label(canvas, sc, std::to_wstring(kpm) + L" 键/分", line, kMuted, 11, FW_MEDIUM, font::kAzeret, kRight);

    if (in < 1.0f) {
        canvas.pop_transform();
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
