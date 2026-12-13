// Channel (频道接管, board 01): a diagnostic panel on black. The pinyin is a
// green terminal line with a trailing ghost on a cobalt channel bar; at the
// left a segmented ring is the source, one lit segment per letter typed (a
// full ring goes round again in the next color), the letter count in its
// middle; five wires carry it to the candidate rows,
// the one to the current choice thicker and green. Each row ends in its
// character's real code point. The reading bar counts real typing: keys per
// minute over the last 3 s, this message's characters and deletions, and the
// message number. Motion is stepped: the window snaps in over two frames, the
// focus cuts, and a new ring segment flashes yellow for one frame.
#include "game_core.h"

#include <algorithm>
#include <cmath>

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kBlack = hex(0x000000);
constexpr COLORREF kCobalt = hex(0x011DAC);
constexpr COLORREF kGreen = hex(0x00D228);
constexpr COLORREF kYellow = hex(0xE3DA25);
constexpr COLORREF kInk = hex(0xEEF0EA);
constexpr COLORREF kMuted = hex(0x7D8496);
constexpr COLORREF kFaint = hex(0x535A6E);
constexpr COLORREF kLine = hex(0x2A3350);
constexpr COLORREF kRule = hex(0x141929);
constexpr COLORREF kSeam = hex(0x1B2033);
constexpr COLORREF kWire = hex(0x2B3C9A);
constexpr COLORREF kSegment = hex(0x141D52);
constexpr COLORREF kHover = hex(0x0B1340);
constexpr COLORREF kButtonHover = hex(0x0A2BD0);
// The ring's laps: each 16 letters it goes round again in the next color.
constexpr COLORREF kLaps[] = {kGreen, hex(0x2FD8FF), hex(0xFF4FB4), hex(0xFF9A1F)};

constexpr float kSide = 136.0f;      // the source panel
constexpr float kRingX = 44.0f;      // the ring's center in it
constexpr float kRingY = 85.0f;

