// kernel/style/src/shape.rs
#include "style.h"

// shape.rs:18-33
struct shape_length_option shape_length_parse(struct slice s) {
    struct slice rest = {};
    bool percent = slice_strip_suffix(s, TEXT("%"), &rest);
    if (percent)
        s = rest;
    else if (s.length >= 2 && slice_equal_ignore_case(slice_from(s, s.length - 2), TEXT("px")))
        s = slice_to(s, s.length - 2);
    struct f32_option n = num_css_f32(s);
    if (!n.some)
        return (struct shape_length_option){};
    struct shape_length length = {SHAPE_LENGTH_PX, .px = n.value};
    if (percent)
        length = (struct shape_length){SHAPE_LENGTH_PERCENT, .percent = n.value};
    return (struct shape_length_option){true, length};
}

// shape.rs:35-39
float shape_length_value(struct shape_length self) {
    return self.kind == SHAPE_LENGTH_PX ? self.px : self.percent;
}

// shape.rs:65-75
struct shape_radius_option shape_radius_parse(struct slice s) {
    if (slice_equal_ignore_case(s, TEXT("closest-side")))
        return (struct shape_radius_option){true, {SHAPE_RADIUS_CLOSEST}};
    if (slice_equal_ignore_case(s, TEXT("farthest-side")))
        return (struct shape_radius_option){true, {SHAPE_RADIUS_FARTHEST}};
    struct shape_length_option length = shape_length_parse(s);
    if (!length.some || shape_length_value(length.value) < 0.0f)
        return (struct shape_radius_option){};
    return (struct shape_radius_option){true, {SHAPE_RADIUS_LENGTH, .length = length.value}};
}

