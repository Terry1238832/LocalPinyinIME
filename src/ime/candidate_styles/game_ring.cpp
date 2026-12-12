// Ring (环形雷达, board 12): a holographic radial menu. The five candidates sit
// round a dark glass ring at 72 degree steps, the first at the top; a teal
// sector turns to point at the current one, which also gets a spot diamond
// above it. The ring's middle reads the pinyin, the current word and the page.
// A first candidate the engine learned from your earlier picks carries an
// orange mark. The side card is the wind: keys a minute over the last 10 s
// with five level bars, how many words you have marked (taught the engine),
// and the sector of this message. Motion: a stepped hologram flicker in, the
// sector turning with a soft ease.
#include "game_core.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace localpinyin::candidate_styles {

using namespace game;
using namespace candidate_layout;

namespace {

constexpr COLORREF kGlass = hex(0x0E161D);
constexpr COLORREF kTeal = hex(0x46E6D4);
constexpr COLORREF kInk = hex(0xE8F1F5);
constexpr COLORREF kMuted = hex(0x93A4B0);
constexpr COLORREF kFaint = hex(0x6E808C);
constexpr COLORREF kOrange = hex(0xFF7A3D);
constexpr COLORREF kHover = hex(0x18232C);

// The board in plan px: the side card, then the ring.
constexpr float kBoardW = 364, kBoardH = 240;
constexpr float kRingX = 124, kRingR = 120;
constexpr float kSideW = 112, kSideTop = 36, kSideH = 166;
constexpr float kChipW = 76, kChipMaxW = 100, kChipH = 40;
constexpr float kCenterW = 86;
// The chips' centres on the ring, from its top-left.
constexpr float kSlots[5][2] = {{120, 34}, {202, 93}, {171, 190}, {69, 190}, {38, 93}};
constexpr float kPi = 3.14159265f;

float angle_of(const RECT& rect, float cx, float cy) {
    const float x = (rect.left + rect.right) / 2.0f - cx, y = (rect.top + rect.bottom) / 2.0f - cy;
    return std::atan2(x, -y) * 180.0f / kPi;  // 0 = up, clockwise
}

D2D1_POINT_2F polar(float cx, float cy, float r, float degrees) {
    const float a = degrees * kPi / 180.0f;
    return {cx + r * std::sin(a), cy - r * std::cos(a)};
}

// A work area too small for the board, or a host that puts more than five
// candidates on a page: a plain list in the ring's colors (no side card, so
// the painter knows it by its empty footer).
CandidateLayoutResult layout_ring_list(const CandidateLayoutInput& input) {
    ColumnSpec spec;
    spec.style = CandidateStyle::GameRing;
    spec.margin = 16;
    spec.header = 28;
    spec.footer = 0;
    spec.pad_left = 6;
    spec.pad_right = 6;
    spec.pad_bottom = 6;
    spec.row_height = 32;
    spec.row_gap = 2;
    spec.lead = 8;
    spec.number = 12;
    spec.number_gap = 8;
    spec.font = 17;
    spec.min_width = 200;
    spec.max_width = 420;
    spec.corner_radius = 3;
    return layout_column(input, spec);
}

bool ring_list(const CandidateLayoutResult& layout) {
    return layout.footer_rect.bottom <= layout.footer_rect.top;
}

}  // namespace