int letters(const std::wstring& query) {
    return static_cast<int>(std::count_if(query.begin(), query.end(),
                                          [](wchar_t ch) { return (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z'); }));
}

}  // namespace

CandidateLayoutResult layout_game_channel(const CandidateLayoutInput& input) {
    ColumnSpec spec;
    spec.style = CandidateStyle::GameChannel;
    spec.header = 28;
    spec.header_pad = 10;
    spec.footer = 26;
    spec.side = kSide;
    spec.side_min_height = 170;
    spec.row_height = 34;
    spec.lead = 16;
    spec.number = 14;
    spec.number_gap = 10;
    spec.trail = 10;
    spec.extra = 44;
    spec.min_width = 368;
    spec.button = 20;
    spec.button_gap = 2;
    spec.button_right = 4;
    return layout_column(input, spec);
}

RECT marker_game_channel(const CandidateLayoutResult&, std::optional<size_t>) {
    // The focus cuts from row to row.
    return RECT{};
}

void paint_game_channel(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    // Appearing: two 40 ms steps, the bar and the edge arrive on the second.
    const bool first_step = beat.opened && beat.ms < 40.0f;

    canvas.fill(panel, kBlack);
    const RECT band{panel.left, panel.top, panel.right, layout.query_rect.bottom};
    canvas.fill(band, first_step ? kBlack : kCobalt);

    // Right of the pinyin: the state word, its tag, then the page. The word
    // and the tag give way to a long pinyin, which then keeps its end.
    const RECT& pinyin = layout.composition_rect;
    int right = layout.paging_visible ? layout.previous_page_rect.left - sc.px(8)
                                      : (layout.action_button_visible ? layout.action_button_rect.left - sc.px(8)
                                                                      : panel.right - sc.px(10));
    const std::wstring page = page_text(layout);
    const int page_w = label_width(canvas, sc, page, 10, FW_BOLD, font::kSpaceMono);
    label(canvas, sc, page, RECT{right - page_w, band.top, right, band.bottom}, kInk, 10, FW_BOLD, font::kSpaceMono);
    right -= page_w + sc.px(10);
    const bool paging = layout.current_page > 0;
    const std::wstring tag = paging ? L"SCAN" : L"PARSING";
    const std::wstring word = paging ? L"翻页" : L"解析中";
    const int tag_w = label_width(canvas, sc, tag, 9, FW_BOLD, font::kArchivoWide);
    const int word_w = label_width(canvas, sc, word, 12, FW_BLACK, font::kYaHei);
    const int ghost = sc.px(8.4f);
    const int pinyin_w = (std::min)(label_width(canvas, sc, state.query, 14, FW_BOLD, font::kSpaceMono), sc.px(140)) + ghost;
    const int room = right - pinyin.left - pinyin_w - sc.px(10);
    if (room >= tag_w) {
        label(canvas, sc, tag, RECT{right - tag_w, band.top, right, band.bottom}, kInk, 9, FW_BOLD, font::kArchivoWide);
        right -= tag_w + sc.px(6);
        if (room >= tag_w + sc.px(6) + word_w) {
            label(canvas, sc, word, RECT{right - word_w, band.top, right, band.bottom}, kGreen, 12, FW_BLACK, font::kYaHei);
            right -= word_w;
        }
    }
    // The pinyin: green mono with a faint ghost trailing to the right.
    const int pinyin_right = right - sc.px(10);
    const std::wstring shown = fit_tail(canvas, sc, state.query, pinyin_right - ghost - pinyin.left, 14, FW_BOLD,
                                        font::kSpaceMono);
    const RECT line{pinyin.left, pinyin.top, pinyin_right, pinyin.bottom};
    label(canvas, sc, shown, offset(line, ghost, 0), kGreen, 14, FW_BOLD, font::kSpaceMono, kLeft, 0.28f);
    label(canvas, sc, shown, line, kGreen, 14, FW_BOLD, font::kSpaceMono);

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        glyph_button(context, rect, direction, hot, pressed, enabled, first_step ? kBlack : kCobalt, kButtonHover,
                     kGreen, 0.0f, font::kSpaceMono, 15, FW_BOLD);
    });
    gear(context, first_step ? kBlack : kCobalt, kInk, kGreen, kButtonHover, 0.0f);

    // The source panel and its ring (it gives way on a narrow screen).
    const RECT side{panel.left, band.bottom, panel.left + sc.px(kSide), layout.footer_rect.top};
    const bool has_side = layout.candidate_area_rect.left - panel.left >= sc.px(kSide) - 1;
    const float cx = side.left + sc.f(kRingX), cy = side.top + sc.f(kRingY);
    if (has_side) {
        canvas.fill(RECT{side.right - sc.px(1), side.top, side.right, side.bottom}, kSeam);
        label(canvas, sc, L"源 · 拼音", RECT{side.left + sc.px(8), side.top + sc.px(5), side.right, side.top + sc.px(19)},
              kMuted, 9, FW_BOLD, L"Space Mono;track=6");
        canvas.ellipse_outline(cx, cy, sc.f(19.5f), sc.f(19.5f), hex(0x1C2A70), sc.f(1));
        canvas.ellipse_outline(cx, cy, sc.f(40.5f), sc.f(40.5f), hex(0x141C48), sc.f(1));
        // One segment a letter. A full ring goes round again in the next
        // color over the last lap, which dims beneath it.
        const int count = letters(state.query);
        const int lap = count > 0 ? (count - 1) / 16 : 0;
        const int lit = count - lap * 16;
        const COLORREF lap_color = kLaps[lap % 4];
        const COLORREF under = lap > 0 ? blend(kLaps[(lap - 1) % 4], kSegment, 0.55f) : kSegment;
        for (int i = 0; i < 16; ++i) {
            const float a = i * 22.5f * 3.14159265f / 180.0f;
            const float ca = std::cos(a), sa = std::sin(a);
            // A 7x11 segment 29 px out, turned to face the center.
            const auto at = [&](float x, float y) {
                return D2D1_POINT_2F{cx + x * ca - y * sa, cy + x * sa + y * ca};
            };
            const float hw = sc.f(3.5f), r0 = sc.f(29.0f - 5.5f), r1 = sc.f(29.0f + 5.5f);
            const bool newest = i == lit - 1 && beat.live() && beat.ms < 50.0f;
            canvas.polygon({at(-hw, -r1), at(hw, -r1), at(hw, -r0), at(-hw, -r0)},
                           i < lit ? (newest ? kYellow : lap_color) : under);
        }
        label(canvas, sc, padded(count, 2), box(cx - sc.f(30), cy - sc.f(12), cx + sc.f(30), cy + sc.f(12)), lap_color, 17,
              FW_BLACK, font::kDoto, kCenter);
        label(canvas, sc, L"→ 载体 " + std::to_wstring(layout.items.size()),
              RECT{side.left + sc.px(8), side.bottom - sc.px(19), side.right, side.bottom - sc.px(5)}, kMuted, 9, FW_BOLD,
              L"Space Mono;track=6");
    }

    // The rows.
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        if (chosen) canvas.fill(item.bounds, kGreen);
        else if (hot) canvas.fill(item.bounds, kHover);
        canvas.fill(RECT{item.bounds.left, item.bounds.bottom - sc.px(1), item.bounds.right, item.bounds.bottom}, kRule);
        const int mid = (item.bounds.top + item.bounds.bottom) / 2;
        const int port = (std::max)(2, sc.px(5));
        canvas.fill(RECT{item.bounds.left + sc.px(4), mid - port / 2, item.bounds.left + sc.px(4) + port, mid - port / 2 + port},
                    chosen ? kBlack : kLine);
        const COLORREF dim = chosen ? blend(kGreen, kBlack, 0.66f) : kMuted;
        label(canvas, sc, padded(static_cast<int>(item.page_number), 2), item.number_bounds, dim, 10, FW_NORMAL,
              font::kSpaceMono);
        candidate_text(context, item, item.text_bounds, chosen ? kBlack : kInk);
        label(canvas, sc, code_point(item.display_text),
              RECT{item.text_bounds.right, item.bounds.top, item.bounds.right - sc.px(10), item.bounds.bottom},
              chosen ? blend(kGreen, kBlack, 0.66f) : kFaint, 9, FW_NORMAL, L"Space Mono;track=2", kRight);
    }

    // The wires: from the ring's outer circle to each row's port.
    for (const auto& item : layout.items) {
        if (!has_side) break;
        const float tx = item.bounds.left + sc.f(6.5f);
        const float ty = (item.bounds.top + item.bounds.bottom) / 2.0f;
        const float angle = std::atan2(ty - cy, tx - cx);
        const float r0 = sc.f(40.0f);
        canvas.polyline({{cx + r0 * std::cos(angle), cy + r0 * std::sin(angle)}, {tx, ty}},
                        item.featured ? kGreen : kWire, item.featured ? sc.f(2.0f) : (std::max)(1.0f, sc.f(1.0f)));
    }

    // The reading bar.
    const RECT& bar = layout.footer_rect;
    canvas.fill(RECT{bar.left, bar.top, bar.right, bar.top + (std::max)(1, sc.px(1))}, kSeam);
    const GameTally& tally = game_tally();
    const ULONGLONG now = GetTickCount64();
    // Each reading shows only while it fits; the checker strip goes first.
    const std::wstring_view mono = L"Space Mono;track=3";
    struct Reading {
        std::wstring name, value, unit;
    };
    const Reading readings[] = {{L"KPM", padded(tally.keys_per_minute(now, 3000), 3), L""},
                                {L"本条", std::to_wstring(tally.message_chars), L"字"},
                                {L"撤回", std::to_wstring(tally.message_erased), L""},
                                {L"第", padded(tally.message_number, 3), L"条"}};
    const auto width_of = [&](const Reading& r) {
        int w = label_width(canvas, sc, r.value, 9.5f, FW_BOLD, mono);
        if (!r.name.empty()) w += sc.px(4) + label_width(canvas, sc, r.name, 9.5f, FW_NORMAL, mono);
        if (!r.unit.empty()) w += sc.px(3) + label_width(canvas, sc, r.unit, 9.5f, FW_NORMAL, mono);
        return w;
    };
    int total = sc.px(10);
    for (const auto& r : readings) total += width_of(r) + sc.px(12);
    const bool show_checker = total <= bar.right - bar.left - sc.px(48);
    const int limit = show_checker ? bar.right - sc.px(48) : bar.right - sc.px(6);
    if (show_checker) checker(canvas, RECT{bar.right - sc.px(48), bar.top + sc.px(1), bar.right, bar.bottom}, sc.f(4), kLine, kBlack);
    int x = bar.left + sc.px(10);
    for (const auto& r : readings) {
        if (x + width_of(r) > limit) break;
        if (!r.name.empty())
            x += sc.px(1) + label(canvas, sc, r.name, RECT{x, bar.top, limit, bar.bottom}, kMuted, 9.5f, FW_NORMAL, mono) + sc.px(3);
        x += label(canvas, sc, r.value, RECT{x, bar.top, limit, bar.bottom}, kInk, 9.5f, FW_BOLD, mono);
        if (!r.unit.empty())
            x += sc.px(3) + label(canvas, sc, r.unit, RECT{x, bar.top, limit, bar.bottom}, kMuted, 9.5f, FW_NORMAL, mono);
        x += sc.px(12);
    }

    if (!first_step) {
        frame(canvas, panel, kLine, sc.f(1));
        corner_ticks(canvas, panel, sc.f(9), sc.f(1.5f), sc.f(5), kInk, 0.53f);
    }
}

}  // namespace localpinyin::candidate_styles
