// Neon: signs on a brick wall. The pinyin is a thin cyan tube along the top;
// the candidates are tubes bent into words. Only the current choice is lit:
// a bright core with a glow around it that spills onto the wall. The others
// are dim tubes on a dark wall, unlit glass on a light one. When the current
// word changes it fades up over a fifth of a second, never flashing; the word
// under the pointer warms to half light.
#include "layout_core.h"
#include "paint_core.h"

#include <algorithm>
#include <cmath>

namespace localpinyin::candidate_styles {

using namespace candidate_layout;

namespace {

// Thin tubes when dark; the lit tube reads a weight up. Words are measured
// lit, so lighting one never pushes its neighbours.
constexpr int kTubeWeight = FW_LIGHT;
constexpr int kLitWeight = FW_NORMAL;
// The lit word fades up in this long.
constexpr float kIgniteMs = 200.0f;

COLORREF mix(COLORREF from, COLORREF to, float t) noexcept {
    t = std::clamp(t, 0.0f, 1.0f);
    const auto channel = [t](int a, int b) { return static_cast<BYTE>(std::lround(a + (b - a) * t)); };
    return RGB(channel(GetRValue(from), GetRValue(to)), channel(GetGValue(from), GetGValue(to)),
               channel(GetBValue(from), GetBValue(to)));
}

// The text spread `reach` pixels each way, at `opacity`: a stepped glow.
void glow(ModernRenderer& canvas, std::wstring_view text, const RECT& bounds, COLORREF color, float size, int weight,
          UINT flags, float reach, float opacity) {
    if (opacity <= 0.01f || reach < 0.5f) return;
    canvas.push_layer({}, opacity);
    const int r = static_cast<int>(std::lround(reach));
    const int d = static_cast<int>(std::lround(reach * 0.7071f));
    for (const auto& offset : {std::pair{-r, 0}, std::pair{r, 0}, std::pair{0, -r}, std::pair{0, r},
                               std::pair{-d, -d}, std::pair{d, -d}, std::pair{-d, d}, std::pair{d, d}}) {
        RECT spread = bounds;
        OffsetRect(&spread, offset.first, offset.second);
        canvas.text(text, spread, color, size, weight, flags);
    }
    canvas.pop_layer();
}

}  // namespace

CandidateLayoutResult layout_neon(const CandidateLayoutInput& input) {
    CandidateLayoutResult result;
    result.style = CandidateStyle::Neon;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();

    const int max_width = (std::min)(f.dip(720), f.work_width());
    const int margin = f.dip(kShadowMarginDip);
    const int side = f.fit(16, 48);
    const int gap = f.fit(10, 120);
    const int word_pad = f.fit(8, 64);
    const int number_gap = f.fit(4, 120);
    const ControlMetrics controls{f.fit(22, 12), f.fit(30, 14), f.fit(2, 160)};
    result.composition_font_px = f.dip(13);
    result.candidate_font_px = f.candidate_font_px();
    result.focus_font_px = result.candidate_font_px;
    result.number_font_px = candidate_number_font_px(result.candidate_font_px, result.dpi);
    result.hint_font_px = f.dip(11);
    result.item_weight = kTubeWeight;
    result.focus_weight = kLitWeight;
    const int query_height = f.dip(28);
    // Room above and below the words for the glow.
    const int row_height = result.candidate_font_px + f.dip(22);
    const int bottom_space = f.dip(6);
    const int inner_max = (std::max)(1, max_width - side * 2);

    std::vector<int> text_widths(count), number_widths(count);
    for (size_t i = 0; i < count; ++i) {
        text_widths[i] = f.candidate_width(i, result.candidate_font_px, kLitWeight);
        number_widths[i] = f.digit_width(i, result.number_font_px);
    }
    const auto slot_width = [&](size_t i) { return word_pad * 2 + number_widths[i] + number_gap + text_widths[i]; };
    const auto slice = apply_pages(result, input,
        paginate(count, inner_max, gap, [&](size_t i, bool) { return slot_width(i); }), count);

    int used = 0;
    for (size_t i = slice.begin; i < slice.end; ++i) used += (used ? gap : 0) + slot_width(i);
    const int controls_space = controls_width(result.paging_visible, input.settings_button, controls);
    const int query_needed = word_pad + f.composition_width(result.composition_font_px) + f.dip(18) + controls_space;
    const int inner_width = clamp_int((std::max)(used, query_needed), (std::min)(f.dip(220), inner_max), inner_max);
    const int panel_height = (std::min)(query_height + row_height + bottom_space, f.work_height());
    set_panel(result, margin, inner_width + side * 2, panel_height);
    result.panel_padding_px = side;
    result.item_gap_px = gap;
    result.corner_radius = f.dip(4);
    result.selected_corner_radius = f.dip(6);
    result.chip_corner_radius = f.dip(6);

    const RECT& panel = result.panel_rect;
    const int left = panel.left + side;
    const int right = panel.right - side;
    const int query_bottom = (std::min)(static_cast<int>(panel.top) + query_height, static_cast<int>(panel.bottom));
    result.query_rect = RECT{panel.left, panel.top, panel.right, query_bottom};
    const int controls_left = place_controls(result, input, right, panel.top + query_height / 2 + f.dip(2), controls);
    const int label_left = (std::min)(left + word_pad, right);
    result.composition_rect = RECT{label_left, panel.top + f.dip(3), (std::max)(label_left, controls_left - f.dip(10)),
                                   query_bottom};
    const int row_top = query_bottom;
    const int row_bottom = (std::min)(row_top + row_height, static_cast<int>(panel.bottom));
    result.candidate_area_rect = RECT{left, row_top, right, (std::max)(row_top + 1, row_bottom)};
    result.focus_rect = result.candidate_area_rect;

    const bool fits = used <= inner_width;
    const size_t shown = slice.end - slice.begin;
    int x = left;
    for (size_t i = slice.begin; i < slice.end; ++i) {
        CandidateItemLayout item;
        item.candidate_index = i;
        item.page_number = i - slice.begin + 1;
        item.selected = i == slice.selection;
        item.featured = i == slice.focus;
        item.display_text = input.candidate_texts[i];
        item.number_text_width_px = number_widths[i];
        item.candidate_text_width_px = text_widths[i];
        item.horizontal_padding_px = word_pad;
        item.number_gap_px = number_gap;
        const int width = fits ? slot_width(i) : squeezed_width(inner_width, gap, shown);
        item.bounds = RECT{x, row_top, x + width, (std::max)(row_top + 1, row_bottom)};
        const int number_left = (std::min)(x + word_pad, x + width);
        item.number_bounds = RECT{number_left, row_top, (std::min)(number_left + number_widths[i], x + width), item.bounds.bottom};
        const int text_left = (std::min)(static_cast<int>(item.number_bounds.right) + number_gap, x + width);
        item.text_bounds = RECT{text_left, row_top, (std::max)(text_left, x + width - word_pad), item.bounds.bottom};
        finish_item(item);
        result.items.push_back(std::move(item));
        x += width + gap;
    }
    place_near_caret(result, input, result.composition_rect.left);
    return result;
}

RECT marker_neon(const CandidateLayoutResult&, std::optional<size_t>) {
    // Signs do not move; the light switches over.
    return RECT{};
}

void paint_neon(const CandidatePaintContext& context) {
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& palette = context.palette;
    const auto& state = context.state;
    const float u = candidate_paint::unit(layout);
    const bool material = !palette.high_contrast;
    const RECT& panel = layout.panel_rect;
    const float radius = static_cast<float>(layout.corner_radius);

    if (material) canvas.rounded_gradient(panel, radius, palette.surface_top, palette.background);
    else canvas.rounded(panel, radius, palette.background, palette.background);
    if (material) {
        // The wall: courses of brick, the joints staggered from one to the next.
        const float course = (std::max)(6.0f, std::round(11.0f * u));
        const float brick = course * 2.6f;
        for (float y = panel.top + course; y < panel.bottom - radius; y += course) {
            canvas.line(static_cast<float>(panel.left) + 1.0f, y + 0.5f, static_cast<float>(panel.right) - 1.0f, y + 0.5f,
                        palette.divider, 1.0f);
        }
        for (int course_index = 0; panel.top + course * course_index < panel.bottom; ++course_index) {
            const float top = (std::max)(panel.top + course * course_index, static_cast<float>(panel.top) + radius);
            const float bottom = (std::min)(panel.top + course * (course_index + 1), static_cast<float>(panel.bottom) - radius);
            if (bottom <= top) continue;
            for (float x = panel.left + (course_index % 2 ? brick / 2.0f : brick); x < panel.right - 1.0f; x += brick)
                canvas.line(std::round(x) + 0.5f, top, std::round(x) + 0.5f, bottom, palette.chip_border, 1.0f);
        }
    }
    canvas.outline(panel, radius, palette.border, 1.0f);

    // The pinyin: a thin cyan tube, faintly glowing on a dark wall.
    if (material && palette.dark && !state.query.empty()) {
        for (const auto& layer : {std::pair{1.0f, 0.30f}, std::pair{2.2f, 0.14f}})
            glow(canvas, state.query, layout.composition_rect, palette.composition_text,
                 static_cast<float>(layout.composition_font_px), FW_NORMAL, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX,
                 layer.first * u, layer.second);
    }
    candidate_paint::query_text(context, layout.composition_rect, static_cast<float>(layout.composition_font_px),
                                FW_NORMAL, palette.composition_text, palette.separator_text, palette.caret);
    candidate_paint::page_controls(context, 4.0f * u, palette.focus_bar);
    candidate_paint::settings_gear(context, 4.0f * u);

    // How lit the current word is: fading up when it is new.
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    float ignite = 1.0f;
    if (chosen && state.reveal_ms < kRevealAtRestMs) {
        const size_t slot = chosen->page_number - 1;
        const bool fresh = slot >= state.previous_texts.size() || state.previous_texts[slot] != chosen->display_text;
        if (fresh) {
            const float t = std::clamp(static_cast<float>(state.reveal_ms) / kIgniteMs, 0.0f, 1.0f);
            // A tube warms up: slow to start, quick through the middle.
            ignite = t * t * (3.0f - 2.0f * t);
        }
    }

    const float size = static_cast<float>(layout.candidate_font_px);
    const float number_px = static_cast<float>(layout.number_font_px);
    // Each of the halo's rings adds this much light; the wall nearest the
    // tube gets all of them.
    const float spill = palette.dark ? 0.05f : 0.025f;
    const float halo = palette.dark ? 1.0f : 0.6f;
    // The tube's glow: tight and bright, then wider and fainter.
    constexpr struct { float reach, opacity; } kGlow[] = {{1.0f, 0.50f}, {2.2f, 0.28f}, {3.6f, 0.16f}, {5.2f, 0.09f}};
    for (const auto& item : layout.items) {
        const bool hovered = state.hovered == item.candidate_index;
        const bool pressed = state.pressed == item.candidate_index;
        const float lit = item.featured ? ignite : pressed ? 0.75f : hovered ? 0.5f : 0.0f;
        const UINT flags = candidate_text_draw_flags(item.truncated);
        const int weight = item.featured ? kLitWeight : kTubeWeight;
        if (material && lit > 0.0f) {
            // Light thrown on the wall: soft rings around the sign, densest
            // at its middle.
            const int center = (item.text_bounds.top + item.text_bounds.bottom) / 2;
            const int words_right = (std::min)(static_cast<int>(item.text_bounds.left) + item.candidate_text_width_px,
                                               static_cast<int>(item.text_bounds.right));
            const int half = static_cast<int>(size * 0.3f);
            const RECT core{item.number_bounds.left, center - half, words_right, center + half};
            for (int ring = 4; ring >= 1; --ring) {
                RECT wash = core;
                const int spread = static_cast<int>(std::lround(ring * 4.0f * u));
                InflateRect(&wash, spread, spread);
                canvas.rounded_fill(wash, static_cast<float>(spread + half), palette.focus_background, spill * lit);
            }
            for (const auto& layer : kGlow)
                glow(canvas, item.display_text, item.text_bounds, palette.focus_background, size, weight, flags,
                     layer.reach * u, layer.opacity * halo * lit);
            glow(canvas, std::to_wstring(item.page_number), item.number_bounds, palette.focus_number_text, number_px,
                 FW_NORMAL, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX, 1.0f * u, 0.35f * halo * lit);
        }
        const COLORREF core = mix(palette.text_muted, palette.focus_text, lit);
        const COLORREF figure = mix(palette.number_text, palette.focus_number_text, lit);
        canvas.text(std::to_wstring(item.page_number), item.number_bounds, figure, number_px, FW_NORMAL,
                    DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        canvas.text(item.display_text, item.text_bounds, core, size, weight, flags);
    }
}

}  // namespace localpinyin::candidate_styles
