// Turf (涂地, board 06): a soft purple panel with ink dripping off its lower
// edge. Candidates are round-ended pills with ink-drop numbers; the current one
// is filled lime and splashes four drops around it. The turf bar splits this
// message between the ink kept (committed characters, lime) and the ink wiped
// (deletions, pink); the special gauge fills one step per committed character
// and is ready at 30, released by sending. Motion is springy: the panel and the
// splash land with a little overshoot.
#include "game_core.h"

#include <cmath>

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPanel = hex(0x2A1F4D);
constexpr COLORREF kFloor = hex(0x0E0A1C);
constexpr COLORREF kViolet = hex(0x6A3CF0);
constexpr COLORREF kLime = hex(0xC8F31D);
constexpr COLORREF kPink = hex(0xFF3D9A);
constexpr COLORREF kChip = hex(0x3A2E63);
constexpr COLORREF kChipHover = hex(0x4A3C7A);
constexpr COLORREF kInk = hex(0xF5F3FF);
constexpr COLORREF kDeep = hex(0x1C1433);
constexpr COLORREF kMuted = hex(0xB8AEDB);
constexpr int kSpecial = 30;

}  // namespace

CandidateLayoutResult layout_game_turf(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameTurf;
    spec.margin = 22;
    spec.header = 32;
    spec.header_pad = 16;
    spec.footer = 38;
    spec.pad_left = 12;
    spec.pad_right = 12;
    spec.pad_top = 6;
    spec.pad_bottom = 10;
    spec.chip_height = 42;
    spec.gap = 6;
    spec.lead = 8;
    spec.number = 20;
    spec.number_gap = 8;
    spec.trail = 14;
    spec.min_width = 430;
    spec.button = 30;
    spec.corner_radius = 26;
    return layout_row(input, spec);
}

