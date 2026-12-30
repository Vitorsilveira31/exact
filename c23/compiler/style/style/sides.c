// kernel/style/src/style/sides.rs
#include "../style.h"

static const enum generated_style_id SIDES_PADDING_1[] = {
    GENERATED_STYLE_ID_PADDING_TOP,
    GENERATED_STYLE_ID_PADDING_RIGHT,
    GENERATED_STYLE_ID_PADDING_BOTTOM,
    GENERATED_STYLE_ID_PADDING_LEFT,
};
const struct generated_style_id_list SIDES_PADDING = {(void *)SIDES_PADDING_1, 4, 0};

// sides.rs:28-79
const struct generated_style_id_x4_x10 SIDES_FAMILIES = {{
    {GENERATED_STYLE_ID_PADDING_TOP, GENERATED_STYLE_ID_PADDING_RIGHT, GENERATED_STYLE_ID_PADDING_BOTTOM,
     GENERATED_STYLE_ID_PADDING_LEFT},
    {GENERATED_STYLE_ID_MARGIN_TOP, GENERATED_STYLE_ID_MARGIN_RIGHT, GENERATED_STYLE_ID_MARGIN_BOTTOM,
     GENERATED_STYLE_ID_MARGIN_LEFT},
    {GENERATED_STYLE_ID_BORDER_WIDTH_TOP, GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT,
     GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM, GENERATED_STYLE_ID_BORDER_WIDTH_LEFT},
    {GENERATED_STYLE_ID_BORDER_STYLE_TOP, GENERATED_STYLE_ID_BORDER_STYLE_RIGHT,
     GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM, GENERATED_STYLE_ID_BORDER_STYLE_LEFT},
    {GENERATED_STYLE_ID_BORDER_COLOR_TOP, GENERATED_STYLE_ID_BORDER_COLOR_RIGHT,
     GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM, GENERATED_STYLE_ID_BORDER_COLOR_LEFT},
    {GENERATED_STYLE_ID_TOP, GENERATED_STYLE_ID_RIGHT, GENERATED_STYLE_ID_BOTTOM, GENERATED_STYLE_ID_LEFT},
    {GENERATED_STYLE_ID_SCROLL_PADDING_TOP, GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT,
     GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM, GENERATED_STYLE_ID_SCROLL_PADDING_LEFT},
    {GENERATED_STYLE_ID_SCROLL_MARGIN_TOP, GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT,
     GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM, GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT},
    {GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT, GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT,
     GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT, GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT},
    {GENERATED_STYLE_ID_HIT_SLOP_TOP, GENERATED_STYLE_ID_HIT_SLOP_RIGHT, GENERATED_STYLE_ID_HIT_SLOP_BOTTOM,
     GENERATED_STYLE_ID_HIT_SLOP_LEFT},
}};

// sides.rs:207-227
// A shorthand's values, split where CSS splits them: at white space outside parentheses. The white
// space bytes and the parentheses are ASCII, so the bytes of a UTF-8 text are scanned one by one.
struct slice_list sides_values(struct slice text) {
    struct slice_list values = {};
    size_t depth = 0;
    uint32_t start = NONE;
    for (uint32_t i = 0; i < text.length; i++) {
        switch (text.at[i]) {
        case '(':
            depth++;
            break;
        case ')':
            depth = depth > 0 ? depth - 1 : 0;
            break;
        case ' ':
        case '\t':
        case '\n':
        case '\r':
        case '\f':
            if (depth == 0) {
                if (start != NONE)
                    PUSH(&values, slice_range(text, start, i));
                start = NONE;
                continue;
            }
            break;
        }
        if (start == NONE)
            start = i;
    }
    if (start != NONE)
        PUSH(&values, slice_from(text, start));
    return values;
}

// sides.rs:231-238
size_t sides_pick(size_t count, size_t index) {
    if (count <= 1)
        return 0;
    if (count == 2)
        return index % 2;
    if (count == 3 && index == 3)
        return 1;
    return index;
}

// sides.rs:243-253
bool sides_elliptical(struct slice text) {
    size_t depth = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        switch (text.at[i]) {
        case '(':
            depth++;
            break;
        case ')':
            depth = depth > 0 ? depth - 1 : 0;
            break;
        case '/':
            if (depth == 0)
                return true;
            break;
        }
    }
    return false;
}
