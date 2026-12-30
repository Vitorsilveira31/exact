// kernel/style/src/gradient.rs
#include "style.h"

static const struct slice_extent_pair EXTENTS_1[] = {
    {TEXT("closest-side"), EXTENT_CLOSEST_SIDE},
    {TEXT("closest-corner"), EXTENT_CLOSEST_CORNER},
    {TEXT("farthest-side"), EXTENT_FARTHEST_SIDE},
    {TEXT("farthest-corner"), EXTENT_FARTHEST_CORNER},
};
static const struct slice_extent_pair_list EXTENTS = {(void *)EXTENTS_1, 4, 0};

static bool gradient_css_zero(struct slice word);
static struct slice gradient_position_number(struct slice word);

#define POSITION_WHY TEXT("a position is one or two of left/center/right, top/center/bottom, px or %")
#define RADIAL_WHY                                                                                           \
    TEXT("a radial gradient starts with circle or ellipse, an extent keyword or radii, and `at` a position")
#define DIRECTION_WHY TEXT("a direction is `to` and a side or corner, as `to top` or `to bottom right`")

// A `<length-percentage>` of a position or a radius.
static struct gradient_length gradient_percent(float percent) {
    return (struct gradient_length){GRADIENT_LENGTH_PERCENT, .percent = percent};
}

// gradient.rs:768-770
// A nonzero CSS number can round to zero in the stored `f32`.
static bool gradient_css_zero(struct slice word) {
    struct f64_option number = num_css_f64(word);
    return number.some && number.value == 0.0;
}

// gradient.rs:772-777
struct f32_option gradient_pixels(struct slice word) {
    struct slice_option px = word_strip_unit(word, TEXT("px"));
    if (px.some)
        return num_css_f32(px.value);
    if (gradient_css_zero(word))
        return (struct f32_option){true, 0.0f};
    return (struct f32_option){};
}

// gradient.rs:779-784
struct gradient_length_option gradient_length(struct slice word) {
    struct slice number = {};
    if (slice_strip_suffix(word, TEXT("%"), &number)) {
        struct f32_option percent = num_css_f32(number);
        if (!percent.some)
            return (struct gradient_length_option){};
        return (struct gradient_length_option){true, {GRADIENT_LENGTH_PERCENT, .percent = percent.value}};
    }
    struct f32_option px = gradient_pixels(word);
    if (!px.some)
        return (struct gradient_length_option){};
    return (struct gradient_length_option){true, {GRADIENT_LENGTH_PX, .px = px.value}};
}

// gradient.rs:786-800
struct f32_option gradient_angle(struct slice token) {
    struct slice_option number = word_strip_unit(token, TEXT("deg"));
    float per_degree = 1.0f;
    if (!number.some) {
        number = word_strip_unit(token, TEXT("grad"));
        per_degree = 0.9f;
    }
    if (!number.some) {
        number = word_strip_unit(token, TEXT("rad"));
        per_degree = 180.0f / 3.14159265358979323846f;
    }
    if (!number.some) {
        number = word_strip_unit(token, TEXT("turn"));
        per_degree = 360.0f;
    }
    if (!number.some)
        return gradient_css_zero(token) ? (struct f32_option){true, 0.0f} : (struct f32_option){};
    struct f32_option css = num_css_f32(number.value);
    if (!css.some)
        return (struct f32_option){};
    float deg = css.value * per_degree;
    if (!isfinite(deg))
        return (struct f32_option){};
    return (struct f32_option){true, deg};
}

