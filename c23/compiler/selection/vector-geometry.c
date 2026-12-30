// vector/src/lower.rs and lower/dashes.rs
#include "vector.h"
#include "vector-basic.h"
#include <float.h>
#include <math.h>

static struct slice_option property_text(struct vector_value_option prop) {
    if (!prop.some)
        return (struct slice_option){};
    if (prop.value.kind == LOWER_VALUE_STR)
        return (struct slice_option){true, prop.value.str};
    if (prop.value.kind != LOWER_VALUE_NUM)
        return (struct slice_option){};
    struct builder text = {};
    put_f64(&text, prop.value.num);
    return (struct slice_option){true, built(&text)};
}

// A decimal at a binary32 midpoint can round differently from the binary64 value.
static float coordinate(struct vector_value_option prop) {
    if (prop.some && prop.value.kind == LOWER_VALUE_NUM) {
        double n = prop.value.num;
        if (fabs(n) <= FLT_MAX && (double)(float)n == n)
            return (float)n;
    }
    struct slice_option text = property_text(prop);
    return text.some ? lower_line_coordinate(text.value) : 0.0f;
}

static struct record_geometry geometry_path(struct seg_list segments) {
    struct record_geometry geometry = {.kind = RECORD_GEOMETRY_PATH};
    EACH (segment, segments)
        PUSH(&geometry.path, lower_seg(*segment));
    return geometry;
}

bool vector_geometry(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                     const struct vector_value_option text[6], const struct f32_option lengths[9],
                     struct record_geometry *out) {
    // Indices in LOWER_PROPS.
    enum { D, POINTS, X1, Y1, X2, Y2 };
    switch (ty) {
    case IDS_NODE_TYPE_SVG_PATH: {
        struct slice_option d = property_text(text[D]);
        if (!d.some)
            return false;
        struct path_size_list_bool_authored_command_list_tuple parsed = path_parse(d.value);
        uint32_t count = parsed.first.value.count;
        if (!parsed.third || !count) {
            struct slice trimmed = slice_trim(d.value);
            if (trimmed.length && !slice_is(trimmed, "none"))
                vector_refuse(l, site, format("path data {:?} has an error after its first {} segments",
                                              d.value, count),
                              TEXT("Correct the path data (SVG 2 §9.3 grammar)"));
            return false;
        }
        if (count > UINT16_MAX) {
            vector_refuse(l, site, format("path has {} segments (limit {})", count, UINT16_MAX),
                          TEXT("Simplify or split the path to at most 65,535 segments"));
            return false;
        }
        *out = geometry_path(parsed.first.value);
        return true;
    }
    case IDS_NODE_TYPE_SVG_POLYLINE:
    case IDS_NODE_TYPE_SVG_POLYGON: {
        struct slice_option points = property_text(text[POINTS]);
        if (!points.some)
            return false;
        struct f32_f32_pair_list pairs = path_parse_points(points.value);
        if (pairs.count < 2)
            return false;
        bool closed = ty == IDS_NODE_TYPE_SVG_POLYGON;
        size_t count = (size_t)pairs.count + closed;
        if (count > UINT16_MAX) {
            vector_refuse(l, site, format("{} has {} segments (limit {})", vector_tag(ty), count, UINT16_MAX),
                          TEXT("Simplify or split the shape to at most 65,535 segments"));
            return false;
        }
        *out = geometry_path(path_polyline(pairs, closed).value);
        return true;
    }
    case IDS_NODE_TYPE_SVG_LINE:
        *out = (struct record_geometry){.kind = RECORD_GEOMETRY_PATH};
        PUSH(&out->path, {.kind = RECORD_SEG_MOVE, .move = {coordinate(text[X1]), coordinate(text[Y1])}});
        PUSH(&out->path, {.kind = RECORD_SEG_LINE, .line = {coordinate(text[X2]), coordinate(text[Y2])}});
        return true;
    default: {
        struct record_geometry_option geometry =
            lower_basic_shape(ty, lower_geometry_length, (void *)lengths, false);
        if (geometry.some)
            *out = geometry.value;
        return geometry.some;
    }
    }
}

static bool separator(char ch) {
    return ch == ',' || is_ascii_space((uint8_t)ch);
}

static bool next_word(struct slice *text, struct slice *word) {
    uint32_t i = 0;
    while (i < text->length && separator(text->at[i]))
        i++;
    uint32_t start = i;
    while (i < text->length && !separator(text->at[i]))
        i++;
    if (i == start)
        return false;
    *word = slice_range(*text, start, i);
    *text = slice_from(*text, i);
    return true;
}

struct view_box_option vector_view_box(struct slice text) {
    float n[4];
    struct slice word;
    for (uint32_t i = 0; i < 4; i++)
        if (!next_word(&text, &word) || !slice_f32(word, &n[i]) || !isfinite(n[i]))
            return (struct view_box_option){};
    if (next_word(&text, &word) || n[2] <= 0.0f || n[3] <= 0.0f)
        return (struct view_box_option){};
    return (struct view_box_option){true, {n[0], n[1], n[2], n[3]}};
}

