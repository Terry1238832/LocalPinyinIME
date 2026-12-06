// Metro: a line map, the kind above a train door. The pinyin is the line's
// badge at its start; the candidates are stations along one thick line, each
// a ringed circle carrying its digit with the station name below. The train
// stands at the current choice, a filled circle a size up, and glides along
// the line to the station under the pointer; the stretch of line it has
// already travelled, and the stations on it, turn grey. With more pages the
// line runs on toward the page controls; on the last page it ends at its
// terminus.
#include "layout_core.h"
#include "paint_core.h"

#include <algorithm>
#include <cmath>

namespace localpinyin::candidate_styles {

using namespace candidate_layout;

namespace {

// Station names are measured at the current station's weight, so the train
// arriving never pushes the stations beside it.
constexpr int kNameWeight = FW_SEMIBOLD;

float center_x(const RECT& rect) noexcept { return (rect.left + rect.right) / 2.0f; }
float center_y(const RECT& rect) noexcept { return (rect.top + rect.bottom) / 2.0f; }

}  // namespace

CandidateLayoutResult layout_metro(const CandidateLayoutInput& input) {
    CandidateLayoutResult result;
    result.style = CandidateStyle::Metro;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();

    const int max_width = (std::min)(f.dip(760), f.work_width());
    const int margin = f.dip(kShadowMarginDip);
    const int side = f.fit(14, 48);
    const int gap = f.fit(4, 120);
    const int name_pad = f.fit(8, 64);
    const ControlMetrics controls{f.fit(22, 12), f.fit(30, 14), f.fit(2, 160)};
    result.composition_font_px = f.dip(13);
    result.candidate_font_px = f.candidate_font_px();
    result.focus_font_px = result.candidate_font_px;
    result.number_font_px = candidate_number_font_px(result.candidate_font_px, result.dpi);
    result.hint_font_px = f.dip(11);
    result.number_face = CandidateFontFace::Numeral;
    result.item_weight = kNameWeight;
    result.focus_weight = kNameWeight;
    // A station's circle; the train is drawn a size up over it.
    const int station = result.number_font_px + f.dip(10);
    const int top_space = f.dip(12);
    const int name_gap = f.dip(5);
    const int name_height = result.candidate_font_px + f.dip(8);
    const int bottom_space = f.dip(8);
    const int panel_height = (std::min)(top_space + station + name_gap + name_height + bottom_space, f.work_height());
    const int inner_max = (std::max)(1, max_width - side * 2);

    // The badge: the pinyin on the line's colour, keeping a modest share of
    // the panel; long input is ellipsized from the front.
    const int badge_pad = f.fit(9, 96);
    const int badge_text = clamp_int(f.composition_width(result.composition_font_px) + f.dip(6), f.dip(22),
                                     (std::max)(f.dip(22), inner_max / 4));
    const int badge_width = badge_text + badge_pad * 2;
    // The line leaves the badge before the first station.
    const int lead = badge_width + f.fit(10, 96);
    const int controls_gap = f.dip(8);

    std::vector<int> name_widths(count), number_widths(count);
    for (size_t i = 0; i < count; ++i) {
        name_widths[i] = f.candidate_width(i, result.candidate_font_px, kNameWeight);
        number_widths[i] = f.digit_width(i, result.number_font_px, CandidateFontFace::Numeral, FW_SEMIBOLD);
    }
    // A station is as wide as its name, never narrower than its circle.
    const int least = station + f.fit(14, 96);
    const auto slot_width = [&](size_t i) { return (std::max)(least, name_widths[i] + name_pad * 2); };
    const int controls_estimate = controls_width(true, input.settings_button, controls);
    const int row_available = (std::max)(1, inner_max - lead - controls_gap - controls_estimate);
    const auto slice = apply_pages(result, input,
        paginate(count, row_available, gap, [&](size_t i, bool) { return slot_width(i); }), count);

    int used = 0;
    for (size_t i = slice.begin; i < slice.end; ++i) used += (used ? gap : 0) + slot_width(i);
    const int controls_space = controls_width(result.paging_visible, input.settings_button, controls);
    const int stations_max = (std::max)(1, inner_max - lead - controls_gap - controls_space);
    const int stations_width = (std::min)(used, stations_max);
    const int inner_width = clamp_int(lead + stations_width + controls_gap + controls_space,
                                      (std::min)(f.dip(240), inner_max), inner_max);
    set_panel(result, margin, inner_width + side * 2, panel_height);
    result.panel_padding_px = side;
    result.item_gap_px = gap;
    result.corner_radius = f.dip(8);
    result.selected_corner_radius = station / 2;
    result.chip_corner_radius = station / 2;

    const RECT& panel = result.panel_rect;
    const int left = panel.left + side;
    const int right = panel.right - side;
    const int line_y = (std::min)(static_cast<int>(panel.top) + top_space + station / 2, static_cast<int>(panel.bottom));
    const int row_top = (std::max)(static_cast<int>(panel.top), line_y - station / 2 - f.dip(4));
    const int row_bottom = (std::min)(line_y + station / 2 + name_gap + name_height, static_cast<int>(panel.bottom));

    // The badge sits on the line, a rounded sign as tall as the train.
    const int badge_height = station + f.dip(4);
    const int badge_top = (std::max)(static_cast<int>(panel.top), line_y - badge_height / 2);
    const int badge_right = (std::min)(left + badge_width, right);
    result.query_rect = RECT{left, badge_top, badge_right, (std::min)(badge_top + badge_height, static_cast<int>(panel.bottom))};
    result.composition_rect = RECT{(std::min)(left + badge_pad, badge_right), result.query_rect.top,
                                   (std::max)((std::min)(left + badge_pad, badge_right), badge_right - badge_pad + f.dip(2)),
                                   result.query_rect.bottom};
    const int controls_left = place_controls(result, input, right, line_y, controls);

    const int row_left = (std::min)(left + lead, right);
    const int row_right = (std::max)(row_left, (std::min)(controls_left - controls_gap, right));
    result.candidate_area_rect = RECT{row_left, row_top, row_right, (std::max)(row_top + 1, row_bottom)};
    result.focus_rect = result.candidate_area_rect;

    const int row_space = row_right - row_left;
    const bool fits = used <= row_space;
    const size_t shown = slice.end - slice.begin;
    int x = row_left;
    for (size_t i = slice.begin; i < slice.end; ++i) {
        CandidateItemLayout item;
        item.candidate_index = i;
        item.page_number = i - slice.begin + 1;
        item.selected = i == slice.selection;
        item.featured = i == slice.focus;
        item.display_text = input.candidate_texts[i];
        item.number_text_width_px = number_widths[i];
        item.candidate_text_width_px = name_widths[i];
        item.horizontal_padding_px = name_pad;
        item.number_gap_px = name_gap;
        const int width = fits ? slot_width(i) : squeezed_width(row_space, gap, shown);
        item.bounds = RECT{x, row_top, x + width, (std::max)(row_top + 1, row_bottom)};
        const int cx = x + width / 2;
        const int radius = (std::min)(station / 2, width / 2);
        item.number_bounds = RECT{cx - radius, (std::max)(row_top, line_y - radius), cx - radius + radius * 2,
                                  (std::min)(line_y - radius + radius * 2, static_cast<int>(item.bounds.bottom))};
        const int name_top = (std::min)(line_y + station / 2 + name_gap, static_cast<int>(item.bounds.bottom));
        const int name_left = (std::min)(x + name_pad, x + width);
        item.text_bounds = RECT{name_left, name_top, (std::max)(name_left, x + width - name_pad), item.bounds.bottom};
        finish_item(item);
        result.items.push_back(std::move(item));
        x += width + gap;
    }
    // The line: from the badge to the terminus, or on to the controls.
    const int line_end = result.has_next_page || result.items.empty()
                             ? row_right
                             : (std::min)(row_right, static_cast<int>(center_x(result.items.back().number_bounds)) + station);
    result.rail_rect = RECT{badge_right, line_y, (std::max)(static_cast<int>(badge_right), line_end), line_y + 1};
    place_near_caret(result, input, result.composition_rect.left);
    return result;
}

RECT marker_metro(const CandidateLayoutResult& layout, std::optional<size_t> hovered) {
    // The train stands on the station's circle.
    const CandidateItemLayout* item = hovered ? candidate_paint::item_for(layout, *hovered) : nullptr;
    if (!item) item = candidate_paint::selected_item(layout);
    return item ? item->number_bounds : RECT{};
}

void paint_metro(const CandidatePaintContext& context) {
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& palette = context.palette;
    const auto& state = context.state;
    const float u = candidate_paint::unit(layout);
    const bool material = !palette.high_contrast;
    const wchar_t* numeral = candidate_font_family(CandidateFontFace::Numeral);

    if (material) canvas.rounded_gradient(layout.panel_rect, static_cast<float>(layout.corner_radius), palette.surface_top, palette.background);
    else canvas.rounded(layout.panel_rect, static_cast<float>(layout.corner_radius), palette.background, palette.background);
    canvas.outline(layout.panel_rect, static_cast<float>(layout.corner_radius), palette.border, 1.0f);

    // Where the train is this frame: the marker while it glides.
    const RECT train = !candidate_paint::is_empty(state.marker) ? state.marker : marker_metro(layout, std::nullopt);
    const float train_x = candidate_paint::is_empty(train) ? -1.0f : center_x(train);

    // The line, grey where the train has passed.
    const float thickness = (std::max)(3.0f, 5.0f * u);
    const RECT& rail = layout.rail_rect;
    if (!candidate_paint::is_empty(layout.query_rect) && rail.right > rail.left) {
        const float y = static_cast<float>(rail.top);
        const float from = static_cast<float>(rail.left) - thickness;
        const float to = static_cast<float>(rail.right);
        const float split = std::clamp(train_x, from, to);
        if (split > from) canvas.line(from, y, split, y, palette.divider, thickness);
        if (to > split) canvas.line(split, y, to, y, palette.focus_bar, thickness);
        if (layout.has_next_page) {
            // The line runs on: a chevron toward the next page.
            const float a = thickness * 0.9f;
            canvas.line(to - a, y - a, to, y, palette.focus_bar, (std::max)(1.5f, 2.0f * u));
            canvas.line(to - a, y + a, to, y, palette.focus_bar, (std::max)(1.5f, 2.0f * u));
        } else {
            // The terminus: a short bar across the line's end.
            canvas.line(to, y - thickness * 1.3f, to, y + thickness * 1.3f, to > split ? palette.focus_bar : palette.divider,
                        (std::max)(2.0f, 3.0f * u));
        }
    }

    // The badge: the line's sign with the pinyin on it.
    if (!candidate_paint::is_empty(layout.query_rect)) {
        const float radius = 5.0f * u;
        if (material) canvas.rounded_gradient(layout.query_rect, radius, palette.focus_top, palette.focus_bar);
        else canvas.rounded(layout.query_rect, radius, palette.focus_bar, palette.focus_bar);
        candidate_paint::query_text(context, layout.composition_rect, static_cast<float>(layout.composition_font_px),
                                    FW_SEMIBOLD, palette.composition_text, palette.separator_text, palette.caret);
    }
    candidate_paint::page_controls(context, 4.0f * u, palette.focus_bar);
    candidate_paint::settings_gear(context, 6.0f * u);

    const float name_px = static_cast<float>(layout.candidate_font_px);
    const float number_px = static_cast<float>(layout.number_font_px);
    const float ring = (std::max)(2.0f, 2.5f * u);
    for (const auto& item : layout.items) {
        const RECT& stop = item.number_bounds;
        if (candidate_paint::is_empty(stop)) continue;
        const float cx = center_x(stop);
        const float cy = center_y(stop);
        const float r = (stop.right - stop.left) / 2.0f;
        const bool passed = train_x >= 0 && cx < train_x - 1.0f;
        const bool hovered = state.hovered == item.candidate_index;
        const bool pressed = state.pressed == item.candidate_index;
        if (hovered || pressed) {
            const float halo = r + 4.0f * u;
            canvas.ellipse(cx, cy, halo, halo, pressed ? palette.pressed_background : palette.hover_background);
        }
        canvas.ellipse(cx, cy, r, r, passed ? palette.divider : palette.chip_border);
        canvas.ellipse(cx, cy, r - ring, r - ring, palette.chip_background);
        canvas.text(std::to_wstring(item.page_number), stop, passed ? palette.text_muted : palette.number_text, number_px,
                    FW_SEMIBOLD, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX, numeral);
    }

    // The train: a filled circle a size up, with its own soft shadow.
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    if (!candidate_paint::is_empty(train)) {
        const float cx = center_x(train);
        const float cy = center_y(train);
        const float r = (train.right - train.left) / 2.0f + 3.0f * u;
        if (material && palette.focus_shadow_alpha > 0) {
            const RECT disc{static_cast<LONG>(cx - r), static_cast<LONG>(cy - r), static_cast<LONG>(cx + r), static_cast<LONG>(cy + r)};
            candidate_paint::soft_shadow(canvas, disc, r, palette.focus_shadow_alpha, u);
        }
        canvas.ellipse(cx, cy, r, r, palette.focus_border);
        canvas.ellipse(cx, cy, r - 1.0f * u, r - 1.0f * u, palette.focus_background);
        // The digit of the station it stands at, carried while it glides.
        const CandidateItemLayout* at = state.hovered ? candidate_paint::item_for(layout, *state.hovered) : nullptr;
        if (!at) at = chosen;
        if (at) {
            const RECT label{static_cast<LONG>(cx - r), static_cast<LONG>(cy - r), static_cast<LONG>(cx + r), static_cast<LONG>(cy + r)};
            canvas.text(std::to_wstring(at->page_number), label, palette.focus_number_text, number_px * 1.08f, FW_BOLD,
                        DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX, numeral);
        }
    }

    // Station names under the line; the train's station in full ink.
    const auto marked = state.hovered && candidate_paint::item_for(layout, *state.hovered)
                            ? *state.hovered : chosen ? chosen->candidate_index : layout.items.size() + 1;
    for (const auto& item : layout.items) {
        const bool at_train = item.candidate_index == marked;
        const bool passed = train_x >= 0 && center_x(item.number_bounds) < train_x - 1.0f;
        const COLORREF ink = at_train ? palette.focus_text : passed ? palette.text_muted : palette.text;
        UINT flags = candidate_text_draw_flags(item.truncated);
        if (!item.truncated) flags |= DT_CENTER;
        canvas.text(item.display_text, item.text_bounds, ink, name_px, at_train ? kNameWeight : FW_NORMAL, flags);
    }
}

}  // namespace localpinyin::candidate_styles
