// kernel/style/src/style/symbols.rs
#include "../style.h"

// symbols.rs:24-29
struct symbol_palette_option symbol_palette_parse(struct slice css) {
#if EXACT_WASM
    if (!SYMBOLS_LINKED)
        return (struct symbol_palette_option){};
    return SYMBOLS_LINKED(css);
#else
    return symbol_palette_grammar(css);
#endif
}

// symbols.rs:38-47
static bool symbol_palette_push_word(struct color_value_list *colors, struct slice w) {
    if (colors->count == 3)
        return false;
    struct color_value_option value = color_value_parse_light_dark(w);
    if (!value.some) {
        struct style_color_option color = style_color_parse(w);
        if (!color.some)
            return false;
        value = (struct color_value_option){true, color_value_from_style_color(color.value)};
    }
    PUSH(colors, value.value);
    return true;
}

// symbols.rs:31-66
struct symbol_palette_option symbol_palette_grammar(struct slice css) {
    css = slice_trim(css);
    if (slice_is_ignore_case(css, "none"))
        return (struct symbol_palette_option){true, {}};
    struct color_value_list colors = {};
    size_t depth = 0;
    uint32_t start = NONE;
    for (uint32_t i = 0; i < css.length;) {
        uint32_t at = i, c = next_code_point(css, &i);
        if (c == '(') {
            depth += 1;
        } else if (c == ')') {
            depth = depth > 0 ? depth - 1 : 0;
        } else if (is_ascii_space(c) && depth == 0) {
            if (start != NONE) {
                uint32_t word = start;
                start = NONE;
                if (!symbol_palette_push_word(&colors, slice_range(css, word, at)))
                    return (struct symbol_palette_option){};
            }
            continue;
        }
        if (start == NONE)
            start = at;
    }
    if (start != NONE && !symbol_palette_push_word(&colors, slice_from(css, start)))
        return (struct symbol_palette_option){};
    if (!colors.count)
        return (struct symbol_palette_option){};
    return (struct symbol_palette_option){true, {colors}};
}