RECT marker_game_turf(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_turf(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;

    // Appearing: from 92% with rounder corners, overshooting a little.
    const float in = beat.opened ? bezier(0.34f, 1.45f, 0.5f, 1.0f, progress(beat.ms, 80.0f)) : 1.0f;
    const float radius = sc.f(26 + 14 * (1.0f - (std::min)(1.0f, in)));
    canvas.push_transform(0, static_cast<float>(panel.left), static_cast<float>(panel.top), 0.92f + 0.08f * in);

    // The drips, then the floor shadow and the panel with its violet rim.
    const auto drip = [&](float left, float width, float height, float below) {
        const float l = panel.left + sc.f(left), b = panel.bottom + sc.f(below);
        canvas.rounded(box(l, b - sc.f(height), l + sc.f(width), b), sc.f(width / 2.0f), kViolet, kViolet);
        canvas.fill(box(l, b - sc.f(height), l + sc.f(width), b - sc.f(height) + sc.f(width / 2.0f)), kViolet);
    };
    canvas.rounded(offset(panel, 0, sc.px(8)), radius, kFloor, kFloor);
    drip(58, 12, 22, 14);
    drip(148, 9, 15, 9);
    canvas.rounded(panel, radius, kPanel, kViolet, sc.f(3));

    // The pinyin and the page pill.
    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(10), panel.right - sc.px(16), layout.query_rect.bottom};
    const std::wstring page = page_text(layout);
    const int page_w = label_width(canvas, sc, page, 12, FW_EXTRABOLD, font::kBaloo) + sc.px(18);
    const int head_mid = (head.top + head.bottom) / 2;
    const RECT pill{head.right - page_w, head_mid - sc.px(10), head.right, head_mid + sc.px(10)};
    canvas.rounded(pill, (pill.bottom - pill.top) / 2.0f, kLime, kLime);
    label(canvas, sc, page, pill, kDeep, 12, FW_EXTRABOLD, font::kBaloo, kCenter);
    const RECT pinyin_line{head.left, head.top, pill.left - sc.px(10), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 16, FW_MEDIUM, L"DM Mono;track=6"),
          pinyin_line, kLime, 16, FW_MEDIUM, L"DM Mono;track=6");

    // The pills; the splash lands under the current one.
    const float splash = game_focus_curve(CandidateStyle::GameTurf, focus_progress(state));
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = state.hovered == item.candidate_index || state.pressed == item.candidate_index;
        const RECT& b = item.bounds;
        if (chosen) {
            // Four drops at the pill's corners (a 12/9 px larger box).
            const float l = b.left - sc.f(12), t = b.top - sc.f(9);
            const float w = b.right - b.left + sc.f(24), h = b.bottom - b.top + sc.f(18);
            const float k = (std::max)(0.0f, splash);
            const auto drop = [&](float fx, float fy, float r) {
                canvas.ellipse(l + w * fx, t + h * fy, sc.f(r) * k, sc.f(r) * k, kLime);
            };
            drop(0.04f, 0.30f, 6.5f);
            drop(0.97f, 0.74f, 5.5f);
            drop(0.90f, 0.06f, 4.5f);
            drop(0.14f, 0.96f, 3.5f);
        }
        const float round = (b.bottom - b.top) / 2.0f;
        const COLORREF fill = chosen ? kLime : hot ? kChipHover : kChip;
        canvas.rounded(b, round, fill, fill);
        // The ink-drop number wobbles in when the candidates change.
        const RECT& n = item.number_bounds;
        const float cx = (n.left + n.right) / 2.0f, cy = (b.top + b.bottom) / 2.0f;
        float wobble = 1.0f;
        if (beat.live() && beat.ms < 120.0f)
            wobble = 1.25f - 0.25f * bezier(0.34f, 1.45f, 0.5f, 1.0f, progress(beat.ms, 120.0f));
        const float r = (n.right - n.left) / 2.0f * wobble;
        canvas.ellipse(cx, cy, r, r, chosen ? kDeep : kViolet);
        label(canvas, sc, std::to_wstring(item.page_number), box(cx - r, cy - r, cx + r, cy + r), chosen ? kLime : kInk, 11,
              FW_MEDIUM, font::kDmMono, kCenter);
        candidate_text(context, item, item.text_bounds, chosen ? kDeep : kInk);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        glyph_button(context, rect, direction, hot, pressed, enabled, kChip, kChipHover, kLime,
                     (rect.right - rect.left) / 2.0f, font::kBaloo, 16, FW_EXTRABOLD);
    });
    gear(context, kPanel, kMuted, kLime, kChipHover, sc.f(15));

    // The turf bar.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    const RECT line{foot.left + sc.px(16), foot.top + sc.px(4), foot.right - sc.px(16), foot.bottom - sc.px(12)};
    const int mid = (line.top + line.bottom) / 2;
    int at = line.left;
    at += label(canvas, sc, L"本条", RECT{at, line.top, line.right, line.bottom}, kMuted, 11, FW_EXTRABOLD,
                font::kBaloo) + sc.px(9);
    // Right to left: the gauge's words, the gauge, the counts.
    const bool ready = tally.ink >= kSpecial;
    const std::wstring special = ready ? L"大招就绪 · 发送释放"
                                       : L"大招 " + std::to_wstring(tally.ink) + L"/30";
    const int special_w = (std::max)(sc.px(64), label_width(canvas, sc, special, 11, FW_EXTRABOLD, font::kBaloo));
    int right = line.right;
    label(canvas, sc, special, RECT{right - special_w, line.top, right, line.bottom}, ready ? kLime : kMuted, 11,
          FW_EXTRABOLD, font::kBaloo);
    right -= special_w + sc.px(9);
    const RECT gauge{right - sc.px(12), mid - sc.px(9), right, mid + sc.px(9)};
    if (ready) canvas.rounded(inflate(gauge, sc.px(3), sc.px(3)), sc.f(9), blend(kPanel, kLime, 0.27f),
                              blend(kPanel, kLime, 0.27f));
    canvas.rounded(gauge, sc.f(6), kChip, kChip);
    const float level = (std::min)(1.0f, tally.ink / static_cast<float>(kSpecial));
    if (level > 0.0f) {
        canvas.push_layer(rect_points(RECT{gauge.left, static_cast<LONG>(gauge.bottom - (gauge.bottom - gauge.top) * level),
                                           gauge.right, gauge.bottom}));
        canvas.rounded(gauge, sc.f(6), kLime, kLime);
        canvas.pop_layer();
    }
    canvas.outline(inflate(gauge, -sc.px(1), -sc.px(1)), sc.f(5), ready ? kLime : kViolet, sc.f(2));
    right = gauge.left - sc.px(9);
    // "留 n · 擦 n" with the numbers in their inks.
    const std::wstring kept = std::to_wstring(tally.message_chars);
    const std::wstring gone = std::to_wstring(tally.message_erased);
    const auto width_of = [&](const std::wstring& text) { return label_width(canvas, sc, text, 11, FW_EXTRABOLD, font::kBaloo); };
    const int counts_w = width_of(L"留 ") + width_of(kept) + width_of(L" · 擦 ") + width_of(gone);
    int x = right - counts_w;
    x += label(canvas, sc, L"留 ", RECT{x, line.top, right, line.bottom}, kMuted, 11, FW_EXTRABOLD, font::kBaloo);
    x += label(canvas, sc, kept, RECT{x, line.top, right, line.bottom}, kLime, 11, FW_EXTRABOLD, font::kBaloo);
    x += label(canvas, sc, L" · 擦 ", RECT{x, line.top, right, line.bottom}, kMuted, 11, FW_EXTRABOLD, font::kBaloo);
    label(canvas, sc, gone, RECT{x, line.top, right, line.bottom}, kPink, 11, FW_EXTRABOLD, font::kBaloo);
    const RECT turf{at, mid - sc.px(6), right - counts_w - sc.px(9), mid + sc.px(6)};
    if (turf.right > turf.left) {
        canvas.rounded(turf, sc.f(6), kChip, kChip);
        const int total = tally.message_chars + tally.message_erased;
        if (total > 0) {
            canvas.push_layer({});
            const int split = turf.left + (turf.right - turf.left) * tally.message_chars / total;
            canvas.push_layer(rect_points(RECT{turf.left, turf.top, split, turf.bottom}));
            canvas.rounded(turf, sc.f(6), kLime, kLime);
            canvas.pop_layer();
            canvas.push_layer(rect_points(RECT{split, turf.top, turf.right, turf.bottom}));
            canvas.rounded(turf, sc.f(6), kPink, kPink);
            canvas.pop_layer();
            canvas.pop_layer();
        }
    }
    canvas.pop_transform();
}

}  // namespace localpinyin::candidate_styles
