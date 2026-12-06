// Letter: a sheet of red-ruled letter paper (八行笺), written the classical
// way: every candidate is a column read top to bottom, the columns run right
// to left, and the vermilion rules between them carry on across the sheet
// even where no candidate stands. The current choice is the first column on
// the right, written a size up in full ink, its number under a vermilion seal;
// the others are in lighter ink with a small vermilion figure at their head.
// A faint wash of ink glides to the column under the pointer.
//
// Characters are written in KaiTi (brush script). Chinese punctuation takes
// its vertical forms; Latin letters and digits stand upright, a little closer.
#include "layout_core.h"
#include "paint_core.h"

#include <algorithm>
#include <cmath>

namespace localpinyin::candidate_styles {

using namespace candidate_layout;

namespace {

// The longest column, in characters, before it is cut with "︙".
constexpr int kMaxCells = 8;

std::vector<std::wstring> letter_glyphs(const std::wstring& text) {
    std::vector<std::wstring> result;
    for (size_t index = 0; index < text.size(); ++index) {
        if (text[index] >= 0xD800 && text[index] <= 0xDBFF && index + 1 < text.size()) {
            result.push_back(text.substr(index, 2));
            ++index;
        } else if (text[index] != L' ') {
            result.emplace_back(1, text[index]);
        }
    }
    return result;
}

// Latin letters, digits and other narrow characters take less of the column.
bool narrow(const std::wstring& glyph) noexcept {
    return glyph.size() == 1 && glyph[0] < 0x1100;
}

// Chinese punctuation in its vertical presentation form.
std::wstring vertical_form(const std::wstring& glyph) {
    if (glyph.size() != 1) return glyph;
    switch (glyph[0]) {
        case L'，': return L"︐";
        case L'、': return L"︑";
        case L'。': return L"︒";
        case L'：': return L"︓";
        case L'；': return L"︔";
        case L'！': return L"︕";
        case L'？': return L"︖";
        case L'（': return L"︵";
        case L'）': return L"︶";
        case L'《': return L"︽";
        case L'》': return L"︾";
        case L'「': return L"﹁";
        case L'」': return L"﹂";
        case L'“': return L"﹁";
        case L'”': return L"﹂";
        case L'…': return L"︙";
        case L'—': return L"︱";
        default: return glyph;
    }
}

int advance(const std::wstring& glyph, int cell) noexcept { return narrow(glyph) ? cell * 3 / 5 : cell; }

int column_extent(const std::wstring& text, int cell) {
    int total = 0;
    for (const auto& glyph : letter_glyphs(text)) total += advance(glyph, cell);
    return (std::max)(total, cell);
}

}  // namespace

CandidateLayoutResult layout_letter(const CandidateLayoutInput& input) {
    CandidateLayoutResult result;
    result.style = CandidateStyle::Letter;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();

    const int max_width = (std::min)(f.dip(640), f.work_width());
    const int margin = f.dip(kShadowMarginDip);
    const int side = f.fit(12, 48);
    const ControlMetrics controls{f.fit(22, 12), f.fit(30, 14), f.fit(2, 160)};
    result.composition_font_px = f.dip(12);
    result.candidate_font_px = f.candidate_font_px();
    // The current column is written a size up.
    result.focus_font_px = result.candidate_font_px * 23 / 20;
    result.number_font_px = candidate_number_font_px(result.candidate_font_px, result.dpi);
    result.hint_font_px = f.dip(11);
    result.number_face = CandidateFontFace::Numeral;
    const int query_height = f.dip(28);
    // Every column has the current column's width and character cells, so
    // the characters of neighboring columns sit level, as on ruled paper.
    const int column_width = result.focus_font_px + f.fit(16, 96);
    const int cell = result.focus_font_px * 27 / 25;
    const int seal = result.number_font_px + f.dip(8);
    const int head = f.dip(6) + seal + f.dip(6);
    // Ink stops short of the bottom rule.
    const int foot = f.dip(8);
    const int bottom_space = f.dip(12);
    const int inner_max = (std::max)(1, max_width - side * 2);

    // One height for every page: the longest candidate's column, at most
    // kMaxCells characters, and no taller than the work area allows.
    int longest = cell;
    for (size_t i = 0; i < count; ++i) longest = (std::max)(longest, column_extent(f.text(i), cell));
    const int room = f.work_height() - query_height - head - foot - bottom_space;
    const int content = clamp_int((std::min)(longest, cell * kMaxCells), 1, (std::max)(1, room));
    const int panel_height = (std::min)(query_height + head + content + foot + bottom_space, f.work_height());

    const auto slice = apply_pages(result, input,
        paginate(count, inner_max, 0, [&](size_t, bool) { return column_width; }), count);
    const size_t shown = slice.end - slice.begin;
    const int used = static_cast<int>(shown) * column_width;
    const int controls_space = controls_width(result.paging_visible, input.settings_button, controls);
    const int query_needed = f.composition_width(result.composition_font_px) + f.dip(16) + controls_space + f.dip(12);
    int inner_width = clamp_int((std::max)(used, query_needed), (std::min)(f.dip(160), inner_max), inner_max);
    // The sheet is ruled in whole columns, the empty ones included.
    if (used <= inner_width && column_width > 0) {
        const int columns_up = (inner_width + column_width - 1) / column_width;
        inner_width = columns_up * column_width <= inner_max ? columns_up * column_width
                                                             : (std::max)(used, inner_max / column_width * column_width);
    }
    set_panel(result, margin, inner_width + side * 2, panel_height);
    result.panel_padding_px = side;
    result.item_gap_px = 0;
    result.corner_radius = f.dip(6);
    result.selected_corner_radius = f.dip(3);
    result.chip_corner_radius = f.dip(3);

    const RECT& panel = result.panel_rect;
    const int left = panel.left + side;
    const int right = panel.right - side;
    const int query_bottom = (std::min)(static_cast<int>(panel.top) + query_height, static_cast<int>(panel.bottom));
    result.query_rect = RECT{panel.left, panel.top, panel.right, query_bottom};
    // The pinyin heads the sheet on the right, over the current column; the
    // page controls and the gear sit at the left.
    const int controls_right = (std::min)(right, left + controls_space);
    const int controls_left = place_controls(result, input, controls_right, panel.top + query_height / 2 + f.dip(1), controls);
    (void)controls_left;
    const int composition_left = (std::max)(controls_right + f.dip(10),
        right - f.composition_width(result.composition_font_px) - f.dip(10));
    result.composition_rect = RECT{(std::min)(composition_left, right), panel.top + f.dip(2), right, query_bottom};

    const int area_top = query_bottom;
    const int area_bottom = (std::max)(area_top + 1, static_cast<int>(panel.bottom) - bottom_space);
    result.candidate_area_rect = RECT{left, area_top, right, area_bottom};
    result.focus_rect = result.candidate_area_rect;
    // The ruled frame: the whole sheet below the pinyin.
    result.rail_rect = RECT{left, area_top, right, area_bottom};

    const bool fits = used <= inner_width;
    int x = right;
    for (size_t i = slice.begin; i < slice.end; ++i) {
        CandidateItemLayout item;
        item.candidate_index = i;
        item.page_number = i - slice.begin + 1;
        item.selected = i == slice.selection;
        item.featured = i == slice.focus;
        item.display_text = input.candidate_texts[i];
        item.number_gap_px = 0;
        const int width = fits ? column_width : squeezed_width(inner_width, 0, shown);
        item.bounds = RECT{x - width, area_top, x, area_bottom};
        item.horizontal_padding_px = (width - result.focus_font_px) / 2;
        const int seal_top = (std::min)(area_top + f.dip(6), area_bottom);
        item.number_bounds = RECT{x - width, seal_top, x, (std::min)(seal_top + seal, area_bottom)};
        const int text_top = (std::min)(static_cast<int>(item.number_bounds.bottom) + f.dip(6), area_bottom);
        const int ink_bottom = (std::max)(text_top, area_bottom - foot);
        item.text_bounds = RECT{x - width, text_top, x, ink_bottom};

        // Down the column; a column too long ends in "︙".
        const auto glyphs = letter_glyphs(item.display_text);
        const int available = ink_bottom - text_top;
        const int extent = column_extent(item.display_text, cell);
        const bool cut = extent > available;
        int y = text_top;
        for (const auto& glyph : glyphs) {
            const int step = advance(glyph, cell);
            if (cut && y + step + cell > ink_bottom) break;
            item.tiles.push_back(CandidateTile{RECT{x - width, y, x, y + step}, vertical_form(glyph)});
            y += step;
        }
        if (cut) item.tiles.push_back(CandidateTile{RECT{x - width, y, x, (std::min)(y + cell, ink_bottom)}, L"︙"});
        item.candidate_text_width_px = extent;
        item.text_available_width_px = available;
        item.truncated = cut || width < result.focus_font_px;
        result.items.push_back(std::move(item));
        x -= width;
    }
    // The current column, the first on the right, sits under the caret.
    place_near_caret(result, input, result.items.empty() ? result.composition_rect.left
                                                         : static_cast<int>(result.items.front().bounds.left));
    return result;
}

RECT marker_letter(const CandidateLayoutResult& layout, std::optional<size_t> hovered) {
    // The wash lies behind the column's characters.
    const CandidateItemLayout* item = hovered ? candidate_paint::item_for(layout, *hovered) : nullptr;
    if (!item) item = candidate_paint::selected_item(layout);
    if (!item) return RECT{};
    RECT wash = item->text_bounds;
    InflateRect(&wash, -(std::max)(1, static_cast<int>(item->horizontal_padding_px / 2)), 0);
    wash.top = (std::max)(item->number_bounds.top, wash.top - static_cast<LONG>(layout.number_font_px / 3));
    return wash;
}

void paint_letter(const CandidatePaintContext& context) {
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& palette = context.palette;
    const auto& state = context.state;
    const float u = candidate_paint::unit(layout);
    const bool material = !palette.high_contrast;
    const RECT& panel = layout.panel_rect;
    const wchar_t* brush = candidate_font_family(CandidateFontFace::Brush);
    const wchar_t* numeral = candidate_font_family(CandidateFontFace::Numeral);

    // The sheet, a little warmer at the top.
    if (material) canvas.rounded_gradient(panel, static_cast<float>(layout.corner_radius), palette.surface_top, palette.background);
    else canvas.rounded(panel, static_cast<float>(layout.corner_radius), palette.background, palette.background);
    canvas.outline(panel, static_cast<float>(layout.corner_radius), palette.border, 1.0f);

    // Vermilion rules: the frame, and a rule between every column, carried
    // on across the empty part of the sheet.
    const RECT& sheet = layout.rail_rect;
    if (!candidate_paint::is_empty(sheet)) {
        const float top = static_cast<float>(sheet.top) + 0.5f;
        const float bottom = static_cast<float>(sheet.bottom) - 0.5f;
        canvas.line(static_cast<float>(sheet.left), top, static_cast<float>(sheet.right), top, palette.divider, (std::max)(1.0f, 1.5f * u));
        canvas.line(static_cast<float>(sheet.left), bottom, static_cast<float>(sheet.right), bottom, palette.divider, (std::max)(1.0f, 1.5f * u));
        const int step = layout.items.empty() ? 0 : static_cast<int>(layout.items.front().bounds.right - layout.items.front().bounds.left);
        if (step > 0) {
            for (int x = sheet.right; x >= sheet.left; x -= step) {
                const float rx = static_cast<float>(x) + 0.5f;
                canvas.line(rx, top, rx, bottom, palette.divider, 1.0f);
            }
            canvas.line(static_cast<float>(sheet.left) + 0.5f, top, static_cast<float>(sheet.left) + 0.5f, bottom, palette.divider, 1.0f);
        }
    }

    candidate_paint::query_text(context, layout.composition_rect, static_cast<float>(layout.composition_font_px),
                                FW_NORMAL, palette.composition_text, palette.separator_text, palette.caret);
    candidate_paint::page_controls(context, 3.0f * u, palette.focus_bar);
    candidate_paint::settings_gear(context, 3.0f * u);

    for (const auto& item : layout.items) {
        const bool pressed = state.pressed == item.candidate_index;
        if (pressed) canvas.rounded_fill(item.text_bounds, 2.0f * u, palette.pressed_background, 1.0f);
    }
    // The wash of ink, where the window's animation has it.
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    const RECT wash = !candidate_paint::is_empty(state.marker) ? state.marker : marker_letter(layout, std::nullopt);
    if (!candidate_paint::is_empty(wash))
        canvas.rounded_fill(wash, 3.0f * u, state.hovered && state.hovered != (chosen ? chosen->candidate_index : SIZE_MAX)
                                                ? palette.hover_background : palette.chip_background, 1.0f);

    for (const auto& item : layout.items) {
        const bool current = item.featured;
        const bool hovered = state.hovered == item.candidate_index;
        // The seal: a vermilion square with the figure cut in white; the
        // others carry a small vermilion figure.
        const RECT& head = item.number_bounds;
        if (current) {
            const int side = (std::min)(static_cast<int>(head.bottom - head.top), static_cast<int>(head.right - head.left) - 2);
            if (side > 2) {
                const int cx = (head.left + head.right) / 2;
                const RECT stamp{cx - side / 2, head.top, cx - side / 2 + side, head.top + side};
                if (material) canvas.rounded_gradient(stamp, 2.0f * u, palette.focus_top, palette.focus_background);
                else canvas.rounded(stamp, 2.0f * u, palette.focus_background, palette.focus_background);
                canvas.outline(stamp, 2.0f * u, palette.focus_border, 1.0f);
                canvas.text(std::to_wstring(item.page_number), stamp, palette.focus_number_text,
                            static_cast<float>(layout.number_font_px), FW_SEMIBOLD,
                            DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX, numeral);
            }
        } else {
            canvas.text(std::to_wstring(item.page_number), head, palette.number_text,
                        static_cast<float>(layout.number_font_px), FW_SEMIBOLD,
                        DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX, numeral);
        }
        const float size = static_cast<float>(current ? layout.focus_font_px : layout.candidate_font_px);
        const COLORREF ink = current ? palette.focus_text : hovered ? palette.text : palette.text_muted;
        for (const auto& tile : item.tiles) {
            const bool upright = narrow(tile.text);
            canvas.text(tile.text, tile.rect, ink, upright ? size * 0.8f : size, FW_NORMAL,
                        DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX, upright ? numeral : brush);
        }
    }
}

}  // namespace localpinyin::candidate_styles
