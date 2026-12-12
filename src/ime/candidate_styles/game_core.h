#pragma once

// Shared by the game styles (game_*.cpp). Each draws one board of the design
// plan "游戏 UI 风格输入法设计图鉴": its candidate window, colors, type and
// motion. They are styles after game interfaces, never a game's marks: no
// logos, characters or proprietary fonts. The Latin faces are OFL fonts
// shipped in <release>\fonts; Chinese is set in Microsoft YaHei UI.
//
// Sizes are the plan's pixels, scaled by Scale: the DPI and the chosen text
// size (the plan is drawn at the standard size, 18 px). Motion follows the
// plan's layers: content changes on the key's own frame; a refresh or focus
// beat lasts at most a few hundred milliseconds; nothing waits for an
// animation, and "Animation effects" off (or high contrast) leaves every
// beat at rest.

#include "layout_core.h"
#include "paint_core.h"
#include "../game_tally.h"

#include <functional>
#include <string>
#include <vector>

namespace localpinyin::candidate_styles::game {

// 0xRRGGBB.
constexpr COLORREF hex(unsigned value) noexcept {
    return RGB((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
}
// `over` at `alpha` (0 to 1) on `under`.
[[nodiscard]] COLORREF blend(COLORREF under, COLORREF over, float alpha) noexcept;

// The plan's fonts (bundled), with the plan's widths and letter spacing.
namespace font {
inline constexpr wchar_t kYaHei[] = L"Microsoft YaHei UI";
inline constexpr wchar_t kSpaceMono[] = L"Space Mono";
inline constexpr wchar_t kArchivoWide[] = L"Archivo;wdth=125;track=14";
inline constexpr wchar_t kDoto[] = L"Doto";
inline constexpr wchar_t kSilkscreen[] = L"Silkscreen";
inline constexpr wchar_t kChakra[] = L"Chakra Petch";
inline constexpr wchar_t kAnton[] = L"Anton";
inline constexpr wchar_t kGrotesk[] = L"Space Grotesk";
inline constexpr wchar_t kArchivoBlack[] = L"Archivo Black";
inline constexpr wchar_t kCourier[] = L"Courier Prime";
inline constexpr wchar_t kBaloo[] = L"Baloo 2";
inline constexpr wchar_t kDmMono[] = L"DM Mono";
inline constexpr wchar_t kVt323[] = L"VT323";
inline constexpr wchar_t kBarlow[] = L"Barlow Condensed";
inline constexpr wchar_t kMartian[] = L"Martian Mono";
inline constexpr wchar_t kTeko[] = L"Teko";
inline constexpr wchar_t kRedHatMono[] = L"Red Hat Mono";
inline constexpr wchar_t kExo[] = L"Exo 2";
inline constexpr wchar_t kAzeret[] = L"Azeret Mono";
inline constexpr wchar_t kKanitItalic[] = L"Kanit;italic";
inline constexpr wchar_t kChivoMono[] = L"Chivo Mono";
inline constexpr wchar_t kTomorrow[] = L"Tomorrow";
inline constexpr wchar_t kFiraCode[] = L"Fira Code";
inline constexpr wchar_t kBebas[] = L"Bebas Neue";
inline constexpr wchar_t kJetBrains[] = L"JetBrains Mono";
inline constexpr wchar_t kSyneMono[] = L"Syne Mono";
}  // namespace font

// The plan's curves. `t` and the results run 0 to 1 (overshooting curves
// pass 1 on the way).
[[nodiscard]] float bezier(float x1, float y1, float x2, float y2, float t) noexcept;
// CSS steps(n): the value jumps at the end of each of n equal parts.
[[nodiscard]] float steps(int n, float t) noexcept;
// A damped spring from 0 to 1 (ζ, ω in 1/s) `ms` after release.
[[nodiscard]] float spring(float zeta, float omega, float ms) noexcept;
// 0 to 1 over `duration_ms`, `ms` after the start.
[[nodiscard]] float progress(float ms, float duration_ms) noexcept;

// Plan pixels to device pixels.
struct Scale {
    float s = 1.0f;
    [[nodiscard]] int px(float plan) const noexcept;
    [[nodiscard]] float f(float plan) const noexcept { return plan * s; }
};
[[nodiscard]] Scale scale_of(const CandidateLayoutResult& layout) noexcept;

// The refresh clock: how long ago the candidates changed, and whether the
// window opened with them (nothing shown before). At rest unless the window
// is animating.
struct Beat {
    float ms = static_cast<float>(kRevealAtRestMs);
    bool opened = false;
    // Whether page slot `slot` shows something new.
    std::vector<std::wstring> previous;
    [[nodiscard]] bool fresh(size_t slot, const std::wstring& text) const;
    [[nodiscard]] bool live() const noexcept { return ms < static_cast<float>(kRevealSpanMs); }
};
[[nodiscard]] Beat beat_of(const CandidatePaintState& state);

// The focus pop: 0 to 1 over the style's motion when the choice just moved,
// otherwise 1.
[[nodiscard]] float focus_progress(const CandidatePaintState& state) noexcept;

// For a style's own layout: the plan's scale for this input (the DPI and the
// text size), and the result's fonts at plan size `font`.
[[nodiscard]] float scale_for(const CandidateLayoutInput& input);
void set_fonts(CandidateLayoutResult& result, const Scale& sc, float font, int weight);
// `scale`, shrunk (to half at most) when a board `width` plan px wide with
// `margin` around it is wider than the work area.
[[nodiscard]] float fit_scale(float scale, int work_width, float width, float margin);

// A horizontal row of candidate chips under a pinyin bar, over a readout bar.
struct RowSpec {
    CandidateStyle style = CandidateStyle::GameTape;
    float margin = 16;          // the window's room around the panel (shadows, ornaments)
    float header = 32;          // the pinyin bar
    float header_pad = 12;      // the pinyin's left inset
    float footer = 30;          // the readout bar (0: none)
    float pad_left = 10;        // the chip row's insets
    float pad_right = 10;
    float pad_top = 6;
    float pad_bottom = 8;
    float chip_height = 40;
    float gap = 6;
    float min_width = 420;
    float max_width = 760;
    // A chip: lead, the number, number_gap, the text, trail; at least chip_min.
    float lead = 6;
    float number = 20;          // 0: the number sits in the corner instead
    float number_gap = 7;
    float trail = 12;
    float chip_min = 0;
    float extra = 0;            // added below or beside the text (a footprint, a code point)
    // A corner number (when `number` is 0): its box from the chip's top-left.
    float corner_x = 4;
    float corner_y = 3;
    float corner_w = 14;
    float corner_h = 12;
    float font = 19;            // the candidates' plan size
    int weight = FW_BOLD;
    float button = 28;          // page buttons right of the chips
    float button_gap = 2;
    size_t per_page = 5;
    float corner_radius = 0;
};
[[nodiscard]] CandidateLayoutResult layout_row(const CandidateLayoutInput& input, const RowSpec& spec);

// One candidate per row under the pinyin bar; page buttons in the bar.
struct ColumnSpec {
    CandidateStyle style = CandidateStyle::GameHit;
    float margin = 16;
    float header = 30;
    float header_pad = 12;
    float footer = 32;
    float side = 0;             // room left of the rows (a panel beside them)
    float side_min_height = 0;  // that panel's height when the rows are fewer
    float pad_left = 0;         // the rows' insets
    float pad_right = 0;
    float pad_top = 0;
    float pad_bottom = 0;
    float row_height = 34;
    float row_gap = 0;
    float lead = 16;            // the row: lead, the number, number_gap, the text
    float number = 18;
    float number_gap = 10;
    float trail = 10;
    float extra = 0;            // room right of the text (a code point)
    float min_width = 250;
    float max_width = 560;
    float font = 19;
    int weight = FW_BOLD;
    float button = 20;          // page buttons, right in the pinyin bar
    float button_gap = 2;
    float button_right = 8;
    float header_extra = 0;     // room kept in the pinyin bar for a readout beside the pinyin
    size_t per_page = 5;
    float corner_radius = 0;
};
[[nodiscard]] CandidateLayoutResult layout_column(const CandidateLayoutInput& input, const ColumnSpec& spec);

// Text helpers.
inline constexpr UINT kLeft = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
inline constexpr UINT kCenter = DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX;
inline constexpr UINT kRight = DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX;
// `text` in `family`, `size` plan px, inside `bounds`; returns its width.
int label(ModernRenderer& canvas, const Scale& scale, std::wstring_view text, const RECT& bounds, COLORREF color,
          float size, int weight, std::wstring_view family, UINT flags = kLeft, float opacity = 1.0f);
[[nodiscard]] int label_width(ModernRenderer& canvas, const Scale& scale, std::wstring_view text, float size,
                              int weight, std::wstring_view family);
// `text` cut from the front ("…" then its end) to fit `width`: the newest
// letters of a long pinyin stay in view.
[[nodiscard]] std::wstring fit_tail(ModernRenderer& canvas, const Scale& scale, const std::wstring& text, int width,
                                    float size, int weight, std::wstring_view family);
// `text` cut at the end (its start then "…") to fit `width`.
[[nodiscard]] std::wstring fit_head(ModernRenderer& canvas, const Scale& scale, const std::wstring& text, int width,
                                    float size, int weight, std::wstring_view family);
// The candidate's text with its ellipsis when cut.
void candidate_text(const CandidatePaintContext& context, const CandidateItemLayout& item, const RECT& bounds,
                    COLORREF color, float opacity = 1.0f, std::wstring_view family = {});

// Geometry helpers.
[[nodiscard]] RECT box(float left, float top, float right, float bottom) noexcept;
[[nodiscard]] RECT offset(RECT rect, int dx, int dy) noexcept;
[[nodiscard]] RECT inflate(RECT rect, int dx, int dy) noexcept;
[[nodiscard]] std::vector<D2D1_POINT_2F> rect_points(const RECT& rect) noexcept;
// A rect slanted along x: the top shifted right by `lean` (negative: left).
[[nodiscard]] std::vector<D2D1_POINT_2F> slanted(const RECT& rect, float lean) noexcept;
// An inset frame: `width` thick on the inside of `rect`.
void frame(ModernRenderer& canvas, const RECT& rect, COLORREF color, float width);
// Bevels: light on the top and left, dark on the bottom and right.
void bevel(ModernRenderer& canvas, const RECT& rect, COLORREF light, COLORREF dark, float width);
// L-shaped marks in the four corners, `arm` long and `width` thick, drawn
// `outset` outside the rect (negative: inside).
void corner_ticks(ModernRenderer& canvas, const RECT& rect, float arm, float width, float outset, COLORREF color,
                  float opacity = 1.0f);
// A dashed line.
void dashes(ModernRenderer& canvas, float x1, float y1, float x2, float y2, float dash, float space, COLORREF color,
            float width);
// A horizontal bar: `fraction` of it filled.
void meter(ModernRenderer& canvas, const RECT& track, float fraction, COLORREF empty, COLORREF fill);
// A checkerboard of `cell` squares.
void checker(ModernRenderer& canvas, const RECT& area, float cell, COLORREF a, COLORREF b);
// A regular polygon approximating a circle (for rings and sectors).
[[nodiscard]] std::vector<D2D1_POINT_2F> arc_band(float cx, float cy, float inner, float outer, float from_deg,
                                                  float to_deg, int segments = 24);

// The "‹ ›" page buttons, each drawn by `button(rect, direction, hot,
// pressed, enabled)`; they dim when there is no page that way.
void page_buttons(const CandidatePaintContext& context,
                  const std::function<void(const RECT&, int, bool, bool, bool)>& button);
// A glyph button: `fill`/`hover` square (or rounded) with "‹" or "›".
void glyph_button(const CandidatePaintContext& context, const RECT& rect, int direction, bool hot, bool pressed,
                  bool enabled, COLORREF fill, COLORREF hover, COLORREF ink, float radius, std::wstring_view family,
                  float size, int weight);

// The settings gear (when shown) in `ink`, its hollows in `hollow`.
void gear(const CandidatePaintContext& context, COLORREF hollow, COLORREF ink, COLORREF hot_ink,
          COLORREF hot_fill, float radius);
// High contrast: the plain window in the system colors, no material.
void paint_plain(const CandidatePaintContext& context);

// The current page as "1/3" (the plan's page readout).
[[nodiscard]] std::wstring page_text(const CandidateLayoutResult& layout);
// Two digits, zero-padded.
[[nodiscard]] std::wstring padded(int value, int width);
// "U+4F60" for the first character.
[[nodiscard]] std::wstring code_point(const std::wstring& text);

}  // namespace localpinyin::candidate_styles::game

namespace localpinyin::candidate_styles {
// The style's focus curve, `t` 0 to 1 in time (see game_motion_ms).
[[nodiscard]] float game_focus_curve(CandidateStyle style, float t) noexcept;
}  // namespace localpinyin::candidate_styles