static bool position(struct slice text, uint8_t *out) {
    if (slice_is(text, "Min"))
        *out = 0;
    else if (slice_is(text, "Mid"))
        *out = 1;
    else if (slice_is(text, "Max"))
        *out = 2;
    else
        return false;
    return true;
}

bool vector_aspect(struct slice text, struct record_align *align, bool *slice) {
    struct slice_list words = slice_split_whitespace(text);
    if (!words.count || words.count > 2 || (words.count == 2 && !slice_in(words.at[1], "meet", "slice")))
        return false;
    struct slice word = words.at[0];
    struct record_align result = {};
    if (!slice_is(word, "none")) {
        if (word.length != 8 || word.at[0] != 'x' || word.at[4] != 'Y'
            || !position(slice_range(word, 1, 4), &result.x) || !position(slice_from(word, 5), &result.y))
            return false;
        result.fit = true;
    }
    *align = result;
    *slice = words.count == 2 && slice_is(words.at[1], "slice");
    return true;
}

bool vector_dashes(struct slice text, struct f32_list *out) {
    struct f32_list dashes = {};
    if (!slice_is(slice_trim(text), "none")) {
        struct slice word;
        bool solid = true;
        while (next_word(&text, &word)) {
            struct f32_option length = transform_parse_length(word);
            if (!length.some || length.value < 0.0f)
                return false;
            solid &= length.value == 0.0f;
            if (dashes.count <= UINT8_MAX)
                PUSH(&dashes, length.value);
        }
        if (solid)
            dashes.count = 0;
        if (dashes.count > UINT8_MAX || ((dashes.count & 1) && dashes.count > UINT8_MAX / 2))
            return false;
        if (dashes.count & 1) {
            uint32_t count = dashes.count;
            for (uint32_t i = 0; i < count; i++)
                PUSH(&dashes, dashes.at[i]);
        }
    }
    *out = dashes;
    return true;
}

// svg-parse/src/path.rs. The stroke uses the length of all subpaths including their closing lines.
struct path_point {
    double x, y;
};

static double distance(struct path_point a, struct path_point b) {
    double dx = b.x - a.x, dy = b.y - a.y;
    return sqrt(dx * dx + dy * dy);
}

static struct path_point midpoint(struct path_point a, struct path_point b) {
    return (struct path_point){(a.x + b.x) / 2.0, (a.y + b.y) / 2.0};
}

static double cubic_length(struct path_point a, struct path_point b, struct path_point c, struct path_point d,
                           uint32_t depth) {
    double chord = distance(a, d);
    double polygon = distance(a, b) + distance(b, c) + distance(c, d);
    if (depth >= 16 || polygon - chord <= 1e-6 * fmax(polygon, 1.0))
        return (chord + polygon) / 2.0;
    struct path_point ab = midpoint(a, b), bc = midpoint(b, c), cd = midpoint(c, d);
    struct path_point abc = midpoint(ab, bc), bcd = midpoint(bc, cd);
    struct path_point middle = midpoint(abc, bcd);
    return cubic_length(a, ab, abc, middle, depth + 1) + cubic_length(middle, bcd, cd, d, depth + 1);
}

static double path_length(struct record_seg_list segments) {
    struct path_point at = {}, start = {};
    double total = 0;
    EACH (s, segments) {
        switch (s->kind) {
        case RECORD_SEG_MOVE:
            at = start = (struct path_point){s->move.x, s->move.y};
            break;
        case RECORD_SEG_LINE: {
            struct path_point end = {s->line.x, s->line.y};
            total += distance(at, end);
            at = end;
            break;
        }
        case RECORD_SEG_CUBIC: {
            struct path_point first = {s->cubic.x1, s->cubic.y1}, second = {s->cubic.x2, s->cubic.y2};
            struct path_point end = {s->cubic.x, s->cubic.y};
            total += cubic_length(at, first, second, end, 0);
            at = end;
            break;
        }
        case RECORD_SEG_CLOSE:
            total += distance(at, start);
            at = start;
            break;
        }
    }
    return total;
}

static float scaled(float n, double unit) {
    double value = (double)n * unit;
    return value > FLT_MAX ? FLT_MAX : value < -FLT_MAX ? -FLT_MAX : (float)value;
}

void vector_dashes_to_user_units(struct record_shape *shape, const struct record_geometry *outline,
                                 float path_length_value, double margin) {
    double length = path_length(record_geometry_segments(outline));
    if (length == 0.0)
        shape->dashes.count = 0;
    double unit = (length + margin) / (double)path_length_value;
    EACH (n, shape->dashes)
        *n = scaled(*n, unit);
    shape->dash_offset = scaled(shape->dash_offset, unit);
}