CandidateLayoutResult layout_game_ring(const CandidateLayoutInput& input) {
    CandidateLayoutResult result;
    result.style = CandidateStyle::GameRing;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();
    const Scale sc{fit_scale(scale_for(input), f.work_width(), kBoardW, 36)};
    set_fonts(result, sc, 17, FW_BOLD);
    result.composition_font_px = (std::max)(1, sc.px(12));

    const auto slice = apply_pages(result, input, paginate(count, INT_MAX / 4, 0, [](size_t, bool) { return 1; }, false, 5),
                                   count);
    if (slice.end - slice.begin > 5 || sc.px(kBoardW) > f.work_width() || sc.px(kBoardH) > f.work_height())
        return layout_ring_list(input);
    const int margin = sc.px(36);
    set_panel(result, margin, sc.px(kBoardW), (std::min)(sc.px(kBoardH), f.work_height()));
    result.corner_radius = sc.px(3);
    result.selected_corner_radius = result.corner_radius;
    result.chip_corner_radius = result.corner_radius;
    const RECT& panel = result.panel_rect;
    const float ox = static_cast<float>(panel.left), oy = static_cast<float>(panel.top);

    const float cx = ox + sc.f(kRingX + kRingR), cy = oy + sc.f(kRingR);
    const RECT ring = box(ox + sc.f(kRingX), oy, ox + sc.f(kRingX + 2 * kRingR), oy + sc.f(2 * kRingR));
    result.candidate_area_rect = ring;
    result.focus_rect = ring;
    // The middle: the pinyin on top, the current word, then the page.
    result.query_rect = box(cx - sc.f(kCenterW / 2), cy - sc.f(26), cx + sc.f(kCenterW / 2), cy + sc.f(26));
    result.composition_rect = box(cx - sc.f(kCenterW / 2), cy - sc.f(26), cx + sc.f(kCenterW / 2), cy - sc.f(12));
    result.footer_rect = box(ox, oy + sc.f(kSideTop), ox + sc.f(kSideW), oy + sc.f(kSideTop + kSideH));

    // Page buttons and the gear, centred at the ring's foot.
    const ControlMetrics controls{(std::max)(1, sc.px(24)), sc.px(2), sc.px(2)};
    const int controls_w = controls_width(true, input.settings_button, controls);
    place_controls(result, input, static_cast<int>(cx) + controls_w / 2, static_cast<int>(oy + sc.f(kBoardH - 6 - 11)), controls);
    result.panel_padding_px = sc.px(12);

    const int lead = sc.px(12);
    for (size_t i = slice.begin; i < slice.end; ++i) {
        const size_t slot = i - slice.begin;
        CandidateItemLayout item;
        item.candidate_index = i;
        item.page_number = slot + 1;
        item.selected = i == slice.selection;
        item.featured = i == slice.focus;
        item.display_text = input.candidate_texts[i];
        item.candidate_text_width_px = f.candidate_width(i, result.candidate_font_px, FW_BOLD);
        item.horizontal_padding_px = lead;
        const float w = std::clamp(static_cast<float>(item.candidate_text_width_px) + 2 * lead, sc.f(kChipW), sc.f(kChipMaxW));
        const float x = ox + sc.f(kRingX + kSlots[slot][0]), y = oy + sc.f(kSlots[slot][1]);
        // Wider chips grow outward at the sides (slots 2 and 5), so the middle
        // readout stays clear, up to the board's edge and the side card; the
        // others grow both ways.
        const float half = sc.f(kChipW / 2);
        float left = x - w / 2, right = x + w / 2;
        if (slot == 1) {
            right = (std::min)(x - half + w, ox + sc.f(kBoardW));
            left = right - w;
        } else if (slot == 4) {
            left = (std::max)(x + half - w, ox + sc.f(kSideW + 4));
            right = left + w;
        }
        item.bounds = box(left, y - sc.f(kChipH / 2), right, y + sc.f(kChipH / 2));
        item.number_bounds = RECT{item.bounds.left + sc.px(5), item.bounds.top + sc.px(3), item.bounds.left + sc.px(15),
                                  item.bounds.top + sc.px(13)};
        item.number_text_width_px = sc.px(10);
        // The word is centred in its chip.
        const int room = item.bounds.right - item.bounds.left - 2 * lead;
        const int shown_w = (std::min)(room, item.candidate_text_width_px);
        const int text_left = (item.bounds.left + item.bounds.right - shown_w) / 2;
        item.text_bounds = RECT{text_left, item.bounds.top, (std::max)(text_left, static_cast<int>(item.bounds.right - lead)),
                                item.bounds.bottom};
        finish_item(item);
        result.items.push_back(std::move(item));
    }
    place_near_caret(result, input, panel.left);
    return result;
}

