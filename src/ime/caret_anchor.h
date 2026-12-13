#pragma once

// Where the candidate window anchors: the caret at the end of the
// composition. Some apps report that caret as a sliver at the foot of the
// line (or just under it); a window placed above such a caret covers the
// line being typed. The composition's own extent, when the app reports one
// on the same line, says where the text really is: its top and bottom join
// the caret's, its left and right stay the caret's.

#include <windows.h>

#include <algorithm>

namespace localpinyin {

[[nodiscard]] inline RECT merge_caret_line(const RECT& caret, const RECT& text) noexcept {
    const LONG caret_height = caret.bottom - caret.top;
    const LONG text_height = text.bottom - text.top;
    if (caret_height < 0 || text_height <= 0 || text.right < text.left) return caret;
    // A few wrapped lines at most, and touching the caret's line: anything
    // else (a whole control, client coordinates, another line) is ignored.
    const LONG line = (std::max)(caret_height, LONG{24});
    if (text_height > line * 8) return caret;
    if (text.top > caret.bottom || text.bottom < caret.top - line) return caret;
    if (caret.left < text.left - line || caret.left > text.right + line) return caret;
    RECT merged = caret;
    merged.top = (std::min)(caret.top, text.top);
    merged.bottom = (std::max)(caret.bottom, text.bottom);
    return merged;
}

}  // namespace localpinyin