// gradient.rs:803-836
bool gradient_linear_prelude_words(struct slice_list words, struct gradient_kind_bool_pair *out,
                                   struct slice *error) {
    if (words.count && slice_equal_ignore_case(words.at[0], TEXT("to"))) {
        struct bool_option x = {}, y = {};
        for (uint32_t i = 1; i < words.count; i++) {
            struct slice w = words.at[i];
            if (slice_equal_ignore_case(w, TEXT("left")) && !x.some)
                x = (struct bool_option){true, false};
            else if (slice_equal_ignore_case(w, TEXT("right")) && !x.some)
                x = (struct bool_option){true, true};
            else if (slice_equal_ignore_case(w, TEXT("top")) && !y.some)
                y = (struct bool_option){true, false};
            else if (slice_equal_ignore_case(w, TEXT("bottom")) && !y.some)
                y = (struct bool_option){true, true};
            else {
                *error = DIRECTION_WHY;
                return false;
            }
        }
        struct gradient_direction direction = {};
        if (x.some && y.some)
            direction = (struct gradient_direction){GRADIENT_DIRECTION_CORNER, .corner = {x.value, y.value}};
        else if (x.some)
            direction =
                (struct gradient_direction){GRADIENT_DIRECTION_ANGLE, .angle = x.value ? 90.0f : 270.0f};
        else if (y.some)
            direction =
                (struct gradient_direction){GRADIENT_DIRECTION_ANGLE, .angle = y.value ? 180.0f : 0.0f};
        else {
            *error = DIRECTION_WHY;
            return false;
        }
        *out = (struct gradient_kind_bool_pair){{GRADIENT_KIND_LINEAR, .linear = direction}, true};
        return true;
    }
    struct f32_option deg = words.count == 1 ? gradient_angle(words.at[0]) : (struct f32_option){};
    if (deg.some)
        *out = (struct gradient_kind_bool_pair){
            {GRADIENT_KIND_LINEAR, .linear = {GRADIENT_DIRECTION_ANGLE, .angle = deg.value}}, true};
    else
        *out = (struct gradient_kind_bool_pair){
            {GRADIENT_KIND_LINEAR, .linear = {GRADIENT_DIRECTION_ANGLE, .angle = 180.0f}}, false};
    return true;
}

// gradient.rs:840-863
bool gradient_conic_prelude_words(struct slice_list words, struct gradient_kind_bool_pair *out,
                                  struct slice *error) {
    float from = 0.0f;
    struct gradient_length_x2 at = {{gradient_percent(50.0f), gradient_percent(50.0f)}};
    bool starts = words.count
                  && (slice_equal_ignore_case(words.at[0], TEXT("from"))
                      || slice_equal_ignore_case(words.at[0], TEXT("at")));
    if (!starts) {
        *out = (struct gradient_kind_bool_pair){{GRADIENT_KIND_CONIC, .conic = {from, at}}, false};
        return true;
    }
    uint32_t i = 0;
    if (slice_equal_ignore_case(words.at[0], TEXT("from"))) {
        struct f32_option angle = words.count > 1 ? gradient_angle(words.at[1]) : (struct f32_option){};
        if (!angle.some) {
            *error = TEXT("`from` takes an angle, as `from 90deg`");
            return false;
        }
        from = angle.value;
        i = 2;
    }
    if (i < words.count) {
        if (!slice_equal_ignore_case(words.at[i], TEXT("at"))) {
            *error = TEXT("a conic gradient starts with `from <angle>` and `at <position>`");
            return false;
        }
        TRY(gradient_position(SUBLIST(words, i + 1, words.count), &at, error));
    }
    *out = (struct gradient_kind_bool_pair){{GRADIENT_KIND_CONIC, .conic = {from, at}}, true};
    return true;
}

// The closure `radius` of gradient.rs:872-876: a sign, then a digit or a `.` and a digit.
static bool gradient_radius_word(struct slice w) {
    if (w.length && (w.at[0] == '+' || w.at[0] == '-'))
        w = slice_from(w, 1);
    if (w.length && w.at[0] == '.')
        w = slice_from(w, 1);
    return w.length && is_ascii_digit((uint8_t)w.at[0]);
}

// The extent keyword of `EXTENTS` that `w` is, or null.
static const struct slice_extent_pair *gradient_extent_named(struct slice w) {
    EACH (e, EXTENTS)
        if (slice_equal_ignore_case(w, e->first))
            return e;
    return nullptr;
}

// The closure `keyword` of gradient.rs:877-882.
static bool gradient_radial_keyword(struct slice w) {
    return slice_equal_ignore_case(w, TEXT("circle")) || slice_equal_ignore_case(w, TEXT("ellipse"))
           || slice_equal_ignore_case(w, TEXT("at")) || gradient_extent_named(w);
}

