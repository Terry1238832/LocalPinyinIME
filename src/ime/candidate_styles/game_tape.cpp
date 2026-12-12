// Tape (霓虹录像带, board 03): a sticker sheet slapped on slightly crooked.
// Thick black outlines, hard offset shadows, cream paper; the pinyin glows on a
// small green CRT, the page is an orange tag. Candidates are outlined stickers;
// the current one turns fluorescent yellow, tilts 2 degrees, lifts and casts
// orange. Motion plays at 12 frames a second: the sheet slaps in squashed for
// one frame, and stickers squash for one frame when they change. The tape bar
// below runs a real timecode (24 frames a second; six frames a letter,
// twenty-four a committed word) and its reels turn with it.
#include "game_core.h"

#include <cmath>

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPaper = hex(0xF3EFE4);
constexpr COLORREF kInk = hex(0x141414);
constexpr COLORREF kSticker = hex(0xFFFFFF);
constexpr COLORREF kHover = hex(0xFFF8C8);
constexpr COLORREF kLime = hex(0xE8FF3A);
constexpr COLORREF kOrange = hex(0xFF6A1A);
constexpr COLORREF kCrt = hex(0x11201A);
constexpr COLORREF kMuted = hex(0x57534A);
constexpr COLORREF kIdle = hex(0xB0AB9F);
constexpr COLORREF kRec = hex(0xE5281C);
constexpr COLORREF kButtonHover = hex(0x3A3A3A);
constexpr float kFrameMs = 1000.0f / 12.0f;

void reel(ModernRenderer& canvas, const Scale& sc, float cx, float cy, float turn) {
    const float stroke = sc.f(1.8f);
    canvas.ellipse_outline(cx, cy, sc.f(7.5f), sc.f(7.5f), kInk, stroke);
    canvas.ellipse_outline(cx, cy, sc.f(2.25f), sc.f(2.25f), kInk, stroke);
    for (int i = 0; i < 4; ++i) {
        const float a = turn + i * 3.14159265f / 2.0f;
        const float c = std::cos(a), s = std::sin(a);
        canvas.polyline({{cx + c * sc.f(3.75f), cy + s * sc.f(3.75f)}, {cx + c * sc.f(7.5f), cy + s * sc.f(7.5f)}}, kInk, stroke);
    }
}

std::wstring timecode(int frames) {
    return padded(frames / 1440 % 60, 2) + L":" + padded(frames / 24 % 60, 2) + L":" + padded(frames % 24, 2);
}

}  // namespace

CandidateLayoutResult layout_game_tape(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameTape;
    spec.margin = 24;  // the slap-in stretches the sheet 6% wider
    spec.header = 47;
    spec.header_pad = 22;
    spec.footer = 36;
    spec.pad_left = 10;
    spec.pad_right = 10;
    spec.pad_top = 4;
    spec.pad_bottom = 9;
    spec.chip_height = 40;
    spec.gap = 6;
    spec.lead = 8.5f;
    spec.number = 20;
    spec.number_gap = 7;
    spec.trail = 14.5f;
    spec.min_width = 420;
    spec.button = 28;
    spec.corner_radius = 14;
    return layout_row(input, spec);
}

