// kernel/style/src/clip.rs
#include "style.h"

// Whether the text starts with a quotation mark, which path data is quoted with.
static bool starts_with_quote(struct slice a) {
    return a.length > 0 && (a.at[0] == '"' || a.at[0] == '\'');
}

// clip.rs:26-28
struct clip_path_option clip_path_parse(struct slice css) {
    return clip_path_grammar(css);
}

// clip.rs:31-82
struct clip_path_option clip_path_grammar(struct slice css) {
    css = slice_trim(css);
    if (slice_equal_ignore_case(css, TEXT("none")))
        return (struct clip_path_option){.some = true};
    if (css.length >= 4 && slice_equal_ignore_case(slice_to(css, 4), TEXT("url("))) {
        struct paint_option paint = paint_parse(css);
        if (paint.some && paint.value.kind == PAINT_URL
            && paint.value.url.fallback.kind == PAINT_FALLBACK_DEFAULT) {
            struct clip_path clip = {.value = {.kind = CLIP_URL, .url = paint.value.url.url}};
            return (struct clip_path_option){.some = true, .value = clip};
        }
    }
    // CSS reads a function's name in any ASCII case (CSS Syntax 3 §4.3.4).
    bool path = css.length >= 5 && slice_equal_ignore_case(slice_to(css, 5), TEXT("path("));
    if (!path) {
        struct css_shape_option shape = css_shape_parse(css);
        if (!shape.some)
            return (struct clip_path_option){};
        if (shape.value.geometry.kind == BASIC_SHAPE_NONE)
            return (struct clip_path_option){.some = true};
        struct clip_path clip = {.value = {.kind = CLIP_SHAPE, .shape = BOX(shape.value)}};
        return (struct clip_path_option){.some = true, .value = clip};
    }
    struct slice inner = slice_from(css, 5), rest;
    if (!slice_strip_suffix(inner, TEXT(")"), &rest))
        return (struct clip_path_option){};
    inner = slice_trim(rest);
    enum fill_rule rule = FILL_RULE_NONZERO;
    struct slice before, after;
    if (slice_split_once(inner, TEXT(","), &before, &after) && !starts_with_quote(slice_trim_start(before))) {
        // The fill rule is a keyword, in any case; the path data keeps its
        // case (`m` and `M` differ).
        struct slice name = slice_trim(before);
        bool found = false;
        for (uint32_t i = 0; i < FILL_RULE_ALL.count && !found; i++) {
            found = slice_equal_ignore_case(fill_rule_name(FILL_RULE_ALL.at[i]), name);
            if (found)
                rule = FILL_RULE_ALL.at[i];
        }
        if (!found)
            return (struct clip_path_option){};
        inner = slice_trim(after);
    }
    if (inner.length == 0)
        return (struct clip_path_option){};
    char quote = inner.at[0];
    if (quote != '\'' && quote != '"')
        return (struct clip_path_option){};
    if (inner.length < 2 || inner.at[inner.length - 1] != quote)
        return (struct clip_path_option){};
    struct slice data = slice_range(inner, 1, inner.length - 1);
    for (uint32_t i = 0; i < data.length; i++) {
        if (data.at[i] == quote)
            return (struct clip_path_option){};
    }
    struct path_option parsed = path_parse_d_whole(data);
    if (!parsed.some)
        return (struct clip_path_option){};
    struct scalar_f32_list_pair_list commands = {};
    EACH (seg, parsed.value.value) {
        switch (seg->kind) {
        case SEG_MOVE:
            PUSH(&commands,
                 ((struct scalar_f32_list_pair){'M', LIST_OF(struct f32_list, seg->move.x, seg->move.y)}));
            break;
        case SEG_LINE:
            PUSH(&commands,
                 ((struct scalar_f32_list_pair){'L', LIST_OF(struct f32_list, seg->line.x, seg->line.y)}));
            break;
        case SEG_CUBIC:
            PUSH(&commands, ((struct scalar_f32_list_pair){
                                'C', LIST_OF(struct f32_list, seg->cubic.x1, seg->cubic.y1, seg->cubic.x2,
                                             seg->cubic.y2, seg->cubic.x, seg->cubic.y)}));
            break;
        case SEG_CLOSE:
            PUSH(&commands, ((struct scalar_f32_list_pair){'Z', {}}));
            break;
        }
    }
    struct clip clip = {.kind = CLIP_PATH, .path = {.rule = rule, .commands = commands}};
    return (struct clip_path_option){.some = true, .value = {.value = clip}};
}