// gradient.rs:868-956
bool gradient_radial_prelude_words(struct slice_list words, struct gradient_kind_bool_pair *out,
                                   struct slice *error) {
    struct gradient_length_x2 at = {{gradient_percent(50.0f), gradient_percent(50.0f)}};
    if (!(words.count && (gradient_radial_keyword(words.at[0]) || gradient_radius_word(words.at[0])))) {
        struct radial_size size = {RADIAL_SIZE_EXTENT, .extent = EXTENT_FARTHEST_CORNER};
        *out = (struct gradient_kind_bool_pair){{GRADIENT_KIND_RADIAL, .radial = {false, size, at}}, false};
        return true;
    }
    struct bool_option circle = {};
    bool has_extent = false;
    enum extent extent = EXTENT_FARTHEST_CORNER;
    struct gradient_length radii[3] = {};
    uint32_t radii_len = 0;
    bool has_last_radius = false;
    uint32_t last_radius = 0;
    for (uint32_t i = 0; i < words.count; i++) {
        struct slice w = words.at[i];
        const struct slice_extent_pair *named = gradient_extent_named(w);
        if (!circle.some && slice_equal_ignore_case(w, TEXT("circle"))) {
            circle = (struct bool_option){true, true};
        } else if (!circle.some && slice_equal_ignore_case(w, TEXT("ellipse"))) {
            circle = (struct bool_option){true, false};
        } else if (slice_equal_ignore_case(w, TEXT("at"))) {
            TRY(gradient_position(SUBLIST(words, i + 1, words.count), &at, error));
            break;
        } else if (gradient_radius_word(w)) {
            if (has_last_radius && last_radius + 1 != i) {
                *error = RADIAL_WHY;
                return false;
            }
            has_last_radius = true;
            last_radius = i;
            struct gradient_length_option length = gradient_length(w);
            if (!length.some) {
                *error =
                    TEXT("a radial gradient's radius is px or % (or unitless zero); other lengths are not "
                         "implemented");
                return false;
            }
            if (slice_starts(w, TEXT("-")) && !gradient_css_zero(gradient_position_number(w))) {
                *error = TEXT("a radial gradient's radius is not negative");
                return false;
            }
            if (radii_len < 3)
                radii[radii_len] = length.value;
            radii_len++;
        } else if (named) {
            if (has_extent) {
                *error = RADIAL_WHY;
                return false;
            }
            has_extent = true;
            extent = named->second;
        } else {
            *error = RADIAL_WHY;
            return false;
        }
    }
    uint32_t radius_count = radii_len < 3 ? radii_len : 3;
    struct radial_size size = {};
    if (radius_count == 0) {
        size =
            (struct radial_size){RADIAL_SIZE_EXTENT, .extent = has_extent ? extent : EXTENT_FARTHEST_CORNER};
    } else if (has_extent) {
        *error = TEXT("a radial gradient's size is an extent keyword or radii, not both");
        return false;
    } else if (radius_count == 1 && radii[0].kind == GRADIENT_LENGTH_PX && (!circle.some || circle.value)) {
        circle = (struct bool_option){true, true};
        size = (struct radial_size){RADIAL_SIZE_RADII, .radii = {{radii[0], radii[0]}}};
    } else if (radius_count == 1 && radii[0].kind == GRADIENT_LENGTH_PERCENT
               && (!circle.some || circle.value)) {
        *error = TEXT("a circle's radius is a px length, not a percentage");
        return false;
    } else if (radius_count == 2 && (!circle.some || !circle.value)) {
        circle = (struct bool_option){true, false};
        size = (struct radial_size){RADIAL_SIZE_RADII, .radii = {{radii[0], radii[1]}}};
    } else if (radius_count == 1 && circle.some && !circle.value) {
        *error = TEXT("an ellipse's size is two radii, horizontal then vertical, as `ellipse 120% 90%`");
        return false;
    } else if (radius_count == 2 && circle.some && circle.value) {
        *error = TEXT("a circle's size is one radius, as `circle 40px`");
        return false;
    } else {
        *error = RADIAL_WHY;
        return false;
    }
    *out = (struct gradient_kind_bool_pair){
        {GRADIENT_KIND_RADIAL, .radial = {circle.some && circle.value, size, at}},
        true,
    };
    return true;
}

