// Field (产线, board 08): an industrial module sheet in off-white with black
// corner brackets. The pinyin is stamped yellow on a black tag beside the
// module number. Candidates are modules M-01..M-05 split by thin rules; the
// current one fills yellow from the left with a pointer under it. The
// production line below is a conveyor carrying the last letters typed (the
// newest yellow, sliding in), the stock of committed characters, and the
// shipment number of the message. Motion is mechanical: eased in and out,
// nothing bounces.
#include "game_core.h"

#include <cwctype>

namespace localpinyin::candidate_styles {

using namespace game;

namespace {

constexpr COLORREF kSheet = hex(0xF6F6F3);
constexpr COLORREF kBlack = hex(0x1B1C1E);
constexpr COLORREF kYellow = hex(0xF5D400);
constexpr COLORREF kRule = hex(0xC9CBC6);
constexpr COLORREF kText = hex(0x5F6266);
constexpr COLORREF kFaint = hex(0x8A8D91);
constexpr COLORREF kBeltLight = hex(0xDCDDD8);
constexpr COLORREF kButtonHover = hex(0x3A3B3E);
constexpr size_t kBelt = 12;

std::wstring belt_letters(const std::wstring& query) {
    std::wstring letters;
    for (const wchar_t ch : query)
        if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z')) letters.push_back(ch);
    return letters.size() > kBelt ? letters.substr(letters.size() - kBelt) : letters;
}

}  // namespace

CandidateLayoutResult layout_game_field(const CandidateLayoutInput& input) {
    RowSpec spec;
    spec.style = CandidateStyle::GameField;
    spec.margin = 26;
    spec.header = 41;
    spec.header_pad = 22;
    spec.footer = 37;
    spec.pad_left = 12;
    spec.pad_right = 12;
    spec.pad_top = 9;
    spec.pad_bottom = 12;
    spec.chip_height = 44;
    spec.gap = 0;
    spec.lead = 10;
    spec.number = 27;
    spec.number_gap = 8;
    spec.trail = 14;
    spec.min_width = 450;
    spec.button = 26;
    return layout_row(input, spec);
}

RECT marker_game_field(const CandidateLayoutResult& layout, std::optional<size_t>) {
    const CandidateItemLayout* chosen = candidate_paint::selected_item(layout);
    return chosen ? chosen->bounds : RECT{};
}

void paint_game_field(const CandidatePaintContext& context) {
    if (context.palette.high_contrast) return paint_plain(context);
    auto& canvas = context.canvas;
    const auto& layout = context.layout;
    const auto& state = context.state;
    const Scale sc = scale_of(layout);
    const Beat beat = beat_of(state);
    const RECT& panel = layout.panel_rect;

    // Appearing: wiped open from the top over 80 ms.
    const float wipe = beat.opened ? bezier(0.65f, 0.0f, 0.35f, 1.0f, progress(beat.ms, 80.0f)) : 1.0f;
    const bool wiping = wipe < 1.0f;
    if (wiping) {
        const RECT open{panel.left - sc.px(40), panel.top - sc.px(30), panel.right + sc.px(40),
                        static_cast<LONG>(panel.top + (panel.bottom - panel.top + sc.px(30)) * wipe)};
        canvas.push_layer(rect_points(open));
    }

    canvas.fill(inflate(panel, (std::max)(1, sc.px(1)), (std::max)(1, sc.px(1))), kRule);
    canvas.fill(panel, kSheet);
    // Brackets in the corners: 16 x 2 px arms inside the sheet.
    corner_ticks(canvas, panel, sc.f(16), sc.f(2), 0.0f, kBlack);

    // The header and its dashed rule.
    const RECT& pinyin = layout.composition_rect;
    const int head_top = panel.top + sc.px(9);
    const int head_bottom = layout.query_rect.bottom - sc.px(8);
    // The page on the right; the module number while there is room; the tag
    // takes the rest, keeping a long pinyin's end.
    const std::wstring_view martian = L"Martian Mono;track=6";
    const int page_w = label(canvas, sc, L"PAGE " + page_text(layout), RECT{panel.left, head_top, panel.right - sc.px(14),
                             head_bottom}, kBlack, 15, FW_SEMIBOLD, L"Barlow Condensed;track=12", kRight);
    const std::wstring module = L"MODULE · IME-08";
    const int module_w = label_width(canvas, sc, module, 10, FW_MEDIUM, martian) + sc.px(10);
    const int text_w = label_width(canvas, sc, state.query, 14, FW_MEDIUM, martian);
    int room = panel.right - sc.px(14) - page_w - sc.px(12) - pinyin.left - sc.px(8);
    const bool show_module = room - module_w >= (std::min)(text_w, sc.px(140));
    if (show_module) room -= module_w;
    const int shown_w = (std::max)(sc.px(16), (std::min)(text_w, room));
    const RECT tag{pinyin.left - sc.px(8), head_top, pinyin.left + shown_w + sc.px(8), head_bottom};
    canvas.fill(tag, kBlack);
    label(canvas, sc, fit_tail(canvas, sc, state.query, shown_w, 14, FW_MEDIUM, martian),
          RECT{pinyin.left, tag.top, tag.right, tag.bottom}, kYellow, 14, FW_MEDIUM, martian);
    if (show_module)
        label(canvas, sc, module, RECT{tag.right + sc.px(10), tag.top, panel.right, tag.bottom}, kText, 10, FW_MEDIUM, martian);
    const float rule_y = layout.query_rect.bottom - sc.f(0.5f);
    dashes(canvas, static_cast<float>(panel.left), rule_y, static_cast<float>(panel.right), rule_y, sc.f(3), sc.f(3), kRule,
           (std::max)(1.0f, sc.f(1)));

    // The modules.
    const float sweep = game_focus_curve(CandidateStyle::GameField, focus_progress(state));
    const bool tags_hidden = beat.live() && beat.ms < 50.0f;  // the labels blink once on a refresh
    for (const auto& item : layout.items) {
        const bool chosen = item.featured;
        const bool hot = !chosen && (state.hovered == item.candidate_index || state.pressed == item.candidate_index);
        const RECT& b = item.bounds;
        if (chosen) {
            canvas.fill(RECT{b.left, b.top, b.left + static_cast<LONG>((b.right - b.left) * sweep), b.bottom}, kYellow);
            const float cx = (b.left + b.right) / 2.0f;
            canvas.polygon({{cx - sc.f(5), static_cast<float>(b.bottom)}, {cx + sc.f(5), static_cast<float>(b.bottom)},
                            {cx, b.bottom + sc.f(5)}}, kBlack);
        } else {
            canvas.fill(RECT{b.right - (std::max)(1, sc.px(1)), b.top, b.right, b.bottom}, kRule);
            if (hot) frame(canvas, b, kBlack, (std::max)(1.0f, sc.f(1)));
        }
        if (!tags_hidden)
            label(canvas, sc, L"M-0" + std::to_wstring(item.page_number), item.number_bounds, chosen ? kBlack : kFaint, 9,
                  FW_MEDIUM, font::kMartian);
        candidate_text(context, item, item.text_bounds, kBlack);
    }

    page_buttons(context, [&](const RECT& rect, int direction, bool hot, bool pressed, bool enabled) {
        glyph_button(context, rect, direction, hot, pressed, enabled, kBlack, kButtonHover, kYellow, 0.0f, font::kBarlow,
                     18, FW_SEMIBOLD);
    });
    gear(context, kSheet, kBlack, kBlack, kYellow, 0.0f);

    // The production line.
    const GameTally& tally = game_tally();
    const RECT& foot = layout.footer_rect;
    const RECT line{foot.left + sc.px(14), foot.top + sc.px(2), foot.right - sc.px(14), foot.bottom - sc.px(7)};
    const int mid = (line.top + line.bottom) / 2;
    int at = line.left;
    at += label(canvas, sc, L"产线", RECT{at, line.top, line.right, line.bottom}, kText, 10, FW_MEDIUM,
                L"Martian Mono;track=2") + sc.px(10);
    const auto pair_width = [&](const std::wstring& name, const std::wstring& value) {
        return label_width(canvas, sc, name, 10, FW_MEDIUM, L"Martian Mono;track=2") +
               label_width(canvas, sc, value, 10, FW_BOLD, L"Martian Mono;track=2");
    };
    const std::wstring stock = std::to_wstring(tally.chars);
    const std::wstring ship = L"#" + std::to_wstring(tally.message_number);
    int right = line.right;
    const auto pair = [&](const std::wstring& name, const std::wstring& value) {
        const int w = pair_width(name, value);
        const int x = right - w;
        const int name_w = label(canvas, sc, name, RECT{x, line.top, right, line.bottom}, kText, 10, FW_MEDIUM,
                                 L"Martian Mono;track=2");
        label(canvas, sc, value, RECT{x + name_w, line.top, right, line.bottom}, kBlack, 10, FW_BOLD, L"Martian Mono;track=2");
        right = x - sc.px(10);
    };
    pair(L"出货 ", ship);
    pair(L"库存 ", stock);
    const RECT belt{at, mid - sc.px(10), (std::max)(at + sc.px(120), right), mid + sc.px(10)};
    canvas.push_layer(rect_points(belt));
    canvas.fill(belt, kBeltLight);
    const std::wstring letters = belt_letters(state.query);
    // The rollers advance two pixels a letter.
    const float shift = static_cast<float>((letters.size() % 5) * 2);
    for (float x = belt.left - sc.f(10) + sc.f(shift); x < belt.right; x += sc.f(10))
        canvas.fill(box(x, static_cast<float>(belt.top), x + sc.f(2), static_cast<float>(belt.bottom)), kFaint);
    float bx = belt.left + sc.f(6);
    const float size = sc.f(14);
    for (size_t i = 0; i < letters.size(); ++i) {
        const bool newest = i + 1 == letters.size();
        float x = bx;
        if (newest && beat.live() && beat.ms < 120.0f)
            x -= sc.f(12) * (1.0f - bezier(0.65f, 0.0f, 0.35f, 1.0f, progress(beat.ms, 120.0f)));
        const RECT cell = box(x, mid - size / 2.0f, x + size, mid + size / 2.0f);
        canvas.fill(cell, newest ? kYellow : kBlack);
        const wchar_t ch[2] = {letters[i], 0};
        label(canvas, sc, ch, cell, newest ? kBlack : kYellow, 9, FW_MEDIUM, font::kMartian, kCenter);
        bx += size + sc.f(3);
    }
    canvas.pop_layer();
    frame(canvas, belt, kFaint, (std::max)(1.0f, sc.f(1)));

    if (wiping) canvas.pop_layer();
}

}  // namespace localpinyin::candidate_styles
