// Terminal: the candidate window as a shell session, everything in one
// monospaced face. A prompt glyph and the pinyin with a block cursor make the
// first line; the candidates are a numbered menu on the second, the current
// choice in reverse video, the block gliding to the candidate under the
// pointer.
//
// Dark is a green phosphor screen: a faint bloom around the lit text and
// scanlines across the glass. Light is a greenbar printout: tractor-feed
// strips with their punched holes along both edges, the menu printed on a
// pale green band.
#include "layout_core.h"
#include "paint_core.h"

#include <algorithm>
#include <cmath>

namespace localpinyin::candidate_styles {

using namespace candidate_layout;

namespace {

constexpr wchar_t kPrompt[] = L"❯";

std::vector<D2D1_POINT_2F> rect_shape(const RECT& rect) {
    return {{static_cast<float>(rect.left), static_cast<float>(rect.top)},
            {static_cast<float>(rect.right), static_cast<float>(rect.top)},
            {static_cast<float>(rect.right), static_cast<float>(rect.bottom)},
            {static_cast<float>(rect.left), static_cast<float>(rect.bottom)}};
}

bool overlaps(const RECT& a, const RECT& b) noexcept {
    return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
}

}  // namespace

CandidateLayoutResult layout_terminal(const CandidateLayoutInput& input) {
    CandidateLayoutResult result;
    result.style = CandidateStyle::Terminal;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();
    constexpr auto mono = CandidateFontFace::Mono;

    const int max_width = (std::min)(f.dip(720), f.work_width());
    const int margin = f.dip(kShadowMarginDip);
    // The side margins hold the printout's tractor-feed strips.
    const int side = f.fit(20, 40);
    const int gap = f.fit(8, 120);
    const int cell_pad = f.fit(6, 96);
    const ControlMetrics controls{f.fit(22, 12), f.fit(30, 14), f.fit(2, 160)};
    result.composition_font_px = f.dip(14);
    result.candidate_font_px = f.candidate_font_px();
    result.focus_font_px = result.candidate_font_px;
    // One size for the whole menu, as on a terminal; digits a touch smaller.
    result.number_font_px = (std::max)(1, result.candidate_font_px * 9 / 10);
    result.hint_font_px = f.dip(11);
    result.number_face = mono;
    const int number_gap = (std::max)(1, f.measure(L" ", result.candidate_font_px, FW_NORMAL, mono));
    const int query_height = f.dip(30);
    const int row_height = result.candidate_font_px + f.dip(16);
    const int bottom_space = f.dip(8);
    const int inner_max = (std::max)(1, max_width - side * 2);

    std::vector<int> text_widths(count), number_widths(count);
    for (size_t i = 0; i < count; ++i) {
        text_widths[i] = f.measure(f.text(i), result.candidate_font_px, FW_NORMAL, mono);
        number_widths[i] = f.digit_width(i, result.number_font_px, mono);
    }
    const auto slot_width = [&](size_t i) { return cell_pad * 2 + number_widths[i] + number_gap + text_widths[i]; };
    const auto slice = apply_pages(result, input,
        paginate(count, inner_max, gap, [&](size_t i, bool) { return slot_width(i); }), count);

    int used = 0;
    for (size_t i = slice.begin; i < slice.end; ++i) used += (used ? gap : 0) + slot_width(i);
    const int prompt_width = f.measure(kPrompt, result.composition_font_px, FW_BOLD, mono);
    const int prompt_gap = f.dip(8);
    const int cursor_space = result.composition_font_px * 3 / 4;
    const int controls_space = controls_width(result.paging_visible, input.settings_button, controls);
    const int query_needed = cell_pad + prompt_width + prompt_gap +
                             f.measure(input.composition_text, result.composition_font_px, FW_NORMAL, mono) +
                             cursor_space + f.dip(14) + controls_space;
    const int inner_width = clamp_int((std::max)(used, query_needed), (std::min)(f.dip(220), inner_max), inner_max);
    const int panel_height = (std::min)(query_height + row_height + bottom_space, f.work_height());
    set_panel(result, margin, inner_width + side * 2, panel_height);
    result.panel_padding_px = side;
    result.item_gap_px = gap;
    result.corner_radius = f.dip(6);
    result.selected_corner_radius = f.dip(2);
    result.chip_corner_radius = f.dip(2);

    const RECT& panel = result.panel_rect;
    const int left = panel.left + side;
    const int right = panel.right - side;
    const int query_bottom = (std::min)(static_cast<int>(panel.top) + query_height, static_cast<int>(panel.bottom));
    result.query_rect = RECT{panel.left, panel.top, panel.right, query_bottom};
    const int controls_left = place_controls(result, input, right, panel.top + query_height / 2 + f.dip(2), controls);
    const int prompt_left = (std::min)(left + cell_pad, right);
    result.mark_rect = RECT{prompt_left, panel.top + f.dip(3), (std::min)(prompt_left + prompt_width, right), query_bottom};
    const int label_left = (std::min)(static_cast<int>(result.mark_rect.right) + prompt_gap, right);
    // The block cursor follows the pinyin, inside the label's right end.
    result.composition_rect = RECT{label_left, result.mark_rect.top,
                                   (std::max)(label_left, controls_left - f.dip(10) - cursor_space), query_bottom};
    const int row_top = query_bottom;
    const int row_bottom = (std::min)(row_top + row_height, static_cast<int>(panel.bottom));
    result.candidate_area_rect = RECT{left, row_top, right, (std::max)(row_top + 1, row_bottom)};
    result.focus_rect = result.candidate_area_rect;

    const bool fits = used <= inner_width;
    const size_t shown = slice.end - slice.begin;
    // The reverse-video block is a text line tall, centred on the row.
    const int block_half = (result.candidate_font_px * 3 / 4) + f.dip(3);
    const int block_center = (row_top + row_bottom) / 2;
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
        item.horizontal_padding_px = cell_pad;
        item.number_gap_px = number_gap;
        const int width = fits ? slot_width(i) : squeezed_width(inner_width, gap, shown);
        item.bounds = RECT{x, (std::max)(row_top, block_center - block_half), x + width,
                           (std::max)((std::max)(row_top, block_center - block_half) + 1, (std::min)(row_bottom, block_center + block_half))};
        const int number_left = (std::min)(x + cell_pad, x + width);
        item.number_bounds = RECT{number_left, item.bounds.top, (std::min)(number_left + number_widths[i], x + width), item.bounds.bottom};
        const int text_left = (std::min)(static_cast<int>(item.number_bounds.right) + number_gap, x + width);
        item.text_bounds = RECT{text_left, item.bounds.top, (std::max)(text_left, x + width - cell_pad), item.bounds.bottom};
        finish_item(item);
        result.items.push_back(std::move(item));
        x += width + gap;
    }
    place_near_caret(result, input, result.composition_rect.left);
    return result;
}