RECT marker_game_tape(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_tape(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;
    const float radius = sc.f(14);

    // The sheet sits 0.6 degrees off; it slaps in squashed for one frame.
    const bool slap = beat.opened && beat.ms < kFrameMs;
    canvas.push_transform(-0.6f, (panel.left + panel.right) / 2.0f, (panel.top + panel.bottom) / 2.0f,
                          slap ? 1.06f : 1.0f, slap ? 0.9f : 1.0f, 0, 0, 0);
    canvas.rounded(offset(panel, sc.px(5), sc.px(5)), radius, kInk, kInk);
    canvas.rounded(panel, radius, kPaper, kInk, sc.f(3));

    // The CRT with the pinyin, the page tag and the tape label.
    // The CRT takes what the tag and the label leave; the label goes first.
    const RECT& pinyin = layout.composition_rect;
    const std::wstring_view crt_font = L"Chakra Petch;track=6";
    const std::wstring channel = L"CH " + page_text(layout);
    const int tag_w = label_width(canvas, sc, channel, 11, FW_BOLD, font::kChakra) + sc.px(18);
    const std::wstring tape_label = L"TAPE-03 · SP";
    const int label_w = label_width(canvas, sc, tape_label, 10, FW_BOLD, L"Chakra Petch;track=10");
    const int text_w = label_width(canvas, sc, state.query, 16, FW_BOLD, crt_font);
    int crt_room = panel.right - sc.px(10) - label_w - sc.px(12) - tag_w - sc.px(10) - (pinyin.left + sc.px(12));
    const bool show_label = crt_room >= (std::min)(text_w, sc.px(120));
    if (!show_label) crt_room += label_w + sc.px(12);
    const int glass_w = (std::max)(sc.px(24), (std::min)(text_w, crt_room));
    const RECT crt{panel.left + sc.px(10), panel.top + sc.px(9), pinyin.left + glass_w + sc.px(12), panel.top + sc.px(41)};
    canvas.rounded(crt, sc.f(6), kCrt, kInk, sc.f(2));
    const std::wstring shown = fit_tail(canvas, sc, state.query, glass_w, 16, FW_BOLD, crt_font);
    const RECT glass{pinyin.left, crt.top, crt.right - sc.px(10), crt.bottom};
    for (const auto& d : {std::pair{-1, 0}, std::pair{1, 0}, std::pair{0, -1}, std::pair{0, 1}})
        label(canvas, sc, shown, offset(glass, d.first * sc.px(2), d.second * sc.px(2)), kLime, 16, FW_BOLD, crt_font, kLeft,
              0.18f);
    label(canvas, sc, shown, glass, kLime, 16, FW_BOLD, crt_font);
    const RECT tag{crt.right + sc.px(10), crt.top + sc.px(5), crt.right + sc.px(10) + tag_w, crt.bottom - sc.px(5)};
    canvas.push_transform(3, (tag.left + tag.right) / 2.0f, (tag.top + tag.bottom) / 2.0f);
    canvas.rounded(tag, sc.f(5), kOrange, kInk, sc.f(2));
    label(canvas, sc, channel, tag, kInk, 11, FW_BOLD, font::kChakra, kCenter);
    canvas.pop_transform();
    if (show_label)
        label(canvas, sc, tape_label, RECT{tag.right, crt.top, panel.right - sc.px(10), crt.bottom}, kMuted, 10, FW_BOLD,
              L"Chakra Petch;track=10", kRight);

    // The stickers.
    const float squash = beat.live() && beat.ms < kFrameMs ? 1.0f : 0.0f;
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = state.hovered == item.candidate_index || state.pressed == item.candidate_index;
        const float cx = (item.bounds.left + item.bounds.right) / 2.0f, cy = (item.bounds.top + item.bounds.bottom) / 2.0f;
        const bool fresh = squash > 0.0f && beat.fresh(item.page_number - 1, item.display_text);
        int pushed = 0;
        if (chosen) {
            canvas.push_transform(-2, cx, cy, 1, 1, 0, 0, -sc.f(2));
            ++pushed;
        }
        if (fresh) {
            canvas.push_transform(0, cx, cy, 1.08f, 0.86f, 0, 0, 0);
            ++pushed;
        }
        const int drop = sc.px(chosen ? 3.0f : 2.0f);
        canvas.rounded(offset(item.bounds, drop, drop), sc.f(10), chosen ? kOrange : kInk, chosen ? kOrange : kInk);
        canvas.rounded(item.bounds, sc.f(10), chosen ? kLime : hot ? kHover : kSticker, kInk, sc.f(2.5f));
        const float r = (item.number_bounds.right - item.number_bounds.left) / 2.0f;
        const float nx = (item.number_bounds.left + item.number_bounds.right) / 2.0f;
        canvas.ellipse(nx, cy, r, r, kInk);
        label(canvas, sc, std::to_wstring(item.page_number), RECT{static_cast<LONG>(nx - r), static_cast<LONG>(cy - r),
              static_cast<LONG>(nx + r), static_cast<LONG>(cy + r)}, kPaper, 11, FW_BOLD, font::kChakra, kCenter);
        candidate_text(context, item, item.text_bounds, kInk);
        while (pushed-- > 0) canvas.pop_transform();
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        RECT tall = rect;
        tall.top -= sc.px(2);
        tall.bottom += sc.px(2);
        glyph_button(context, tall, direction, hot, pressed, enabled, kInk, kButtonHover, kLime, sc.f(8), font::kChakra,
                     16, FW_BOLD);
    });
    gear(context, kPaper, kInk, kOrange, hex(0xEDE6CC), sc.f(8));

    // The tape bar.
    const GameTally& tally = game_tally();
    const RECT& bar = layout.footer_rect;
    dashes(canvas, static_cast<float>(bar.left) + sc.f(1.5f), bar.top + sc.f(1.25f), static_cast<float>(bar.right) - sc.f(1.5f),
           bar.top + sc.f(1.25f), sc.f(7), sc.f(5), kInk, sc.f(2.5f));
    const float mid = (bar.top + sc.f(2.5f) + bar.bottom) / 2.0f;
    const float turn = (tally.tape_frames / 3) * 3.14159265f / 4.0f;  // an eighth of a turn every three frames
    float x = bar.left + sc.f(12);
    reel(canvas, sc, x + sc.f(9), mid, turn);
    x += sc.f(18) + sc.f(10);
    canvas.rounded(box(x, mid - sc.f(3), x + sc.f(44), mid + sc.f(3)), sc.f(3), kInk, kInk);
    x += sc.f(44) + sc.f(10);
    reel(canvas, sc, x + sc.f(9), mid, turn);
    x += sc.f(18) + sc.f(10);
    const RECT line{static_cast<LONG>(x), bar.top + sc.px(2), bar.right - sc.px(12), bar.bottom};
    const int rec_w = label_width(canvas, sc, L"REC", 11, FW_BOLD, L"Chakra Petch;track=6");
    const std::wstring tc = L"TC " + timecode(tally.tape_frames);
    if (label_width(canvas, sc, tc, 11, FW_BOLD, L"Chakra Petch;track=6") + rec_w + sc.px(24) <= line.right - line.left)
        label(canvas, sc, tc, line, kInk, 11, FW_BOLD, L"Chakra Petch;track=6");
    label(canvas, sc, L"REC", line, kInk, 11, FW_BOLD, L"Chakra Petch;track=6", kRight);
    // Recording while there is pinyin.
    canvas.ellipse(line.right - rec_w - sc.f(9), mid, sc.f(4), sc.f(4), state.query.empty() ? kIdle : kRec);
    canvas.pop_transform();
}

}  // namespace localpinyin::candidate_styles
