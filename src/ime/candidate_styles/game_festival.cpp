// Festival (嘉年华, board 11): a night-festival racing HUD in deep violet.
// Candidates are slanted plates; the current one runs a pink-to-orange
// gradient with a soft glow and slides into place. The skill bar names the
// typing combo (letters and words without a deletion), shows its multiplier
// and points, and a meter that fills toward the next multiplier step. Motion
// is quick with a little overshoot.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPanel = hex(0x1E0A38);
constexpr COLORREF kPlate = hex(0x3B1D66);
constexpr COLORREF kPlateHover = hex(0x4A2580);
constexpr COLORREF kPink = hex(0xFF2E88);
constexpr COLORREF kOrange = hex(0xFF8A00);
constexpr COLORREF kCyan = hex(0x19D3FF);
constexpr COLORREF kLilac = hex(0xC9B6E8);
constexpr COLORREF kWhite = hex(0xFFFFFF);
constexpr float kLean = 0.2126f;  // tan 12°

const wchar_t* skill_name(int combo) {
    if (combo >= 15) return L"键盘车神";
    if (combo >= 10) return L"行云流水";
    if (combo >= 6) return L"一气呵成";
    if (combo >= 3) return L"连打";
    if (combo >= 1) return L"起步";
    return L"待命";
}

}  // namespace

CandidateLayoutResult layout_game_festival(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameFestival;
    spec.margin = 30;
    spec.header = 27;
    spec.header_pad = 14;
    spec.footer = 32;
    spec.pad_left = 16;
    spec.pad_right = 16;
    spec.pad_top = 6;
    spec.pad_bottom = 10;
    spec.chip_height = 42;
    spec.gap = 8;
    spec.lead = 10;
    spec.number = 8;
    spec.number_gap = 7;
    spec.trail = 16;
    spec.min_width = 470;
    spec.button = 28;
    spec.corner_radius = 6;
    return layout_row(input, spec);
}

RECT marker_game_festival(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_festival(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;

    // Appearing: from 16 px left, slanted 8 degrees, overshooting.
    const float in = beat.opened ? bezier(0.2f, 1.3f, 0.4f, 1.0f, progress(beat.ms, 80.0f)) : 1.0f;
    if (in < 1.0f) {
        canvas.push_layer({}, (std::min)(1.0f, (std::max)(0.0f, progress(beat.ms, 80.0f))));
        canvas.push_transform(0, (panel.left + panel.right) / 2.0f, (panel.top + panel.bottom) / 2.0f, 1, 1, -8.0f * (1.0f - in),
                              -sc.f(16) * (1.0f - in), 0);
    }

    canvas.rounded(inflate(panel, (std::max)(1, sc.px(1)), (std::max)(1, sc.px(1))), sc.f(7), blend(kPanel, kPink, 0.4f),
                   blend(kPanel, kPink, 0.4f));
    canvas.rounded_fill(panel, sc.f(6), kPanel, 0.95f);

    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(4), panel.right - sc.px(14), layout.query_rect.bottom};
    const int page_w = label(canvas, sc, page_text(layout), head, kLilac, 12, FW_EXTRABOLD, L"Kanit;italic;track=6", kRight);
    const RECT pinyin_line{head.left, head.top, head.right - page_w - sc.px(10), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 15, FW_MEDIUM,
                               L"Chivo Mono;track=4"), pinyin_line, kCyan, 15, FW_MEDIUM, L"Chivo Mono;track=4");

    // The plates.
    const float slide = game_focus_curve(CandidateStyle::GameFestival, focus_progress(state));
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        RECT b = item.bounds;
        if (chosen && slide < 1.0f) b = offset(b, -sc.px(6 * (1.0f - slide)), 0);
        const float lean = (b.bottom - b.top) * kLean;
        const auto plate = slanted(b, lean);
        if (chosen) {
            // The glow (0 0 18px): thin rings, faint at the edge.
            for (int ring = 6; ring >= 1; --ring) {
                const int out = sc.px(ring * 2.5f);
                canvas.polygon(slanted(inflate(b, out, out), lean), kPink, 0.06f);
            }
            canvas.polygon_linear(plate, kPink, kOrange, {static_cast<float>(b.left), 0}, {static_cast<float>(b.right), 0});
        } else {
            canvas.polygon(plate, hot ? kPlateHover : kPlate);
        }
        label(canvas, sc, std::to_wstring(item.page_number), offset(item.number_bounds, sc.px(2), 0), chosen ? kWhite : kCyan,
              12, FW_EXTRABOLD, font::kKanitItalic);
        candidate_text(context, item, offset(item.text_bounds, b.left - item.bounds.left, 0), kWhite);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        const RECT tall{rect.left, rect.top - sc.px(1), rect.right, rect.bottom + sc.px(1)};
        if (!enabled) canvas.push_layer({}, 0.3f);
        canvas.polygon(slanted(tall, (tall.bottom - tall.top) * kLean), hot || pressed ? kPlateHover : kPlate);
        label(canvas, sc, direction < 0 ? L"‹" : L"›", tall, kWhite, 16, FW_EXTRABOLD, L"Kanit", kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kPanel, kLilac, kCyan, kPlateHover, sc.f(4));

    // The skill bar.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    const RECT line{foot.left + sc.px(16), foot.top + sc.px(1), foot.right - sc.px(16), foot.bottom - sc.px(8)};
    const int mid = (line.top + line.bottom) / 2;
    int at = line.left;
    at += label(canvas, sc, skill_name(tally.combo), RECT{at, line.top, line.right, line.bottom}, kCyan, 12, FW_EXTRABOLD,
                font::kKanitItalic) + sc.px(10);
    const std::wstring mult = L"×" + std::to_wstring((std::min)(9, 1 + tally.combo / 4));
    const int mult_w = label_width(canvas, sc, mult, 12, FW_EXTRABOLD, font::kKanitItalic) + sc.px(16);
    const RECT tag{at, mid - sc.px(9), at + mult_w, mid + sc.px(9)};
    canvas.polygon(slanted(tag, (tag.bottom - tag.top) * kLean), kPink);
    label(canvas, sc, mult, tag, kWhite, 12, FW_EXTRABOLD, font::kKanitItalic, kCenter);
    at = tag.right + sc.px(10);
    at += label(canvas, sc, std::to_wstring(tally.combo_points), RECT{at, line.top, line.right, line.bottom}, kWhite, 15,
                FW_EXTRABOLD, font::kKanitItalic) + sc.px(10);
    const RECT meter{at, mid - sc.px(3), line.right, mid + sc.px(3)};
    if (meter.right > meter.left) {
        const float lean = (meter.bottom - meter.top) * kLean;
        canvas.polygon(slanted(meter, lean), kPlate);
        const float share = (tally.combo % 4) * 0.25f;
        if (share > 0.0f) {
            const float w = (meter.right - meter.left) * share;
            const float l = static_cast<float>(meter.left), half = l + w / 2.0f;
            canvas.polygon_linear(slanted(box(l, static_cast<float>(meter.top), half, static_cast<float>(meter.bottom)), lean),
                                  kCyan, kPink, {l, 0}, {half, 0});
            canvas.polygon_linear(slanted(box(half, static_cast<float>(meter.top), l + w, static_cast<float>(meter.bottom)), lean),
                                  kPink, kOrange, {half, 0}, {l + w, 0});
        }
    }

    if (in < 1.0f) {
        canvas.pop_transform();
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