// The closure `one` of gradient.rs:962-978: a keyword or a length, and the axes it may stand on
// (`horizontal`, `vertical`).
static bool gradient_position_one(struct slice w, struct gradient_length *length, bool *horizontal,
                                  bool *vertical) {
    *horizontal = true;
    *vertical = true;
    if (slice_equal_ignore_case(w, TEXT("left"))) {
        *length = gradient_percent(0.0f);
        *vertical = false;
    } else if (slice_equal_ignore_case(w, TEXT("right"))) {
        *length = gradient_percent(100.0f);
        *vertical = false;
    } else if (slice_equal_ignore_case(w, TEXT("top"))) {
        *length = gradient_percent(0.0f);
        *horizontal = false;
    } else if (slice_equal_ignore_case(w, TEXT("bottom"))) {
        *length = gradient_percent(100.0f);
        *horizontal = false;
    } else if (slice_equal_ignore_case(w, TEXT("center"))) {
        *length = gradient_percent(50.0f);
    } else {
        struct gradient_length_option parsed = gradient_length(w);
        if (!parsed.some)
            return false;
        *length = parsed.value;
    }
    return true;
}

// gradient.rs:959-999
bool gradient_position(struct slice_list words, struct gradient_length_x2 *out, struct slice *error) {
    struct gradient_length center = gradient_percent(50.0f);
    if (words.count == 1) {
        struct gradient_length a = {};
        bool x = false, y = false;
        if (!gradient_position_one(words.at[0], &a, &x, &y)) {
            *error = POSITION_WHY;
            return false;
        }
        *out = x ? (struct gradient_length_x2){{a, center}} : (struct gradient_length_x2){{center, a}};
        return true;
    }
    if (words.count == 2) {
        struct gradient_length a = {}, b = {};
        bool ax = false, ay = false, bx = false, by = false;
        if (!gradient_position_one(words.at[0], &a, &ax, &ay)
            || !gradient_position_one(words.at[1], &b, &bx, &by)) {
            *error = POSITION_WHY;
            return false;
        }
        if (ax && by) {
            *out = (struct gradient_length_x2){{a, b}};
            return true;
        }
        if (ay && bx) {
            *out = (struct gradient_length_x2){{b, a}};
            return true;
        }
        *error = POSITION_WHY;
        return false;
    }
    *error = TEXT("a position of three or four values is not implemented; give one or two");
    return false;
}

// The closure `percent` of gradient.rs:1010-1015. A conic stop's position may be an angle: its
// share of the turn.
static struct f32_option gradient_stop_percent(struct slice word, bool conic) {
    struct slice number = {};
    if (slice_strip_suffix(word, TEXT("%"), &number))
        return num_css_f32(number);
    if (!conic)
        return (struct f32_option){};
    struct f32_option deg = gradient_angle(word);
    if (!deg.some)
        return deg;
    return (struct f32_option){true, deg.value / 3.6f};
}

