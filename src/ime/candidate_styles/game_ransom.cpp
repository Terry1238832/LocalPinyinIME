// Ransom (剪报宣言, board 05): cut-out scraps pasted on a red jagged ground,
// the whole sheet tilted 1.5 degrees. The pinyin is typed on a white strip,
// the page on a red one. Each candidate is a scrap of paper (white, red or
// black) at its own small angle; the paper and angle come from the character
// and slot, so the same word always looks the same. The current one becomes a
// big white serif scrap with a red outline and a deep shadow, slapped down with
// an overshoot. The collage bar counts this message's committed characters.
#include "game_core.h"

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kBlack = hex(0x0A0A0A);
constexpr COLORREF kWhite = hex(0xFFFFFF);
constexpr COLORREF kRed = hex(0xE5101D);
constexpr COLORREF kShadow = hex(0x000000);
constexpr COLORREF kTrack = hex(0x333333);
constexpr float kTilt[] = {-3, 2, -1, 3, -2};
constexpr wchar_t kSerif[] = L"SimSun";

struct Paper {
    COLORREF fill, ink;
    bool serif, ringed;
};

Paper paper_for(const std::wstring& text, size_t slot) {
    const unsigned code = text.empty() ? 0u : static_cast<unsigned>(text[0]);
    switch ((code + slot) % 3) {
        case 1: return {kRed, kWhite, true, false};
        case 2: return {kBlack, kWhite, false, true};
        default: return {kWhite, kBlack, false, false};
    }
}

}  // namespace

CandidateLayoutResult layout_game_ransom(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameRansom;
    spec.margin = 30;
    spec.header = 41;
    spec.header_pad = 21;
    spec.footer = 32;
    spec.pad_left = 12;
    spec.pad_right = 12;
    spec.pad_top = 8;
    spec.pad_bottom = 10;
    spec.chip_height = 48;
    spec.gap = 8;
    // The scrap inside its slot: 3 px each side, 11 px padding.
    spec.lead = 14;
    spec.number = 8;
    spec.number_gap = 6;
    spec.trail = 14;
    spec.weight = FW_BLACK;
    spec.min_width = 430;
    spec.button = 29;
    return layout_row(input, spec);
}

