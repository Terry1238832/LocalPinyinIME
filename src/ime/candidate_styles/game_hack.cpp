// Hack (入侵, board 14): a hacker's terminal, near-black with a cyan edge and a
// hard magenta shadow. Each candidate shows its key, the word and, under it,
// its code point; the current one is framed magenta and its word splits into
// magenta and cyan ghosts, glitching for three frames when it lands. The bar
// is the upload: it climbs with letters and committed words and goes out on
// send, which counts a node; every deletion leaves a trace. Motion is stepped:
// the window tears open in slices, code points flicker as they scan in.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kPanel = hex(0x0A0A12);
constexpr COLORREF kCyan = hex(0x22F2FF);
constexpr COLORREF kMagenta = hex(0xFF2BD6);
constexpr COLORREF kYellow = hex(0xFFE600);
constexpr COLORREF kWhite = hex(0xF7F7F7);
constexpr COLORREF kRule = hex(0x22213A);
constexpr COLORREF kMuted = hex(0xA9A6C2);
constexpr COLORREF kDim = hex(0x6F6C8C);
constexpr COLORREF kButton = hex(0x15142A);

}  // namespace

CandidateLayoutResult layout_game_hack(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameHack;
    spec.margin = 30;
    spec.header = 30;
    spec.header_pad = 12;
    spec.footer = 32;
    spec.pad_left = 10;
    spec.pad_right = 10;
    spec.pad_top = 8;
    spec.pad_bottom = 8;
    spec.chip_height = 46;
    spec.chip_min = 64;
    spec.gap = 4;
    spec.lead = 12;
    spec.number = 7;
    spec.number_gap = 6;
    spec.trail = 12;
    spec.min_width = 470;
    spec.button = 26;
    return layout_row(input, spec);
}