RECT marker_game_ring(const CandidateLayoutResult& layout, std::optional<size_t>) {
    // The sector turns from the last choice to this one.
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_ring(const CandidatePaintContext& context) {
    if (context.palette.high_contrast || ring_list(context.layout)) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& ring = layout.candidate_area_rect;
    const float cx = (ring.left + ring.right) / 2.0f, cy = (ring.top + ring.bottom) / 2.0f;
    const float r = (ring.right - ring.left) / 2.0f;

    // Appearing: a hologram flicker, .3 then .8, shifted a pixel or two.
    float flicker = 1.0f, shift = 0.0f;
    if (beat.opened && beat.ms < 80.0f) {
        flicker = beat.ms < 40.0f ? 0.3f : 0.8f;
        shift = beat.ms < 40.0f ? sc.f(2) : -sc.f(1);
    }
    if (flicker < 1.0f) {
        canvas.push_layer({}, flicker);
        canvas.push_transform(0, 0, 0, 1, 1, 0, shift, 0);
    }

    // Soft shadows under the ring and the card (the plan's 0 16px 40px),
    // in rings of falling strength: the window has no system shadow here.
    const RECT& card = layout.footer_rect;
    for (int step = 0; step < 7; ++step) {
        const float grow = sc.f(-4.0f + step * 3.0f);
        canvas.polygon(arc_band(cx, cy + sc.f(14), 0.0f, r + grow, 0.0f, 360.0f, 64), hex(0x000000), 0.07f);
        if (step < 5) canvas.rounded_fill(offset(inflate(card, sc.px(step * 3.0f), sc.px(step * 3.0f)), 0, sc.px(10)),
                                          sc.f(4 + step * 3.0f), hex(0x000000), 0.06f);
    }
    canvas.ellipse(cx, cy, r, r, blend(hex(0x000000), kGlass, 0.85f));
    const float inner = sc.f(45), outer = r - sc.f(1);
    for (int k = 0; k < 5; ++k) {
        const D2D1_POINT_2F a = polar(cx, cy, inner, 36.0f + 72.0f * k), b = polar(cx, cy, outer, 36.0f + 72.0f * k);
        canvas.line(a.x, a.y, b.x, b.y, blend(kGlass, kInk, 0.13f), (std::max)(1.0f, sc.f(1)));
    }
    float heading = 0.0f;
    if (const CandidateItemLayout* chosen = candidate_paint::selected_item(layout)) {
        heading = angle_of(chosen->bounds, cx, cy);
        const float t = focus_progress(state);
        if (t < 1.0f && state.marker_from.right > state.marker_from.left) {
            const float from = angle_of(state.marker_from, cx, cy);
            float turn = heading - from;
            while (turn > 180.0f) turn -= 360.0f;
            while (turn < -180.0f) turn += 360.0f;
            heading = from + turn * game_focus_curve(CandidateStyle::GameRing, t);
        }
    }
    canvas.polygon(arc_band(cx, cy, inner, sc.f(119), heading - 36.0f, heading + 36.0f, 18), kTeal, 0.19f);
    canvas.ellipse_outline(cx, cy, r - sc.f(0.5f), r - sc.f(0.5f), kTeal, (std::max)(1.0f, sc.f(1)), 0.3f);

    // The middle readout.
    const RECT& query = layout.query_rect;
    const std::wstring pinyin = fit_tail(canvas, sc, state.query, layout.composition_rect.right - layout.composition_rect.left,
                                         12, FW_MEDIUM, L"Fira Code;track=4");
    for (const int d : {-1, 1})
        label(canvas, sc, pinyin, offset(layout.composition_rect, d * (std::max)(1, sc.px(1)), 0), kTeal, 12, FW_MEDIUM,
              L"Fira Code;track=4", kCenter, 0.25f);
    label(canvas, sc, pinyin, layout.composition_rect, kTeal, 12, FW_MEDIUM, L"Fira Code;track=4", kCenter);
    if (const CandidateItemLayout* chosen = candidate_paint::selected_item(layout)) {
        const RECT word{query.left, layout.composition_rect.bottom + sc.px(4), query.right,
                        layout.composition_rect.bottom + sc.px(26)};
        CandidateItemLayout centered = *chosen;
        centered.text_bounds = word;
        centered.text_available_width_px = word.right - word.left;
        const int w = label_width(canvas, sc, chosen->display_text, 18, FW_BOLD, font::kYaHei);
        centered.truncated = w > word.right - word.left;
        if (!centered.truncated) centered.text_bounds = RECT{(word.left + word.right - w) / 2, word.top, (word.left + word.right + w) / 2 + 1,
                                                             word.bottom};
        candidate_text(context, centered, centered.text_bounds, kInk);
    }
    label(canvas, sc, page_text(layout), RECT{query.left, query.bottom - sc.px(10), query.right, query.bottom + sc.px(2)}, kFaint,
          9, FW_MEDIUM, font::kFiraCode, kCenter);

    // The chips.
    const GameTally& tally = game_tally();
    const float spot = game_focus_curve(CandidateStyle::GameRing, focus_progress(state));
    float tag_fade = 1.0f;  // numbers flicker 0, 1, .3 on a refresh
    if (beat.live() && beat.ms < 120.0f) tag_fade = beat.ms < 40.0f ? 0.0f : beat.ms < 80.0f ? 1.0f : 0.3f;
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        const RECT& b = item.bounds;
        canvas.rounded_fill(b, sc.f(3), chosen ? blend(kGlass, kTeal, 0.14f) : hot ? kHover : kGlass, 0.92f);
        canvas.outline(b, sc.f(3), chosen ? kTeal : blend(kGlass, kInk, 0.15f), (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, std::to_wstring(item.page_number), item.number_bounds, chosen ? kTeal : kMuted, 9, FW_MEDIUM,
              font::kFiraCode, kLeft, tag_fade);
        candidate_text(context, item, item.text_bounds, kInk);
        const float mx = (b.left + b.right) / 2.0f;
        if (chosen && spot > 0.0f) {
            const float h = sc.f(4.5f) * 1.4142f * spot, y = b.top - sc.f(7.5f);
            const std::vector<D2D1_POINT_2F> diamond{{mx, y - h}, {mx + h, y}, {mx, y + h}, {mx - h, y}};
            canvas.polygon(diamond, kTeal, 0.2f);
            canvas.polyline(diamond, kTeal, sc.f(1.5f), true);
        }
        if (item.page_number == 1 && layout.current_page == 0 && tally.learned(item.display_text)) {
            const float h = sc.f(3.5f) * 1.4142f, x = b.right - sc.f(7.5f), y = b.top + sc.f(7.5f);
            canvas.polygon({{x, y - h}, {x + h, y}, {x, y + h}, {x - h, y}}, kOrange);
        }
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        const RECT pill{rect.left, rect.top + sc.px(1), rect.right, rect.bottom - sc.px(1)};
        if (!enabled) canvas.push_layer({}, 0.3f);
        canvas.rounded_fill(pill, sc.f(2), hot || pressed ? kTeal : kInk, hot || pressed ? 0.12f : 0.05f);
        canvas.outline(pill, sc.f(2), blend(kGlass, kInk, 0.15f), (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, direction < 0 ? L"‹" : L"›", pill, kTeal, 14, FW_SEMIBOLD, font::kTomorrow, kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kGlass, kMuted, kTeal, blend(kGlass, kTeal, 0.12f), sc.f(2));

    // The side card.
    canvas.rounded_fill(card, sc.f(4), kGlass, 0.9f);
    canvas.outline(card, sc.f(4), blend(kGlass, kInk, 0.15f), (std::max)(1.0f, sc.f(1)));
    const int left = card.left + sc.px(12), right = card.right - sc.px(12);
    int y = card.top + sc.px(12);
    const auto line = [&](const std::wstring& text, COLORREF color, float size, int weight, std::wstring_view family,
                          float height) {
        label(canvas, sc, text, RECT{left, y, right, y + sc.px(height)}, color, size, weight, family);
        y += sc.px(height) + sc.px(9);
    };
    const int kpm = tally.keys_per_minute(GetTickCount64(), 10000);
    line(L"风速", kMuted, 10, FW_MEDIUM, font::kFiraCode, 13);
    line(std::to_wstring(kpm), kInk, 34, FW_SEMIBOLD, L"Tomorrow;track=2", 34);
    const std::wstring per = L"键/分 · 近 10 秒";
    const float per_size = label_width(canvas, sc, per, 10, FW_MEDIUM, font::kFiraCode) > right - left ? 9.0f : 10.0f;
    line(per, kMuted, per_size, FW_MEDIUM, font::kFiraCode, 13);
    const int lit = (kpm > 0) + (kpm >= 60) + (kpm >= 120) + (kpm >= 180) + (kpm >= 240);
    const int bar_w = (right - left - sc.px(2) * 4) / 5;
    for (int k = 0; k < 5; ++k) {
        const RECT bar{left + k * (bar_w + sc.px(2)), y, left + k * (bar_w + sc.px(2)) + bar_w, y + sc.px(5)};
        if (k < lit) canvas.fill(bar, k >= 3 ? kOrange : kTeal);
        else canvas.fill(bar, blend(kGlass, kInk, 0.15f));
    }
    y += sc.px(5) + sc.px(13);
    const auto pair = [&](const std::wstring& name, const std::wstring& value, COLORREF color) {
        const int w = label(canvas, sc, name, RECT{left, y, right, y + sc.px(13)}, kMuted, 10, FW_MEDIUM, font::kFiraCode);
        label(canvas, sc, value, RECT{left + w, y, right, y + sc.px(13)}, color, 10, FW_MEDIUM, font::kFiraCode);
        y += sc.px(13) + sc.px(9);
    };
    pair(L"已标记 ", std::to_wstring(tally.promoted), kOrange);
    const wchar_t sector[2] = {L"ABCDE"[tally.message_number % 5], 0};
    pair(L"扇区 ", sector, kInk);

    if (flicker < 1.0f) {
        canvas.pop_transform();
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
