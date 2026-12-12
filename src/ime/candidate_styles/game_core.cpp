#include "game_core.h"

#include <algorithm>
#include <cmath>
#include <climits>

namespace localpinyin::candidate_styles {

namespace game {

using namespace candidate_layout;

COLORREF blend(COLORREF under, COLORREF over, float alpha) noexcept {
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    const auto channel = [alpha](int a, int b) { return static_cast<BYTE>(std::lround(a + (b - a) * alpha)); };
    return RGB(channel(GetRValue(under), GetRValue(over)), channel(GetGValue(under), GetGValue(over)),
               channel(GetBValue(under), GetBValue(over)));
}

float bezier(float x1, float y1, float x2, float y2, float t) noexcept {
    t = std::clamp(t, 0.0f, 1.0f);
    if (t <= 0.0f || t >= 1.0f) return t;
    const auto curve = [](float a, float b, float u) {
        const float v = 1.0f - u;
        return 3.0f * v * v * u * a + 3.0f * v * u * u * b + u * u * u;
    };
    // x(u) rises monotonically for these curves: bisect for the u at time t.
    float low = 0.0f, high = 1.0f, u = t;
    for (int i = 0; i < 24; ++i) {
        u = (low + high) / 2.0f;
        if (curve(x1, x2, u) < t) low = u;
        else high = u;
    }
    return curve(y1, y2, u);
}

float steps(int n, float t) noexcept {
    n = (std::max)(1, n);
    t = std::clamp(t, 0.0f, 1.0f);
    return t >= 1.0f ? 1.0f : std::floor(t * n) / n;
}

float spring(float zeta, float omega, float ms) noexcept {
    const float t = (std::max)(0.0f, ms) / 1000.0f;
    zeta = std::clamp(zeta, 0.05f, 0.99f);
    const float damped = omega * std::sqrt(1.0f - zeta * zeta);
    return 1.0f - std::exp(-zeta * omega * t) * (std::cos(damped * t) + zeta * omega / damped * std::sin(damped * t));
}

float progress(float ms, float duration_ms) noexcept {
    return duration_ms <= 0.0f ? 1.0f : std::clamp(ms / duration_ms, 0.0f, 1.0f);
}

int Scale::px(float plan) const noexcept {
    return static_cast<int>(std::lround(plan * s));
}

Scale scale_of(const CandidateLayoutResult& layout) noexcept {
    return Scale{layout.game_scale > 0.0f ? layout.game_scale : static_cast<float>(layout.dpi) / 96.0f};
}

bool Beat::fresh(size_t slot, const std::wstring& text) const {
    return live() && (slot >= previous.size() || previous[slot] != text);
}

Beat beat_of(const CandidatePaintState& state) {
    Beat beat;
    if (state.reveal_ms >= kRevealAtRestMs) return beat;
    beat.ms = static_cast<float>(state.reveal_ms);
    beat.opened = state.previous_texts.empty();
    beat.previous = state.previous_texts;
    return beat;
}

float focus_progress(const CandidatePaintState& state) noexcept {
    return std::clamp(state.marker_progress, 0.0f, 1.0f);
}

float scale_for(const CandidateLayoutInput& input) {
    const float dpi = static_cast<float>((std::max)(1, input.dpi)) / 96.0f;
    return dpi * static_cast<float>(candidate_text_size_dip(input.options.text_size)) / 18.0f;
}

float fit_scale(float scale, int work_width, float width, float margin) {
    // A board wider than the work area shrinks to fit it, to half size at most.
    const float natural = (width + 2.0f * margin) * scale;
    if (work_width <= 0 || natural <= work_width) return scale;
    return scale * std::clamp(static_cast<float>(work_width) / natural, 0.5f, 1.0f);
}

void set_fonts(CandidateLayoutResult& result, const Scale& sc, float font, int weight) {
    result.game_scale = sc.s;
    result.candidate_font_px = (std::max)(1, sc.px(font));
    result.focus_font_px = result.candidate_font_px;
    result.item_weight = weight;
    result.focus_weight = weight;
    result.composition_font_px = (std::max)(1, sc.px(15));
    result.number_font_px = (std::max)(1, sc.px(11));
    result.hint_font_px = (std::max)(1, sc.px(11));
}

CandidateLayoutResult layout_row(const CandidateLayoutInput& input, const RowSpec& spec) {
    CandidateLayoutResult result;
    result.style = spec.style;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();
    const Scale sc{fit_scale(scale_for(input), f.work_width(), spec.min_width, spec.margin)};
    set_fonts(result, sc, spec.font, spec.weight);

    const int margin = sc.px(spec.margin);
    // The shadow may leave a very narrow work area; the panel never does.
    const int room = f.work_width() - margin * 2;
    const int max_width = (std::max)(1, (std::min)(sc.px(spec.max_width), room >= sc.px(160) ? room : f.work_width()));
    const int pad_left = sc.px(spec.pad_left), pad_right = sc.px(spec.pad_right);
    const int gap = sc.px(spec.gap);
    const ControlMetrics controls{(std::max)(1, sc.px(spec.button)), sc.px(spec.button_gap), sc.px(spec.button_gap)};
    // Room for the page buttons is kept even on one page, so the window does
    // not change width when a second page appears.
    const int reserve = controls_width(true, input.settings_button, controls) + gap;
    const int lead = sc.px(spec.lead), number = sc.px(spec.number), number_gap = spec.number > 0 ? sc.px(spec.number_gap) : 0;
    const int trail = sc.px(spec.trail), extra = sc.px(spec.extra), chip_min = sc.px(spec.chip_min);

    std::vector<int> text_widths(count);
    for (size_t i = 0; i < count; ++i) text_widths[i] = f.candidate_width(i, result.candidate_font_px, spec.weight);
    const auto chip_width = [&](size_t i) {
        return (std::max)(chip_min, lead + number + number_gap + text_widths[i] + trail + extra);
    };
    const int available = (std::max)(1, max_width - pad_left - pad_right - reserve);
    const auto slice = apply_pages(result, input,
        paginate(count, available, gap, [&](size_t i, bool) { return chip_width(i); }, false, spec.per_page), count);

    int used = 0;
    for (size_t i = slice.begin; i < slice.end; ++i) used += (used ? gap : 0) + chip_width(i);
    const int header_needed = sc.px(spec.header_pad) * 2 + f.composition_width(result.composition_font_px) + sc.px(120);
    const int panel_width = clamp_int((std::max)({sc.px(spec.min_width), pad_left + used + reserve + pad_right, header_needed}),
                                      (std::min)(sc.px(160), max_width), max_width);
    const int header = sc.px(spec.header), footer = sc.px(spec.footer);
    const int chip_height = sc.px(spec.chip_height);
    const int panel_height = (std::min)(header + sc.px(spec.pad_top) + chip_height + sc.px(spec.pad_bottom) + footer,
                                        f.work_height());
    set_panel(result, margin, panel_width, panel_height);
    result.corner_radius = sc.px(spec.corner_radius);
    result.selected_corner_radius = result.corner_radius;
    result.chip_corner_radius = result.corner_radius;
    result.panel_padding_px = pad_left;
    result.item_gap_px = gap;

    const RECT& panel = result.panel_rect;
    result.query_rect = RECT{panel.left, panel.top, panel.right, panel.top + header};
    result.composition_rect = RECT{panel.left + sc.px(spec.header_pad), panel.top, panel.right - sc.px(spec.header_pad),
                                   panel.top + header};
    const int row_top = panel.top + header + sc.px(spec.pad_top);
    const int row_bottom = row_top + chip_height;
    result.candidate_area_rect = RECT{panel.left + pad_left, row_top, panel.right - pad_right, row_bottom};
    result.focus_rect = result.candidate_area_rect;
    result.footer_rect = RECT{panel.left, (std::min)(static_cast<int>(panel.bottom), row_bottom + sc.px(spec.pad_bottom)),
                              panel.right, panel.bottom};
    place_controls(result, input, panel.right - pad_right, (row_top + row_bottom) / 2, controls);

    const int row_room = (std::max)(0, static_cast<int>(panel.right - panel.left) - pad_right - reserve - pad_left);
    const bool fits = used <= row_room;
    const size_t shown = slice.end - slice.begin;
    // Squeezed (a host's own page on a tiny screen), the gaps give way first.
    const int n = static_cast<int>((std::max)(size_t{1}, shown));
    const int step_gap = fits ? gap : (std::min)(gap, (std::max)(0, (row_room - n) / (std::max)(1, n - 1)));
    int x = panel.left + pad_left;
    for (size_t i = slice.begin; i < slice.end; ++i) {
        CandidateItemLayout item;
        item.candidate_index = i;
        item.page_number = i - slice.begin + 1;
        item.selected = i == slice.selection;
        item.featured = i == slice.focus;
        item.display_text = input.candidate_texts[i];
        item.candidate_text_width_px = text_widths[i];
        item.horizontal_padding_px = lead;
        item.number_gap_px = number_gap;
        const int width = fits ? chip_width(i) : (std::max)(1, squeezed_width(row_room, step_gap, shown));
        item.bounds = RECT{x, row_top, x + width, row_bottom};
        if (number > 0) {
            const int cy = (row_top + row_bottom) / 2;
            item.number_bounds = RECT{x + lead, cy - number / 2, (std::min)(x + lead + number, x + width), cy - number / 2 + number};
            item.number_text_width_px = number;
            const int text_left = (std::min)(static_cast<int>(item.number_bounds.right) + number_gap, x + width);
            item.text_bounds = RECT{text_left, row_top, (std::max)(text_left, x + width - trail - extra), row_bottom};
        } else {
            item.number_bounds = RECT{x + sc.px(spec.corner_x), row_top + sc.px(spec.corner_y),
                                      x + sc.px(spec.corner_x + spec.corner_w), row_top + sc.px(spec.corner_y + spec.corner_h)};
            item.number_text_width_px = sc.px(spec.corner_w);
            item.text_bounds = RECT{x + lead, row_top, (std::max)(x + lead, x + width - trail - extra), row_bottom};
        }
        finish_item(item);
        result.items.push_back(std::move(item));
        x += width + step_gap;
    }
    place_near_caret(result, input, result.composition_rect.left);
    return result;
}

CandidateLayoutResult layout_column(const CandidateLayoutInput& input, const ColumnSpec& spec) {
    CandidateLayoutResult result;
    result.style = spec.style;
    result.dpi = (std::max)(1, input.dpi);
    const auto frame = Frame::begin(input);
    if (!frame) return result;
    const Frame& f = *frame;
    const size_t count = f.count();
    const Scale sc{fit_scale(scale_for(input), f.work_width(), spec.min_width, spec.margin)};
    set_fonts(result, sc, spec.font, spec.weight);

    const int margin = sc.px(spec.margin);
    // The shadow may leave a very narrow work area; the panel never does.
    const int room = f.work_width() - margin * 2;
    const int max_width = (std::max)(1, (std::min)(sc.px(spec.max_width), room >= sc.px(160) ? room : f.work_width()));
    const int lead = sc.px(spec.lead), number = sc.px(spec.number), number_gap = sc.px(spec.number_gap);
    const int trail = sc.px(spec.trail), extra = sc.px(spec.extra);
    int side = sc.px(spec.side);
    const int pad_left = sc.px(spec.pad_left), pad_right = sc.px(spec.pad_right);
    std::vector<int> text_widths(count);
    for (size_t i = 0; i < count; ++i) text_widths[i] = f.candidate_width(i, result.candidate_font_px, spec.weight);
    const auto slice = apply_pages(result, input, paginate(count, INT_MAX / 4, 0, [](size_t, bool) { return 1; }, false,
                                                           spec.per_page), count);
    int widest = 0;
    for (size_t i = slice.begin; i < slice.end; ++i)
        widest = (std::max)(widest, lead + number + number_gap + text_widths[i] + trail + extra);
    const ControlMetrics controls{(std::max)(1, sc.px(spec.button)), sc.px(spec.button_gap), sc.px(spec.button_gap)};
    const int header_needed = sc.px(spec.header_pad) + f.composition_width(result.composition_font_px) + sc.px(24) +
                              controls_width(true, input.settings_button, controls) + sc.px(spec.button_right) +
                              sc.px(spec.header_extra);
    const int panel_width = clamp_int((std::max)({sc.px(spec.min_width), side + pad_left + widest + pad_right, header_needed}),
                                      (std::min)(sc.px(160), max_width), max_width);
    // On a narrow screen the side panel gives way to the rows.
    if (side > 0 && panel_width - side - pad_left - pad_right < (std::min)(widest, sc.px(180))) side = 0;
    const size_t shown = slice.end - slice.begin;
    // The fullest page sets the height, so the window keeps it while paging.
    size_t fullest = shown;
    for (size_t page = 0; page < result.page_indices.size(); ++page) {
        const size_t start = result.page_indices[page];
        const size_t end = page + 1 < result.page_indices.size() ? result.page_indices[page + 1] : count;
        if (end > start) fullest = (std::max)(fullest, end - start);
    }
    const int header = sc.px(spec.header), footer = sc.px(spec.footer);
    // Rows give up height when the work area is too short for them all.
    const int row_gap = sc.px(spec.row_gap);
    const int fixed = header + footer + sc.px(spec.pad_top) + sc.px(spec.pad_bottom) +
                      row_gap * static_cast<int>(fullest > 0 ? fullest - 1 : 0);
    const int row_height = (std::max)(1, (std::min)(sc.px(spec.row_height),
                                                    (f.work_height() - fixed) / static_cast<int>((std::max)(size_t{1}, fullest))));
    const auto rows_for = [&](size_t n) { return static_cast<int>(n) * row_height + static_cast<int>(n > 0 ? n - 1 : 0) * row_gap; };
    const int rows = rows_for(shown);
    const int body = (std::max)(sc.px(spec.pad_top) + rows_for(fullest) + sc.px(spec.pad_bottom),
                                side > 0 ? (std::min)(sc.px(spec.side_min_height), f.work_height() - header - footer) : 0);
    set_panel(result, margin, panel_width, (std::min)(header + body + footer, f.work_height()));
    result.corner_radius = sc.px(spec.corner_radius);
    result.selected_corner_radius = result.corner_radius;
    result.chip_corner_radius = result.corner_radius;
    result.panel_padding_px = pad_left;
    result.row_gap_px = row_gap;

    const RECT& panel = result.panel_rect;
    result.query_rect = RECT{panel.left, panel.top, panel.right, panel.top + header};
    const int controls_left = place_controls(result, input, panel.right - sc.px(spec.button_right), panel.top + header / 2, controls);
    result.composition_rect = RECT{panel.left + sc.px(spec.header_pad), panel.top, (std::max)(panel.left + sc.px(spec.header_pad),
                                   static_cast<LONG>(controls_left - sc.px(8))), panel.top + header};
    const int body_top = panel.top + header;
    const int left = panel.left + side + pad_left, right = panel.right - pad_right;
    result.candidate_area_rect = RECT{left, body_top + sc.px(spec.pad_top), right, body_top + sc.px(spec.pad_top) + rows};
    result.focus_rect = result.candidate_area_rect;
    result.footer_rect = RECT{panel.left, (std::max)(static_cast<int>(panel.top), static_cast<int>(panel.bottom) - footer),
                              panel.right, panel.bottom};

    int y = body_top + sc.px(spec.pad_top);
    for (size_t i = slice.begin; i < slice.end; ++i) {
        CandidateItemLayout item;
        item.candidate_index = i;
        item.page_number = i - slice.begin + 1;
        item.selected = i == slice.selection;
        item.featured = i == slice.focus;
        item.display_text = input.candidate_texts[i];
        item.candidate_text_width_px = text_widths[i];
        item.number_text_width_px = number;
        item.horizontal_padding_px = lead;
        item.number_gap_px = number_gap;
        item.bounds = RECT{left, y, right, y + row_height};
        item.number_bounds = RECT{left + lead, y, (std::min)(left + lead + number, right), y + row_height};
        const int text_left = (std::min)(static_cast<int>(item.number_bounds.right) + number_gap, right);
        item.text_bounds = RECT{text_left, y, (std::max)(text_left, right - trail - extra), y + row_height};
        finish_item(item);
        result.items.push_back(std::move(item));
        y += row_height + row_gap;
    }
    place_near_caret(result, input, result.composition_rect.left);
    return result;
}

int label(ModernRenderer& canvas, const Scale& scale, std::wstring_view text, const RECT& bounds, COLORREF color,
          float size, int weight, std::wstring_view family, UINT flags, float opacity) {
    if (text.empty()) return 0;
    canvas.text(text, bounds, color, scale.f(size), weight, flags, family, opacity);
    return canvas.measure_text(text, scale.f(size), weight, family);
}

int label_width(ModernRenderer& canvas, const Scale& scale, std::wstring_view text, float size, int weight,
                std::wstring_view family) {
    return canvas.measure_text(text, scale.f(size), weight, family);
}

std::wstring fit_tail(ModernRenderer& canvas, const Scale& scale, const std::wstring& text, int width, float size,
                      int weight, std::wstring_view family) {
    if (width <= 0 || label_width(canvas, scale, text, size, weight, family) <= width) return text;
    size_t low = 1, high = text.size();  // characters dropped from the front
    while (low < high) {
        const size_t mid = (low + high) / 2;
        if (label_width(canvas, scale, L"\u2026" + text.substr(mid), size, weight, family) <= width) high = mid;
        else low = mid + 1;
    }
    return L"\u2026" + text.substr((std::min)(low, text.size()));
}

std::wstring fit_head(ModernRenderer& canvas, const Scale& scale, const std::wstring& text, int width, float size,
                      int weight, std::wstring_view family) {
    if (width <= 0 || label_width(canvas, scale, text, size, weight, family) <= width) return text;
    size_t low = 0, high = text.size() - 1;  // characters kept
    while (low < high) {
        const size_t mid = (low + high + 1) / 2;
        if (label_width(canvas, scale, text.substr(0, mid) + L"\u2026", size, weight, family) <= width) low = mid;
        else high = mid - 1;
    }
    return text.substr(0, low) + L"\u2026";
}

void candidate_text(const CandidatePaintContext& context, const CandidateItemLayout& item, const RECT& bounds,
                    COLORREF color, float opacity, std::wstring_view family) {
    context.canvas.text(item.display_text, bounds, color, static_cast<float>(context.layout.candidate_font_px),
                        context.layout.item_weight, candidate_text_draw_flags(item.truncated), family, opacity);
}

RECT box(float left, float top, float right, float bottom) noexcept {
    return RECT{static_cast<LONG>(std::lround(left)), static_cast<LONG>(std::lround(top)),
                static_cast<LONG>(std::lround(right)), static_cast<LONG>(std::lround(bottom))};
}

RECT offset(RECT rect, int dx, int dy) noexcept {
    OffsetRect(&rect, dx, dy);
    return rect;
}

RECT inflate(RECT rect, int dx, int dy) noexcept {
    InflateRect(&rect, dx, dy);
    return rect;
}

std::vector<D2D1_POINT_2F> rect_points(const RECT& r) noexcept {
    const float l = static_cast<float>(r.left), t = static_cast<float>(r.top);
    const float rr = static_cast<float>(r.right), b = static_cast<float>(r.bottom);
    return {{l, t}, {rr, t}, {rr, b}, {l, b}};
}

std::vector<D2D1_POINT_2F> slanted(const RECT& r, float lean) noexcept {
    const float l = static_cast<float>(r.left), t = static_cast<float>(r.top);
    const float rr = static_cast<float>(r.right), b = static_cast<float>(r.bottom);
    const float half = lean / 2.0f;
    return {{l + half, t}, {rr + half, t}, {rr - half, b}, {l - half, b}};
}

void frame(ModernRenderer& canvas, const RECT& r, COLORREF color, float width) {
    const int w = (std::max)(1, static_cast<int>(std::lround(width)));
    canvas.fill(RECT{r.left, r.top, r.right, (std::min)(r.bottom, r.top + w)}, color);
    canvas.fill(RECT{r.left, (std::max)(r.top, r.bottom - w), r.right, r.bottom}, color);
    canvas.fill(RECT{r.left, r.top, (std::min)(r.right, r.left + w), r.bottom}, color);
    canvas.fill(RECT{(std::max)(r.left, r.right - w), r.top, r.right, r.bottom}, color);
}

void bevel(ModernRenderer& canvas, const RECT& r, COLORREF light, COLORREF dark, float width) {
    const int w = (std::max)(1, static_cast<int>(std::lround(width)));
    canvas.fill(RECT{r.left, (std::max)(r.top, r.bottom - w), r.right, r.bottom}, dark);
    canvas.fill(RECT{(std::max)(r.left, r.right - w), r.top, r.right, r.bottom}, dark);
    canvas.fill(RECT{r.left, r.top, r.right - w, (std::min)(r.bottom, r.top + w)}, light);
    canvas.fill(RECT{r.left, r.top, (std::min)(r.right, r.left + w), r.bottom - w}, light);
}

void corner_ticks(ModernRenderer& canvas, const RECT& r, float arm, float width, float outset, COLORREF color,
                  float opacity) {
    const float l = r.left - outset, t = r.top - outset, rr = r.right + outset, b = r.bottom + outset;
    const float half = width / 2.0f;
    const std::vector<std::vector<D2D1_POINT_2F>> marks{
        {{l + half, t + arm}, {l + half, t + half}, {l + arm, t + half}},
        {{rr - arm, t + half}, {rr - half, t + half}, {rr - half, t + arm}},
        {{l + half, b - arm}, {l + half, b - half}, {l + arm, b - half}},
        {{rr - arm, b - half}, {rr - half, b - half}, {rr - half, b - arm}}};
    for (const auto& mark : marks) canvas.polyline(mark, color, width, false, opacity);
}

void dashes(ModernRenderer& canvas, float x1, float y1, float x2, float y2, float dash, float space, COLORREF color,
            float width) {
    const float length = std::hypot(x2 - x1, y2 - y1);
    if (length <= 0.0f || dash <= 0.0f) return;
    const float ux = (x2 - x1) / length, uy = (y2 - y1) / length;
    for (float at = 0.0f; at < length; at += dash + space) {
        const float end = (std::min)(length, at + dash);
        canvas.polyline({{x1 + ux * at, y1 + uy * at}, {x1 + ux * end, y1 + uy * end}}, color, width);
    }
}

void meter(ModernRenderer& canvas, const RECT& track, float fraction, COLORREF empty, COLORREF fill_color) {
    canvas.fill(track, empty);
    fraction = std::clamp(fraction, 0.0f, 1.0f);
    const int width = static_cast<int>(std::lround((track.right - track.left) * fraction));
    if (width > 0) canvas.fill(RECT{track.left, track.top, track.left + width, track.bottom}, fill_color);
}

void checker(ModernRenderer& canvas, const RECT& area, float cell, COLORREF a, COLORREF b) {
    canvas.fill(area, b);
    const int step = (std::max)(1, static_cast<int>(std::lround(cell)));
    for (int y = area.top, row = 0; y < area.bottom; y += step, ++row)
        for (int x = area.left + (row % 2) * step; x < area.right; x += step * 2)
            canvas.fill(RECT{x, y, (std::min)(static_cast<LONG>(x + step), area.right),
                             (std::min)(static_cast<LONG>(y + step), area.bottom)}, a);
}

std::vector<D2D1_POINT_2F> arc_band(float cx, float cy, float inner, float outer, float from_deg, float to_deg,
                                    int segments) {
    std::vector<D2D1_POINT_2F> points;
    segments = (std::max)(2, segments);
    constexpr float kRadians = 3.14159265f / 180.0f;
    for (int i = 0; i <= segments; ++i) {
        const float a = (from_deg + (to_deg - from_deg) * i / segments - 90.0f) * kRadians;
        points.push_back({cx + std::cos(a) * outer, cy + std::sin(a) * outer});
    }
    for (int i = segments; i >= 0; --i) {
        const float a = (from_deg + (to_deg - from_deg) * i / segments - 90.0f) * kRadians;
        points.push_back({cx + std::cos(a) * inner, cy + std::sin(a) * inner});
    }
    return points;
}

void page_buttons(const CandidatePaintContext& context,
                  const std::function<void(const RECT&, int, bool, bool, bool)>& button) {
    const auto& layout = context.layout;
    if (!layout.paging_visible) return;
    for (const int direction : {-1, 1}) {
        const bool enabled = direction < 0 ? layout.has_previous_page : layout.has_next_page;
        const RECT& rect = direction < 0 ? layout.previous_page_rect : layout.next_page_rect;
        const bool hot = enabled && context.state.hot_page_direction == direction;
        const bool pressed = enabled && context.state.pressed_page_direction == direction;
        button(rect, direction, hot, pressed, enabled);
    }
}

void glyph_button(const CandidatePaintContext& context, const RECT& rect, int direction, bool hot, bool pressed,
                  bool enabled, COLORREF fill_color, COLORREF hover, COLORREF ink, float radius, std::wstring_view family,
                  float size, int weight) {
    auto& canvas = context.canvas;
    const Scale sc = scale_of(context.layout);
    if (!enabled) canvas.push_layer({}, 0.3f);
    const COLORREF background = hot || pressed ? hover : fill_color;
    if (radius > 0.0f) canvas.rounded(rect, radius, background, background);
    else canvas.fill(rect, background);
    label(canvas, sc, direction < 0 ? L"‹" : L"›", rect, ink, size, weight, family, kCenter);
    if (!enabled) canvas.pop_layer();
}

void gear(const CandidatePaintContext& context, COLORREF hollow, COLORREF ink, COLORREF hot_ink, COLORREF hot_fill,
          float radius) {
    const auto& layout = context.layout;
    const auto& state = context.state;
    if (!layout.action_button_visible) return;
    auto& canvas = context.canvas;
    const RECT rect = layout.action_button_rect;
    COLORREF fill_color = hollow;
    if (state.settings_hot || state.settings_pressed || state.settings_opening) {
        fill_color = hot_fill;
        if (radius > 0.0f) canvas.rounded(rect, radius, fill_color, fill_color);
        else canvas.fill(rect, fill_color);
    }
    const COLORREF color = state.settings_hot || state.settings_opening ? hot_ink : ink;
    const float cx = (rect.left + rect.right) / 2.0f, cy = (rect.top + rect.bottom) / 2.0f;
    const float u = (rect.right - rect.left) / 24.0f;
    const float stroke = (std::max)(1.2f, u * 1.5f);
    for (int tooth = 0; tooth < 8; ++tooth) {
        const float angle = tooth * 3.14159265f / 4.0f + (state.settings_opening ? state.settings_turn : 0.0f);
        const float c = std::cos(angle), s = std::sin(angle);
        canvas.line(cx + c * u * 5.0f, cy + s * u * 5.0f, cx + c * u * 7.2f, cy + s * u * 7.2f, color, stroke * 1.35f);
    }
    canvas.ellipse(cx, cy, u * 5.6f, u * 5.6f, color);
    canvas.ellipse(cx, cy, u * 5.6f - stroke, u * 5.6f - stroke, fill_color);
    canvas.ellipse(cx, cy, u * 2.2f, u * 2.2f, color);
    canvas.ellipse(cx, cy, u * 2.2f - stroke, u * 2.2f - stroke, fill_color);
}

void paint_plain(const CandidatePaintContext& context) {
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& palette = context.palette;
    const RECT& panel = layout.panel_rect;
    canvas.fill(panel, palette.background);
    frame(canvas, panel, palette.border, 1.0f);
    candidate_paint::query_text(context, layout.composition_rect, static_cast<float>(layout.composition_font_px),
                                FW_NORMAL, palette.composition_text, palette.separator_text, palette.caret);
    for (const auto& item : layout.items) {
        if (item.featured) canvas.fill(item.bounds, palette.focus_background);
        else frame(canvas, item.bounds, palette.chip_border, 1.0f);
        const COLORREF ink = item.featured ? palette.focus_text : palette.text;
        canvas.text(std::to_wstring(item.page_number), item.number_bounds, item.featured ? palette.focus_number_text
                    : palette.number_text, static_cast<float>(layout.number_font_px), FW_NORMAL, kCenter);
        candidate_text(context, item, item.text_bounds, ink);
    }
    candidate_paint::page_controls(context, 0.0f, palette.focus_bar);
    candidate_paint::settings_gear(context, 0.0f);
}

std::wstring page_text(const CandidateLayoutResult& layout) {
    return std::to_wstring(layout.current_page + 1) + L"/" + std::to_wstring((std::max)(size_t{1}, layout.page_indices.size()));
}

std::wstring padded(int value, int width) {
    std::wstring text = std::to_wstring((std::max)(0, value));
    while (static_cast<int>(text.size()) < width) text.insert(text.begin(), L'0');
    return text;
}

std::wstring code_point(const std::wstring& text) {
    if (text.empty()) return {};
    unsigned value = text[0];
    if (value >= 0xD800 && value <= 0xDBFF && text.size() > 1)
        value = 0x10000 + ((value - 0xD800) << 10) + (static_cast<unsigned>(text[1]) - 0xDC00);
    wchar_t buffer[16];
    swprintf_s(buffer, L"U+%04X", value);
    return buffer;
}

}  // namespace game

// The focus: how long a move takes in each style, and its curve.
ULONGLONG game_motion_ms(CandidateStyle style) noexcept {
    switch (style) {
        case CandidateStyle::GameChannel: return 1;      // a hard cut
        case CandidateStyle::GameCraft: return 100;      // two 50 ms ticks
        case CandidateStyle::GameTape: return 83;        // one frame at 12 fps
        case CandidateStyle::GamePrime: return 160;
        case CandidateStyle::GameRansom: return 120;
        case CandidateStyle::GameTurf: return 160;
        case CandidateStyle::GameCards: return 120;
        case CandidateStyle::GameField: return 100;
        case CandidateStyle::GameLoot: return 140;
        case CandidateStyle::GameCrosshair: return 120;
        case CandidateStyle::GameFestival: return 100;
        case CandidateStyle::GameRing: return 120;
        case CandidateStyle::GameHit: return 100;
        case CandidateStyle::GameHack: return 180;
        default: return 140;
    }
}

float game_focus_curve(CandidateStyle style, float t) noexcept {
    using namespace game;
    switch (style) {
        case CandidateStyle::GameChannel: return 1.0f;
        case CandidateStyle::GameCraft: return steps(2, t);
        case CandidateStyle::GameTape: return steps(1, t);
        case CandidateStyle::GamePrime: return bezier(0.16f, 1.0f, 0.3f, 1.0f, t);
        case CandidateStyle::GameRansom: return bezier(0.2f, 1.4f, 0.4f, 1.0f, t);
        case CandidateStyle::GameTurf: return spring(0.6f, 16.0f, t * 400.0f);
        case CandidateStyle::GameCards: return bezier(0.3f, 1.6f, 0.5f, 1.0f, t);
        case CandidateStyle::GameField: return bezier(0.65f, 0.0f, 0.35f, 1.0f, t);
        case CandidateStyle::GameLoot: return bezier(0.2f, 0.6f, 0.3f, 1.0f, t);
        case CandidateStyle::GameCrosshair: return bezier(0.2f, 0.8f, 0.2f, 1.0f, t);
        case CandidateStyle::GameFestival: return bezier(0.2f, 1.3f, 0.4f, 1.0f, t);
        case CandidateStyle::GameRing: return bezier(0.16f, 1.0f, 0.3f, 1.0f, t);
        case CandidateStyle::GameHit: return bezier(0.2f, 0.9f, 0.3f, 1.0f, t);
        case CandidateStyle::GameHack: return steps(3, t);
        default: return t;
    }
}

RECT game_marker_frame(CandidateStyle style, const RECT& from, const RECT& to, float t) noexcept {
    const float eased = game_focus_curve(style, std::clamp(t, 0.0f, 1.0f));
    const auto mix = [eased](LONG a, LONG b) { return static_cast<LONG>(std::lround(a + (b - a) * eased)); };
    return RECT{mix(from.left, to.left), mix(from.top, to.top), mix(from.right, to.right), mix(from.bottom, to.bottom)};
}

}  // namespace localpinyin::candidate_styles