// shape.rs:137-258
struct css_shape_option css_shape_parse(struct slice input) {
    input = slice_trim(input);
    if (slice_equal_ignore_case(input, TEXT("none")))
        return (struct css_shape_option){true, {}};
    struct slice name = {}, body = {};
    if (!slice_split_once(input, TEXT("("), &name, &body))
        return (struct css_shape_option){};
    if (!slice_strip_suffix(body, TEXT(")"), &body))
        return (struct css_shape_option){};
    if (slice_contains(body, TEXT("(")) || slice_contains(body, TEXT(")")))
        return (struct css_shape_option){};
    if (slice_equal_ignore_case(name, TEXT("polygon"))) {
        struct shape_length_shape_length_pair_list points = {};
        bool evenodd = false;
        struct slice_list parts = slice_split(body, TEXT(","));
        for (uint32_t i = 0; i < parts.count; i++) {
            struct slice part = slice_trim(parts.at[i]);
            if (i == 0
                && (slice_equal_ignore_case(part, TEXT("nonzero"))
                    || slice_equal_ignore_case(part, TEXT("evenodd")))) {
                evenodd = slice_equal_ignore_case(part, TEXT("evenodd"));
                continue;
            }
            struct slice_list xy = slice_split_ascii_whitespace(part);
            if (xy.count != 2)
                return (struct css_shape_option){};
            struct shape_length_option x = shape_length_parse(xy.at[0]);
            if (!x.some)
                return (struct css_shape_option){};
            struct shape_length_option y = shape_length_parse(xy.at[1]);
            if (!y.some || points.count == 64)
                return (struct css_shape_option){};
            PUSH(&points, {x.value, y.value});
        }
        if (!points.count)
            return (struct css_shape_option){};
        struct css_shape shape = {};
        shape.geometry.kind = BASIC_SHAPE_POLYGON;
        shape.geometry.polygon.points = points;
        shape.geometry.polygon.evenodd = evenodd;
        return (struct css_shape_option){true, shape};
    }
    struct slice_list tokens = slice_split_ascii_whitespace(body);
    if (tokens.count > 8)
        return (struct css_shape_option){};
    bool is_circle = slice_equal_ignore_case(name, TEXT("circle"));
    if (is_circle || slice_equal_ignore_case(name, TEXT("ellipse"))) {
        uint32_t at = 0;
        while (at < tokens.count && !slice_equal_ignore_case(tokens.at[at], TEXT("at")))
            at++;
        struct shape_length_x2 position = {};
        if (at == tokens.count) {
            position = shape_center();
        } else {
            uint32_t tail = tokens.count - (at + 1);
            if (tail == 1 && slice_equal_ignore_case(tokens.at[at + 1], TEXT("center"))) {
                position = shape_center();
            } else if (tail == 2) {
                struct shape_length_option x = shape_length_parse(tokens.at[at + 1]);
                struct shape_length_option y = shape_length_parse(tokens.at[at + 2]);
                if (!x.some || !y.some)
                    return (struct css_shape_option){};
                position.at[0] = x.value;
                position.at[1] = y.value;
            } else {
                return (struct css_shape_option){};
            }
        }
        struct css_shape shape = {};
        if (is_circle) {
            struct shape_radius radius = {SHAPE_RADIUS_CLOSEST};
            if (at == 1) {
                struct shape_radius_option parsed = shape_radius_parse(tokens.at[0]);
                if (!parsed.some)
                    return (struct css_shape_option){};
                radius = parsed.value;
            } else if (at != 0) {
                return (struct css_shape_option){};
            }
            shape.geometry.kind = BASIC_SHAPE_CIRCLE;
            shape.geometry.circle.radius = radius;
            shape.geometry.circle.position = position;
        } else {
            struct shape_radius_x2 radii = {{{SHAPE_RADIUS_CLOSEST}, {SHAPE_RADIUS_CLOSEST}}};
            if (at == 2) {
                struct shape_radius_option x = shape_radius_parse(tokens.at[0]);
                struct shape_radius_option y = shape_radius_parse(tokens.at[1]);
                if (!x.some || !y.some)
                    return (struct css_shape_option){};
                radii.at[0] = x.value;
                radii.at[1] = y.value;
            } else if (at != 0) {
                return (struct css_shape_option){};
            }
            shape.geometry.kind = BASIC_SHAPE_ELLIPSE;
            shape.geometry.ellipse.radii = radii;
            shape.geometry.ellipse.position = position;
        }
        shape.position_written = at < tokens.count;
        return (struct css_shape_option){true, shape};
    }
    if (slice_equal_ignore_case(name, TEXT("inset"))) {
        uint32_t round = 0;
        while (round < tokens.count && !slice_equal_ignore_case(tokens.at[round], TEXT("round")))
            round++;
        struct shape_length radius = {SHAPE_LENGTH_PX, .px = 0.0f};
        if (round != tokens.count) {
            if (round + 2 != tokens.count)
                return (struct css_shape_option){};
            struct shape_length_option parsed = shape_length_parse(tokens.at[round + 1]);
            if (!parsed.some || shape_length_value(parsed.value) < 0.0f)
                return (struct css_shape_option){};
            radius = parsed.value;
        }
        uint32_t edge_count = round;
        if (edge_count == 0 || edge_count > 4)
            return (struct css_shape_option){};
        struct shape_length parsed[4] = {};
        for (uint32_t i = 0; i < edge_count; i++) {
            struct shape_length_option edge = shape_length_parse(tokens.at[i]);
            if (!edge.some)
                return (struct css_shape_option){};
            parsed[i] = edge.value;
        }
        struct shape_length_x4 edges = {};
        switch (edge_count) {
        case 1:
            edges = (struct shape_length_x4){{parsed[0], parsed[0], parsed[0], parsed[0]}};
            break;
        case 2:
            edges = (struct shape_length_x4){{parsed[0], parsed[1], parsed[0], parsed[1]}};
            break;
        case 3:
            edges = (struct shape_length_x4){{parsed[0], parsed[1], parsed[2], parsed[1]}};
            break;
        default:
            edges = (struct shape_length_x4){{parsed[0], parsed[1], parsed[2], parsed[3]}};
            break;
        }
        struct css_shape shape = {};
        shape.geometry.kind = BASIC_SHAPE_INSET;
        shape.geometry.inset.edges = edges;
        shape.geometry.inset.radius = radius;
        return (struct css_shape_option){true, shape};
    }
    return (struct css_shape_option){};
}

// shape.rs:333-335
struct shape_outside_option shape_outside_parse(struct slice input) {
    struct css_shape_option parsed = css_shape_parse(input);
    if (!parsed.some)
        return (struct shape_outside_option){};
    return (struct shape_outside_option){true, {parsed.value.geometry}};
}

// shape.rs:353-355
struct shape_length_x2 shape_center(void) {
    struct shape_length half = {SHAPE_LENGTH_PERCENT, .percent = 50.0f};
    return (struct shape_length_x2){{half, half}};
}