RECT marker_game_ransom(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_ransom(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;

    // Appearing: the sheet swings in from -8 degrees at 90%, overshooting.
    const float swing = beat.opened ? bezier(0.2f, 1.4f, 0.4f, 1.0f, progress(beat.ms, 80.0f)) : 1.0f;
    canvas.push_transform(-1.5f - 6.5f * (1.0f - swing), static_cast<float>(panel.left), static_cast<float>(panel.top),
                          0.9f + 0.1f * swing);

    // The red jagged ground behind (it lands one step after the sheet).
    if (!(beat.opened && beat.ms < 100.0f)) {
        const float l = panel.left - sc.f(16), t = panel.top - sc.f(12), r = panel.right + sc.f(24), b = panel.bottom + sc.f(16);
        const float w = r - l, h = b - t;
        canvas.polygon({{l, t + h * 0.12f}, {l + w * 0.08f, t}, {l + w * 0.6f, t + h * 0.06f}, {r, t},
                        {l + w * 0.96f, t + h * 0.6f}, {r, b}, {l + w * 0.4f, t + h * 0.94f}, {l, b}, {l + w * 0.04f, t + h * 0.5f}},
                       kRed);
    }
    canvas.fill(panel, kBlack);
    frame(canvas, panel, kWhite, sc.f(3));

    // The pinyin, typed on a white strip; the page on a red one.
    const RECT& pinyin = layout.composition_rect;
    const std::wstring_view courier = L"Courier Prime;track=8";
    const std::wstring page = page_text(layout);
    const int page_w = label_width(canvas, sc, page, 13, FW_NORMAL, font::kArchivoBlack) + sc.px(16);
    const RECT page_tag{panel.right - sc.px(12) - page_w, panel.top + sc.px(12), panel.right - sc.px(12), panel.top + sc.px(35)};
    const std::wstring shown = fit_tail(canvas, sc, state.query, page_tag.left - sc.px(24) - pinyin.left, 16, FW_BOLD, courier);
    const int text_w = label_width(canvas, sc, shown, 16, FW_BOLD, courier);
    const RECT strip{pinyin.left - sc.px(9), panel.top + sc.px(11), pinyin.left + text_w + sc.px(9), panel.top + sc.px(37)};
    canvas.push_transform(-3, (strip.left + strip.right) / 2.0f, (strip.top + strip.bottom) / 2.0f);
    canvas.fill(strip, kWhite);
    label(canvas, sc, shown, RECT{pinyin.left, strip.top, strip.right, strip.bottom}, kBlack, 16, FW_BOLD, courier);
    canvas.pop_transform();
    canvas.push_transform(2, (page_tag.left + page_tag.right) / 2.0f, (page_tag.top + page_tag.bottom) / 2.0f);
    canvas.fill(page_tag, kRed);
    label(canvas, sc, page, page_tag, kWhite, 13, FW_NORMAL, font::kArchivoBlack, kCenter);
    canvas.pop_transform();

    // The scraps. They snap from straight to their angle when they change.
    const float focus = game_focus_curve(CandidateStyle::GameRansom, focus_progress(state));
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& item : layout.items) {
            const bool chosen = item.featured;
            if ((pass == 1) != chosen) continue;  // the current scrap lies on top
            const size_t slot = item.page_number - 1;
            const Paper paper = paper_for(item.display_text, slot);
            const RECT scrap = inflate(item.bounds, -sc.px(3), -sc.px(4));
            const float cx = (scrap.left + scrap.right) / 2.0f, cy = (scrap.top + scrap.bottom) / 2.0f;
            float angle = kTilt[slot % 5];
            if (beat.live() && beat.ms < 60.0f && beat.fresh(slot, item.display_text)) angle *= steps(2, beat.ms / 60.0f);
            float scale = 1.0f;
            if (chosen) {
                angle = -6.0f + 2.0f * focus;
                scale = 0.9f + 0.22f * focus;
            }
            canvas.push_transform(angle, cx, cy, scale);
            const bool hot = state.hovered == item.candidate_index || state.pressed == item.candidate_index;
            if (chosen) {
                canvas.fill(offset(scrap, sc.px(6), sc.px(6)), kShadow);
                canvas.fill(inflate(scrap, sc.px(3), sc.px(3)), kRed);
                canvas.fill(scrap, kWhite);
            } else {
                if (paper.ringed) {
                    canvas.fill(offset(inflate(scrap, sc.px(2), sc.px(2)), sc.px(3), sc.px(3)), kRed);
                    canvas.fill(inflate(scrap, sc.px(2), sc.px(2)), kWhite);
                } else {
                    canvas.fill(offset(scrap, sc.px(3), sc.px(3)), kShadow);
                }
                canvas.fill(scrap, paper.fill);
                if (hot) frame(canvas, inflate(scrap, sc.px(2), sc.px(2)), kRed, sc.f(2));
            }
            const COLORREF ink = chosen ? kBlack : paper.ink;
            label(canvas, sc, std::to_wstring(item.page_number), item.number_bounds, ink, 11, FW_BOLD, font::kCourier, kLeft,
                  0.75f);
            candidate_text(context, item, item.text_bounds, ink, 1.0f, chosen || paper.serif ? kSerif : font::kYaHei);
            canvas.pop_transform();
        }
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        glyph_button(context, rect, direction, hot, pressed, enabled, kWhite, kRed, hot || pressed ? kWhite : kBlack, 0.0f,
                     font::kArchivoBlack, 16, FW_NORMAL);
    });
    gear(context, kBlack, kWhite, kRed, hex(0x2A0A0C), 0.0f);

    // The collage bar.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    const RECT line{foot.left + sc.px(12), foot.top + sc.px(4), foot.right - sc.px(12), foot.bottom - sc.px(9)};
    int at = line.left;
    const std::wstring manifesto = L"宣言 No." + padded(tally.message_number, 3);
    const int manifesto_w = label_width(canvas, sc, manifesto, 11, FW_BOLD, L"Courier Prime;track=6") + sc.px(12);
    const int mid = (line.top + line.bottom) / 2;
    canvas.fill(RECT{at, mid - sc.px(9), at + manifesto_w, mid + sc.px(9)}, kRed);
    label(canvas, sc, manifesto, RECT{at, line.top, at + manifesto_w, line.bottom}, kWhite, 11, FW_BOLD,
          L"Courier Prime;track=6", kCenter);
    at += manifesto_w + sc.px(10);
    at += label(canvas, sc, L"已拼贴", RECT{at, line.top, line.right, line.bottom}, kWhite, 11, FW_BOLD,
                L"Courier Prime;track=6") + sc.px(10);
    const std::wstring count = std::to_wstring(tally.message_chars);
    const int count_w = label_width(canvas, sc, count, 14, FW_NORMAL, font::kArchivoBlack);
    const int unit_w = label_width(canvas, sc, L"字", 11, FW_BOLD, font::kCourier);
    const int bar_right = line.right - unit_w - count_w - sc.px(20);
    if (bar_right > at) {
        const float l = static_cast<float>(at), r = static_cast<float>(bar_right);
        const float t = mid - sc.f(5), b = mid + sc.f(5), h = b - t;
        canvas.polygon({{l, t + h * 0.2f}, {r, t}, {r, t + h * 0.8f}, {l, b}}, kTrack);
        const float share = (std::min)(100, tally.message_chars * 5) / 100.0f;
        if (share > 0.0f) {
            canvas.push_layer({{l, t + h * 0.2f}, {r, t}, {r, t + h * 0.8f}, {l, b}});
            canvas.fill(box(l, t, l + (r - l) * share, b), kRed);
            canvas.pop_layer();
        }
    }
    label(canvas, sc, count, RECT{line.right - unit_w - sc.px(10) - count_w, line.top, line.right, line.bottom}, kWhite, 14,
          FW_NORMAL, font::kArchivoBlack);
    label(canvas, sc, L"字", line, kWhite, 11, FW_BOLD, font::kCourier, kRight);
    canvas.pop_transform();
}

}  // namespace localpinyin::candidate_styles
