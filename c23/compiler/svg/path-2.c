// svg-parse/src/path.rs
#include "svg.h"

// path.rs:76-82
// svg.h does not declare `path_lexer_skip_sep`; path.c keeps its own copy static, so this file has one too.
static void path_lexer_skip_sep(struct path_lexer *self) {
    path_lexer_skip(self);
    if (self->i < self->s.count && self->s.at[self->i] == ',') {
        self->i++;
        path_lexer_skip(self);
    }
}

// path.rs:435-450
// Pairs of numbers; an odd trailing coordinate is dropped, and a syntax error ends the list.
struct f32_f32_pair_list path_parse_points(struct slice text) {
    struct path_lexer lx = {(struct u8_list){(uint8_t *)text.at, text.length, 0}, 0};
    path_lexer_skip_sep(&lx);
    struct f32_f32_pair_list out = {};
    for (;;) {
        struct f32_option x = path_lexer_number(&lx);
        if (!x.some)
            break;
        struct f32_option y = path_lexer_number(&lx);
        if (!y.some)
            break;
        PUSH(&out, ((struct f32_f32_pair){x.value, y.value}));
    }
    return out;
}

// path.rs:458-468
// A polyline, or a closed polygon.
struct path path_polyline(struct f32_f32_pair_list points, bool close) {
    struct seg_list segs = {};
    if (points.count) {
        PUSH(&segs, ((struct seg){SEG_MOVE, .move = {points.at[0].first, points.at[0].second}}));
        EACH (point, SUBLIST(points, 1, points.count))
            PUSH(&segs, ((struct seg){SEG_LINE, .line = {point->first, point->second}}));
        if (close)
            PUSH(&segs, ((struct seg){SEG_CLOSE}));
    }
    return (struct path){segs};
}