RECT marker_game_hack(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_hack(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;

    // Appearing: torn open in four 20 ms slices.
    bool tearing = false;
    if (beat.opened && beat.ms < 80.0f) {
        const int step = static_cast<int>(beat.ms / 20.0f);
        constexpr float kTop[] = {0.4f, 0.25f, 0.1f, 0.05f}, kBottom[] = {0.4f, 0.2f, 0.0f, 0.0f}, kShift[] = {-4, -0.5f, 3, 1.5f};
        const float h = static_cast<float>(panel.bottom - panel.top);
        const RECT open{panel.left - sc.px(40), static_cast<LONG>(panel.top + h * kTop[step]), panel.right + sc.px(40),
                        static_cast<LONG>(panel.bottom - h * kBottom[step])};
        canvas.push_layer(rect_points(open));
        canvas.push_transform(0, 0, 0, 1, 1, 0, sc.f(kShift[step]), 0);
        tearing = true;
    }

    canvas.rounded_fill(offset(panel, sc.px(6), sc.px(6)), 0.0f, kMagenta, 0.2f);
    canvas.rounded_fill(panel, 0.0f, kPanel, 0.95f);
    frame(canvas, panel, blend(kPanel, kCyan, 0.33f), (std::max)(1.0f, sc.f(1)));

    const RECT& pinyin = layout.composition_rect;
    const RECT head{pinyin.left, panel.top + sc.px(2), pinyin.right, layout.query_rect.bottom - sc.px(1)};
    const int page_w = label(canvas, sc, page_text(layout), head, kMuted, 12, FW_NORMAL, font::kSyneMono, kRight);
    const RECT pinyin_line{head.left, head.top, head.right - page_w - sc.px(10), head.bottom};
    label(canvas, sc, fit_tail(canvas, sc, state.query, pinyin_line.right - pinyin_line.left, 15, FW_NORMAL, font::kSyneMono),
          pinyin_line, kCyan, 15, FW_NORMAL, font::kSyneMono);
    canvas.fill(RECT{panel.left, layout.query_rect.bottom - (std::max)(1, sc.px(1)), panel.right, layout.query_rect.bottom}, kRule);

    // The entries.
    const float glitch = focus_progress(state) < 1.0f ? steps(3, focus_progress(state)) : 1.0f;
    const float scan = beat.live() && beat.ms < 120.0f ? steps(4, beat.ms / 120.0f) : 1.0f;
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        const RECT& b = item.bounds;
        if (chosen) {
            canvas.rounded_fill(b, 0.0f, kMagenta, 0.1f);
            frame(canvas, b, kMagenta, (std::max)(1.0f, sc.f(1)));
        } else if (hot) {
            canvas.rounded_fill(b, 0.0f, hex(0xFFFFFF), 0.04f);
        }
        const int up = sc.px(7);
        label(canvas, sc, std::to_wstring(item.page_number), offset(item.number_bounds, 0, -up), chosen ? kYellow : kDim, 11,
              FW_NORMAL, font::kSyneMono);
        const RECT word = offset(item.text_bounds, 0, -up);
        if (chosen) {
            // The ghosts split wide while it lands, then rest 2 px apart.
            const int spread = glitch < 1.0f ? sc.px(glitch < 0.34f ? 6.0f : 4.0f) : (std::max)(1, sc.px(2));
            const int jolt = glitch < 1.0f ? sc.px(glitch < 0.34f ? 2.0f : -2.0f) : 0;
            candidate_text(context, item, offset(word, spread + jolt, 0), kMagenta);
            candidate_text(context, item, offset(word, -spread + jolt, 0), kCyan);
            candidate_text(context, item, offset(word, jolt, 0), hex(0xFFFFFF));
        } else {
            candidate_text(context, item, word, kWhite);
        }
        const std::wstring code = code_point(item.display_text);
        const RECT code_rect{item.number_bounds.left, (b.top + b.bottom) / 2 + sc.px(4), b.right - sc.px(4),
                             (b.top + b.bottom) / 2 + sc.px(16)};
        // Scanning in: faint and spread wide, closing over four steps.
        const float track = 4.0f + 26.0f * (1.0f - scan);
        label(canvas, sc, code, code_rect, chosen ? kCyan : kDim, 10, FW_NORMAL,
              std::wstring(L"Syne Mono;track=") + std::to_wstring(static_cast<int>(track)), kLeft, 0.2f + 0.8f * scan);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        const RECT tall{rect.left, rect.top - sc.px(1), rect.right, rect.bottom + sc.px(1)};
        if (!enabled) canvas.push_layer({}, 0.3f);
        canvas.fill(tall, hot || pressed ? blend(kButton, kCyan, 0.13f) : kButton);
        frame(canvas, tall, blend(kButton, kCyan, 0.33f), (std::max)(1.0f, sc.f(1)));
        label(canvas, sc, direction < 0 ? L"‹" : L"›", tall, kCyan, 16, FW_NORMAL, font::kSyneMono, kCenter);
        if (!enabled) canvas.pop_layer();
    });
    gear(context, kPanel, kMuted, kCyan, blend(kButton, kCyan, 0.13f), 0.0f);

    // The upload bar.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    canvas.fill(RECT{foot.left, foot.top, foot.right, foot.top + (std::max)(1, sc.px(1))}, kRule);
    const RECT line{foot.left + sc.px(12), foot.top + sc.px(3), foot.right - sc.px(12), foot.bottom - sc.px(7)};
    const int mid = (line.top + line.bottom) / 2;
    int at = line.left;
    at += label(canvas, sc, L"UPLOAD", RECT{at, line.top, line.right, line.bottom}, kMuted, 11, FW_NORMAL, font::kSyneMono) +
          sc.px(10);
    // Right: "节点 n · 痕迹 n".
    const std::wstring nodes = std::to_wstring(tally.nodes), traces = std::to_wstring(tally.traces);
    const auto w = [&](const std::wstring& text) { return label_width(canvas, sc, text, 11, FW_NORMAL, font::kSyneMono); };
    const std::wstring a = L"节点 ", b = L" · 痕迹 ";
    int x = line.right - (w(a) + w(nodes) + w(b) + w(traces));
    const int right_start = x;
    x += label(canvas, sc, a, RECT{x, line.top, line.right, line.bottom}, kMuted, 11, FW_NORMAL, font::kSyneMono);
    x += label(canvas, sc, nodes, RECT{x, line.top, line.right, line.bottom}, kYellow, 11, FW_BOLD, font::kSyneMono);
    x += label(canvas, sc, b, RECT{x, line.top, line.right, line.bottom}, kMuted, 11, FW_NORMAL, font::kSyneMono);
    label(canvas, sc, traces, RECT{x, line.top, line.right, line.bottom}, kMagenta, 11, FW_BOLD, font::kSyneMono);
    const int percent_w = sc.px(34);
    const int track_right = (std::min)(at + sc.px(140), right_start - sc.px(10) - percent_w - sc.px(10));
    if (track_right > at) {
        const RECT track{at, mid - sc.px(4), track_right, mid + sc.px(4)};
        canvas.fill(track, kRule);
        const int fill_right = track.left + (track.right - track.left) * tally.upload / 100;
        for (int dash = track.left; dash < fill_right; dash += sc.px(8))
            canvas.fill(RECT{dash, track.top, (std::min)(fill_right, dash + sc.px(6)), track.bottom}, kCyan);
        at = track.right + sc.px(10);
    }
    label(canvas, sc, std::to_wstring(tally.upload) + L"%", RECT{at, line.top, at + percent_w, line.bottom}, kCyan, 11, FW_BOLD,
          font::kSyneMono);

    if (tearing) {
        canvas.pop_transform();
        canvas.pop_layer();
    }
}

}  // namespace localpinyin::candidate_styles