// gradient.rs:1037-1089: the words of one stop argument, a colour and its positions.
static bool gradient_stop_arg(struct slice arg, bool conic, struct gradient_stop_list *stops, bool *has_px,
                              struct slice *error) {
    struct gradient_words words_buf = gradient_collect_words(arg);
    struct slice_list words = gradient_words_as_slice(&words_buf);
    uint32_t split = words.count;
    while (split > 0 && words.count - split < 2
           && (num_is_css_number(gradient_position_number(words.at[split - 1]))
               || (conic && gradient_angle(words.at[split - 1]).some)))
        split--;
    if (split == 0) {
        *error = TEXT("colour hints (a lone position between stops) are not implemented");
        return false;
    }
    struct slice color_text = words.at[0];
    if (split > 1)
        color_text = slice_join(SUBLIST(words, 0, split), TEXT(" "));
    // As written first: `parse_light_dark` would take a `light-dark()` of legacy colours as their
    // bytes, losing a `none` or a hue.
    struct color_value_option parsed = wide_parse_written(color_text);
    if (!parsed.some)
        parsed = color_value_parse_light_dark(color_text);
    if (!parsed.some) {
        struct style_color_option fixed = style_color_parse(color_text);
        if (fixed.some)
            parsed = (struct color_value_option){true, {COLOR_VALUE_FIXED, .fixed = fixed.value}};
    }
    if (!parsed.some) {
        *error = TEXT("a stop's colour is a CSS colour (hex, `rgb()`, `hsl()`, `hwb()`, a named colour, "
                      "`transparent`) or `light-dark(a, b)`");
        return false;
    }
    struct color_value color = parsed.value;
    // LLP 1100 D3: nothing converts a profile's colour, so nothing mixes it.
    if (color.kind == COLOR_VALUE_PROFILED) {
        *error =
            TEXT("a color in a profile's space (`color(--name …)`) is drawn by the platform and never mixed: "
                 "not in a gradient");
        return false;
    }
    if (split == words.count)
        PUSH(stops, {color, 0.0f, STOP_UNIT_AUTO});
    for (uint32_t i = split; i < words.count; i++) {
        struct slice w = words.at[i];
        float n = 0.0f;
        enum stop_unit unit = STOP_UNIT_PX;
        struct f32_option percent = gradient_stop_percent(w, conic);
        if (percent.some) {
            n = percent.value;
            if (!(n >= 0.0f && n <= 100.0f)) {
                *error =
                    TEXT("a stop's position is from 0% to 100%; positions past the ends are not implemented");
                return false;
            }
            unit = STOP_UNIT_PERCENT;
        } else if (!conic) {
            struct f32_option px = gradient_pixels(w);
            if (!px.some) {
                *error =
                    TEXT("a stop's position is a percentage or a px length (or unitless zero); other lengths "
                         "are not implemented");
                return false;
            }
            *has_px = true;
            n = px.value;
        } else {
            *error = TEXT("a conic stop's position is a percentage or an angle");
            return false;
        }
        PUSH(stops, {color, n, unit});
    }
    return true;
}

// gradient.rs:1004-1111
bool gradient_stops(struct slice_option first_stop, struct slice_list rest, bool conic,
                    struct gradient_stop_list *out, struct slice *error) {
    struct gradient_stop_list stops = {};
    bool has_px = false;
    if (first_stop.some)
        TRY(gradient_stop_arg(first_stop.value, conic, &stops, &has_px, error));
    EACH (arg, rest)
        TRY(gradient_stop_arg(*arg, conic, &stops, &has_px, error));
    if (stops.count < 2) {
        *error = TEXT("a gradient needs at least two colour stops");
        return false;
    }
    if (stops.count > MAX_STOPS) {
        *error = TEXT("a gradient takes at most 64 colour stops");
        return false;
    }
    if (!has_px)
        gradient_fix_up(&stops);
    *out = stops;
    return true;
}

// gradient.rs:1114-1143
void gradient_fix_up(struct gradient_stop_list *stops) {
    uint32_t last = stops->count - 1;
    if (stops->at[0].unit == STOP_UNIT_AUTO) {
        stops->at[0].at = 0.0f;
        stops->at[0].unit = STOP_UNIT_PERCENT;
    }
    if (stops->at[last].unit == STOP_UNIT_AUTO) {
        stops->at[last].at = 100.0f;
        stops->at[last].unit = STOP_UNIT_PERCENT;
    }
    float high = -INFINITY;
    for (uint32_t k = 0; k < stops->count; k++) {
        if (stops->at[k].unit == STOP_UNIT_AUTO)
            continue;
        high = fmaxf(high, stops->at[k].at);
        stops->at[k].at = high;
    }
    uint32_t i = 0;
    while (i < last) {
        uint32_t from = i;
        i++;
        while (stops->at[i].unit == STOP_UNIT_AUTO)
            i++;
        float a = stops->at[from].at, b = stops->at[i].at;
        float gap = (float)(i - from);
        for (uint32_t k = from + 1; k < i; k++) {
            stops->at[k].at = a + (b - a) * (float)(k - from) / gap;
            stops->at[k].unit = STOP_UNIT_PERCENT;
        }
    }
}

// gradient.rs:1145-1149
static struct slice gradient_position_number(struct slice word) {
    struct slice number = {};
    if (slice_strip_suffix(word, TEXT("%"), &number))
        return number;
    struct slice_option px = word_strip_unit(word, TEXT("px"));
    return px.some ? px.value : word;
}