RECT marker_terminal(const CandidateLayoutResult& layout, std::optional<size_t> hovered) {
    // The reverse-video block covers the whole menu entry.
    const CandidateItemLayout* item = hovered ? candidate_paint::item_for(layout, *hovered) : nullptr;
    if (!item) item = candidate_paint::selected_item(layout);
    return item ? item->bounds : RECT{};
}

void paint_terminal(const CandidatePaintContext& context) {
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& palette = context.palette;
    const auto& state = context.state;
    const float u = candidate_paint::unit(layout);
    const bool material = !palette.high_contrast;
    const bool screen = palette.dark;
    const wchar_t* mono = candidate_font_family(CandidateFontFace::Mono);
    const RECT& panel = layout.panel_rect;
    const float radius = static_cast<float>(layout.corner_radius);

    // The glass, a little lit at the top; or the paper.
    if (material && screen) canvas.rounded_gradient(panel, radius, palette.surface_top, palette.background);
    else canvas.rounded(panel, radius, palette.background, palette.background);

    const int strip = (std::max)(1, layout.panel_padding_px * 3 / 5);
    if (material && !screen) {
        // Greenbar: the menu is printed on a pale green band.
        RECT band{panel.left + strip, layout.candidate_area_rect.top, panel.right - strip, layout.candidate_area_rect.bottom};
        canvas.fill(band, palette.chip_background);
        // Tractor-feed strips: a perforation, and a punched hole every half inch.
        for (const int edge : {static_cast<int>(panel.left) + strip, static_cast<int>(panel.right) - strip}) {
            const float x = static_cast<float>(edge) + 0.5f;
            for (float y = static_cast<float>(panel.top) + 3.0f * u; y < panel.bottom - 3.0f * u; y += 5.0f * u)
                canvas.line(x, y, x, (std::min)(y + 2.5f * u, static_cast<float>(panel.bottom) - 3.0f * u), palette.chip_border, 1.0f);
        }
        const float hole = (std::max)(1.5f, 2.6f * u);
        const float pitch = 12.0f * u;
        const float span = static_cast<float>(panel.bottom - panel.top);
        const int holes = (std::max)(1, static_cast<int>(span / pitch));
        const float first = panel.top + (span - (holes - 1) * pitch) / 2.0f;
        for (int index = 0; index < holes; ++index) {
            const float y = first + index * pitch;
            canvas.ellipse(panel.left + strip / 2.0f, y, hole, hole, palette.divider);
            canvas.ellipse(panel.right - strip / 2.0f, y, hole, hole, palette.divider);
        }
    }
    canvas.outline(panel, radius, palette.border, 1.0f);

    // The prompt line: the glyph, the pinyin, the block cursor.
    const float query_px = static_cast<float>(layout.composition_font_px);
    canvas.text(kPrompt, layout.mark_rect, palette.mark, query_px, FW_BOLD,
                DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX, mono);
    {
        const RECT& label = layout.composition_rect;
        const std::wstring& shown = state.query;
        std::vector<ModernRenderer::ColorRun> runs;
        for (UINT32 index = 0; index < shown.size(); ++index) {
            if (shown[index] == L'\'') runs.push_back({index, 1, palette.separator_text});
        }
        const float width = shown.empty() ? 0.0f
                                          : canvas.text_runs(shown, label, palette.composition_text, runs, query_px,
                                                             FW_NORMAL, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX, mono);
        if (state.show_caret) {
            const float x = std::round(label.left + width + 1.0f * u);
            const float cy = (label.top + label.bottom) / 2.0f;
            const RECT block{static_cast<LONG>(x), static_cast<LONG>(std::lround(cy - query_px * 0.58f)),
                             static_cast<LONG>(std::lround(x + query_px * 0.55f)), static_cast<LONG>(std::lround(cy + query_px * 0.58f))};
            canvas.fill(block, palette.caret);
        }
    }
    candidate_paint::page_controls(context, 2.0f * u, palette.focus_bar);
    candidate_paint::settings_gear(context, 2.0f * u);

    // Pressed and hovered entries under the block's way.
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    for (const auto& item : layout.items) {
        if (state.pressed == item.candidate_index) canvas.fill(item.bounds, palette.pressed_background);
        else if (state.hovered == item.candidate_index && chosen && chosen->candidate_index != item.candidate_index)
            canvas.fill(item.bounds, palette.hover_background);
    }

    // The reverse-video block, where the window's animation has it; on the
    // screen it blooms a little into the glass around it.
    const RECT block = !candidate_paint::is_empty(state.marker) ? state.marker : marker_terminal(layout, std::nullopt);
    if (!candidate_paint::is_empty(block)) {
        if (material && screen && palette.focus_shadow_alpha > 0) {
            const float strength = palette.focus_shadow_alpha / 255.0f;
            for (const auto& glow : {std::pair{5.0f, 0.18f}, std::pair{2.5f, 0.32f}}) {
                RECT halo = block;
                const int spread = static_cast<int>(std::lround(glow.first * u));
                InflateRect(&halo, spread, spread);
                canvas.rounded_fill(halo, glow.first * u, palette.focus_background, strength * glow.second);
            }
        }
        canvas.fill(block, palette.focus_background);
    }

    const float size = static_cast<float>(layout.candidate_font_px);
    const float number_px = static_cast<float>(layout.number_font_px);
    const auto draw_entry = [&](const CandidateItemLayout& item, COLORREF number, COLORREF ink) {
        canvas.text(std::to_wstring(item.page_number), item.number_bounds, number, number_px, FW_NORMAL,
                    DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX, mono);
        canvas.text(item.display_text, item.text_bounds, ink, size, FW_NORMAL, candidate_text_draw_flags(item.truncated), mono);
    };
    const auto phosphor = [&](const CandidateItemLayout& item, COLORREF number, COLORREF ink) {
        // A faint bloom: the text smeared a pixel each way, under itself.
        if (material && screen) {
            canvas.push_layer({}, 0.22f);
            for (const auto& offset : {std::pair{-1, 0}, std::pair{1, 0}, std::pair{0, -1}, std::pair{0, 1}}) {
                CandidateItemLayout ghost = item;
                const int dx = static_cast<int>(std::lround(offset.first * u));
                const int dy = static_cast<int>(std::lround(offset.second * u));
                OffsetRect(&ghost.number_bounds, dx, dy);
                OffsetRect(&ghost.text_bounds, dx, dy);
                draw_entry(ghost, number, ink);
            }
            canvas.pop_layer();
        }
        draw_entry(item, number, ink);
    };
    for (const auto& item : layout.items) {
        const COLORREF ink = item.featured ? palette.text : palette.text_muted;
        if (candidate_paint::is_empty(block) || !overlaps(item.bounds, block)) {
            phosphor(item, palette.number_text, ink);
            continue;
        }
        // In the block the entry is reversed; outside it, as printed.
        RECT area = item.bounds;
        InflateRect(&area, static_cast<int>(size), static_cast<int>(size));
        const auto shape = rect_shape(block);
        canvas.push_layer_outside(shape, area);
        phosphor(item, palette.number_text, ink);
        canvas.pop_layer();
        canvas.push_layer(shape);
        draw_entry(item, palette.focus_number_text, palette.focus_text);
        canvas.pop_layer();
    }

    // Scanlines across the glass.
    if (material && screen) {
        canvas.push_layer({}, 0.35f);
        const float pitch = (std::max)(2.0f, std::round(3.0f * u));
        const float inset = radius;
        for (float y = panel.top + inset; y < panel.bottom - inset; y += pitch)
            canvas.line(static_cast<float>(panel.left) + 1.0f, y + 0.5f, static_cast<float>(panel.right) - 1.0f, y + 0.5f,
                        palette.divider, 1.0f);
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
