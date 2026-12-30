// svg-parse/src/view_box.rs
#include "svg.h"

// Whether `text` holds only ASCII whitespace, as `trim_ascii().is_empty()`.
static bool is_all_ascii_space(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (!is_ascii_space((unsigned char)text.at[i]))
            return false;
    }
    return true;
}

// view_box.rs:18-39
struct view_box_option view_box_parse_view_box(struct slice text) {
    // A comma separates two nonempty runs of whitespace-separated numbers.
    float numbers[4] = {};
    uint32_t count = 0;
    struct slice_list runs = slice_split(text, TEXT(","));
    EACH (run, runs) {
        if (is_all_ascii_space(*run))
            return (struct view_box_option){};
        struct slice_list words = slice_split_ascii_whitespace(*run);
        EACH (word, words) {
            struct f64_option number = path_parse_f64_fast(*word);
            if (!number.some)
                return (struct view_box_option){};
            if (count == 4)
                return (struct view_box_option){};
            numbers[count++] = (float)number.value;
        }
    }
    bool complete = count == 4;
    float x = numbers[0], y = numbers[1], width = numbers[2], height = numbers[3];
    bool finite = true;
    for (uint32_t i = 0; i < 4; i++)
        finite = finite && isfinite(numbers[i]);
    if (complete && width >= 0.0f && height >= 0.0f && finite)
        return (struct view_box_option){true, {x, y, width, height}};
    return (struct view_box_option){};
}
