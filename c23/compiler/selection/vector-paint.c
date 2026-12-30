// vector/src/lower.rs and vector/src/lower/modes.rs
#include "vector.h"
#include "../schema/schema.h"
#include <float.h>

static bool prefix(struct slice text, struct slice start) {
    return text.length >= start.length && slice_equal_ignore_case(slice_to(text, start.length), start);
}

static struct u8_option color_role(struct slice text) {
    text = slice_trim(text);
    bool exact = prefix(text, TEXT("-exact-"));
    if (exact)
        text = slice_from(text, 7);
    for (uint32_t i = 0; i < GENERATED_COLOR_ROLES.count; i++) {
        struct slice name = GENERATED_COLOR_ROLES.at[i].name;
        bool system = name.length && name.at[0] >= 'A' && name.at[0] <= 'Z';
        if (system != exact && slice_equal_ignore_case(name, text))
            return (struct u8_option){true, (uint8_t)i};
    }
    return (struct u8_option){};
}

static struct parsed_color_option unsupported(struct slice kind) {
    return (struct parsed_color_option){true, {.kind = PARSED_COLOR_UNSUPPORTED, .unsupported = kind}};
}

static struct parsed_color_option branch(struct slice text) {
    text = slice_trim(text);
    struct u32_option color = color_parse_srgb(text);
    if (color.some)
        return (struct parsed_color_option){true, {.kind = PARSED_COLOR_FIXED, .fixed = color.value}};
    if (!slice_starts(text, TEXT("#")) && color_parse(text).some)
        return unsupported(TEXT("wide-gamut"));
    return (struct parsed_color_option){};
}

// svg-parse/src/color.rs. Token lookup distinguishes an unsupported colour from an unknown name.
static struct parsed_color_option parse_color_value(struct slice text) {
    text = slice_trim(text);
    if (!text.length)
        return (struct parsed_color_option){};
    if (text.at[0] == '#')
        return branch(text);
    if (slice_ends(text, TEXT(")"))) {
        if (slice_starts(text, TEXT("-exact-platform-color(")))
            return unsupported(TEXT("platform"));
        if (prefix(text, TEXT("color(--")))
            return unsupported(TEXT("profiled"));
        struct slice_option inner = color_light_dark_args(text);
        if (inner.some) {
            struct size_option comma = color_top_level_comma(inner.value);
            if (!comma.some)
                return (struct parsed_color_option){};
            struct parsed_color_option light = branch(slice_to(inner.value, comma.value));
            struct parsed_color_option dark = branch(slice_from(inner.value, comma.value + 1));
            if (!light.some || !dark.some)
                return (struct parsed_color_option){};
            if (light.value.kind != PARSED_COLOR_FIXED || dark.value.kind != PARSED_COLOR_FIXED)
                return unsupported(TEXT("wide-gamut"));
            return (struct parsed_color_option){
                true, {.kind = PARSED_COLOR_LIGHT_DARK, .light_dark = {light.value.fixed, dark.value.fixed}}};
        }
    } else {
        EACH (role, GENERATED_COLOR_ROLES)
            if (slice_equal(role->name, text))
                return unsupported(TEXT("role"));
    }
    return branch(text);
}

struct slice_option vector_paint_url(struct slice text) {
    text = slice_trim(text);
    if (!prefix(text, TEXT("url(")))
        return (struct slice_option){};
    struct slice_slice_pair_option url = color_paint_url(slice_from(text, 4));
    if (!url.some)
        return (struct slice_option){};
    struct slice rest = url.value.second;
    if (rest.length && !slice_equal_ignore_case(rest, TEXT("none"))
        && !slice_equal_ignore_case(rest, TEXT("currentcolor")) && !parse_color_value(rest).some)
        return (struct slice_option){};
    return (struct slice_option){true, url.value.first};
}

static bool mode_colors(const struct plan *plan, struct slice name, struct slice_option *refused) {
    EACH (token, plan->theme) {
        if (token->kind || !token->slices.len || !slice_equal(plan_str(plan, token->name), name))
            continue;
        for (uint32_t i = 0; i < token->slices.len; i++) {
            struct slice value = plan_str(plan, plan->theme_slices.at[token->slices.start + i].value);
            struct parsed_color_option color = parse_color_value(value);
            if (!color.some || color.value.kind == PARSED_COLOR_UNSUPPORTED) {
                if (refused)
                    *refused = (struct slice_option){true, value};
                return false;
            }
        }
        return true;
    }
    return false;
}

bool vector_mode_published(const struct plan *plan, struct slice name) {
    return mode_colors(plan, name, nullptr);
}

struct record_paint vector_row(struct vector_lowering *lower, uint32_t site, struct record_dynamic what) {
    uint64_t key = ((uint64_t)site << 8) | what.kind;
    const uint32_t *row = u64_u32_map_get(lower->scratch.rows, key);
    if (row)
        return (struct record_paint){.kind = RECORD_PAINT_ROW, .row = (uint16_t)*row};
    uint32_t next = lower->scratch.record.rows.count;
    if (next >= UINT16_MAX) {
        if (!lower->scratch.row_limit_refused) {
            lower->scratch.row_limit_refused = true;
            vector_refuse(lower, site, TEXT("svg has more than 65535 dynamic paint rows"),
                          TEXT("Reduce state-bound fill, stroke or color bindings to at most 65,535"));
        }
        return (struct record_paint){.kind = RECORD_PAINT_NONE};
    }
    u64_u32_map_put(&lower->scratch.rows, key, next);
    PUSH(&lower->scratch.record.rows, {site, what});
    return (struct record_paint){.kind = RECORD_PAINT_ROW, .row = (uint16_t)next};
}

static bool own_role(const struct plan *plan, uint8_t role) {
    EACH (token, plan->theme) {
        struct u8_option named = color_role(plan_str(plan, token->role));
        if (named.some && named.value == role)
            return true;
    }
    return false;
}

static bool scoped_accent(const struct plan *plan) {
    EACH (binding, plan->bindings)
        if (binding->kind == BINDING_KIND_STYLE && binding->id == IDS_STYLE_ID_ACCENT_COLOR)
            return true;
    return false;
}

static bool role_paint(struct vector_lowering *lower, uint32_t site, struct record_dynamic what,
                       uint8_t id, struct record_paint *out) {
    if (!lower->apple)
        return false;
    const struct color_role *role = &GENERATED_COLOR_ROLES.at[id];
    bool system = !slice_starts(role->ios, TEXT("@"));
    bool accent = slice_is(role->name, "AccentColorText") || slice_starts(role->ios, TEXT("@tint"));
    bool own = own_role(lower->plan, id);
    if (accent && (!own || slice_is(role->name, "AccentColor")) && (!system || scoped_accent(lower->plan))) {
        *out = vector_row(lower, site, what);
        return true;
    }
    if (system && !own) {
        *out = (struct record_paint){.kind = RECORD_PAINT_SYSTEM, .system = (uint8_t)(id + 1)};
        return true;
    }
    return false;
}

bool vector_color(struct vector_lowering *lower, uint32_t site, struct record_dynamic what,
                  struct lower_value value, struct record_paint current, struct record_paint *out) {
    const struct plan *plan = lower->plan;
    if (value.kind == LOWER_VALUE_BOUND) {
        *out = vector_row(lower, site, what);
        return true;
    }
    if (value.kind != LOWER_VALUE_STR) {
        struct slice name = what.kind == RECORD_DYNAMIC_FILL ? TEXT("Fill")
                            : what.kind == RECORD_DYNAMIC_STROKE ? TEXT("Stroke") : TEXT("Color");
        vector_refuse(lower, site, format("{} {}", name, vector_value_debug(value)), TEXT("Write a colour"));
        return false;
    }
    struct slice text = value.str;
    struct slice_option refused = {};
    mode_colors(plan, text, &refused);
    if (refused.some) {
        vector_refuse(lower, site,
                      format("the theme token {:?} as SVG paint because a mode gives it {:?}",
                             text, refused.value),
                      format("Set {} to a hex, rgb(), named or light-dark() colour in every mode", text));
        return false;
    }
    struct slice trimmed = slice_trim(text);
    if (what.kind != RECORD_DYNAMIC_COLOR && slice_equal_ignore_case(trimmed, TEXT("none"))) {
        *out = (struct record_paint){.kind = RECORD_PAINT_NONE};
        return true;
    }
    if (slice_equal_ignore_case(trimmed, TEXT("currentcolor"))) {
        *out = current;
        return true;
    }
    if (vector_paint_url(trimmed).some) {
        vector_refuse(lower, site, format("the paint {:?}: gradients and patterns", text),
                      TEXT("Use a colour, currentColor or none"));
        return false;
    }
    struct parsed_color_option color = parse_color_value(text);
    struct slice_option token = {};
    if (!color.some) {
        EACH (row, plan->theme) {
            if (slice_equal(plan_str(plan, row->name), text)) {
                token = (struct slice_option){true, plan_str(plan, row->value)};
                color = parse_color_value(token.value);
                break;
            }
        }
    }
    struct u8_option role = color_role(token.some ? token.value : text);
    if (role.some && role_paint(lower, site, what, role.value, out))
        return true;
    if (color.some && color.value.kind == PARSED_COLOR_FIXED) {
        *out = (struct record_paint){.kind = RECORD_PAINT_COLOR,
                                     .color = {color.value.fixed, color.value.fixed}};
        return true;
    }
    if (color.some && color.value.kind == PARSED_COLOR_LIGHT_DARK) {
        *out = (struct record_paint){.kind = RECORD_PAINT_COLOR,
                                     .color = {color.value.light_dark.light, color.value.light_dark.dark}};
        return true;
    }
    if (token.some && role.some) {
        vector_refuse(lower, site,
                      format("the theme token {:?} as SVG paint because its value is the system role {:?}",
                             text, token.value),
                      format("Set {} to an explicit pair such as light-dark(#FFFFFF, #1C1C1E)", text));
    } else if (color.some) {
        vector_refuse(lower, site,
                      format("the colour {:?} (Unsupported({:?})): roles, platform colours "
                             "and wide-gamut colours",
                             text, color.value.unsupported),
                      TEXT("Use a hex, rgb(), named or light-dark() colour, or a theme token"));
    } else {
        vector_refuse(lower, site, format("the paint {:?}", text),
                      TEXT("Use a colour, currentColor, none or a theme token"));
    }
    return false;
}

static const struct lower_value *get(const struct vector_bindings *bindings, enum ids_style_id style) {
    uint32_t first = 0, end = bindings->styles.count;
    while (first < end) {
        uint32_t at = first + (end - first) / 2;
        const struct vector_binding *binding = &bindings->styles.at[at];
        if (binding->id == style)
            return &binding->value;
        if (binding->id < style)
            first = at + 1;
        else
            end = at;
    }
    return nullptr;
}

static struct slice bad_value(enum ids_style_id style, struct lower_value value) {
    return format("{} {}", vector_attribute_name(vector_style_debug(style)), vector_value_debug(value));
}

static void number(struct vector_lowering *lower, uint32_t site, const struct vector_bindings *bindings,
                   enum ids_style_id style, float *out, float minimum) {
    const struct lower_value *v = get(bindings, style);
    if (!v)
        return;
    if (v->kind == LOWER_VALUE_BOUND) {
        struct slice fix = style == IDS_STYLE_ID_STROKE_MITERLIMIT
                               ? TEXT("Write a literal number")
                               : TEXT("Write a literal number here, or bind it on each shape");
        vector_dynamic_style(lower, site, style, fix);
        return;
    }
    struct f32_option n = lower_length(*v);
    if (n.some && n.value >= minimum)
        *out = n.value;
    else
        vector_refuse(lower, site, bad_value(style, *v),
                      format("Write a literal number at least {}", minimum));
}

static void opacity(struct vector_lowering *lower, uint32_t site, const struct vector_bindings *bindings,
                    enum ids_style_id style, float *out) {
    const struct lower_value *v = get(bindings, style);
    if (!v)
        return;
    struct slice fix = TEXT("Write a literal number from 0 to 1");
    if (v->kind == LOWER_VALUE_BOUND)
        vector_dynamic_style(lower, site, style, fix);
    else if (v->kind == LOWER_VALUE_NUM) {
        float n = (float)v->num;
        *out = n < 0 ? 0 : n > 1 ? 1 : n;
    } else
        vector_refuse(lower, site, bad_value(style, *v), fix);
}

static void rule(struct vector_lowering *lower, uint32_t site, const struct vector_bindings *bindings,
                 enum ids_style_id style, bool *out) {
    const struct lower_value *v = get(bindings, style);
    if (!v)
        return;
    struct slice fix = TEXT("Write nonzero or evenodd");
    if (v->kind == LOWER_VALUE_STR && slice_in(v->str, "nonzero", "evenodd"))
        *out = slice_is(v->str, "evenodd");
    else if (v->kind == LOWER_VALUE_BOUND)
        vector_dynamic_style(lower, site, style, fix);
    else
        vector_refuse(lower, site, bad_value(style, *v), fix);
}

static void stroke(struct vector_lowering *lower, uint32_t site, const struct vector_bindings *bindings,
                   struct record_shape *shape) {
    const struct lower_value *cap = get(bindings, IDS_STYLE_ID_STROKE_LINECAP);
    if (cap) {
        struct slice text = cap->kind == LOWER_VALUE_STR ? cap->str : (struct slice){};
        if (slice_is(text, "butt"))
            shape->cap = RECORD_CAP_BUTT;
        else if (slice_is(text, "round"))
            shape->cap = RECORD_CAP_ROUND;
        else if (slice_is(text, "square"))
            shape->cap = RECORD_CAP_SQUARE;
        else
            vector_refuse(lower, site, format("stroke-linecap {}", vector_value_debug(*cap)),
                          TEXT("Write butt, round or square"));
    }
    const struct lower_value *join = get(bindings, IDS_STYLE_ID_STROKE_LINEJOIN);
    if (join) {
        struct slice text = join->kind == LOWER_VALUE_STR ? join->str : (struct slice){};
        if (slice_is(text, "miter"))
            shape->join = RECORD_JOIN_MITER;
        else if (slice_is(text, "round"))
            shape->join = RECORD_JOIN_ROUND;
        else if (slice_is(text, "bevel"))
            shape->join = RECORD_JOIN_BEVEL;
        else
            vector_refuse(lower, site,
                          format("stroke-linejoin {} (miter-clip and arcs are not built)",
                                 vector_value_debug(*join)),
                          TEXT("Write miter, round or bevel"));
    }
    const struct lower_value *dash = get(bindings, IDS_STYLE_ID_STROKE_DASHARRAY);
    if (!dash)
        return;
    struct f32_list list = {};
    if (dash->kind == LOWER_VALUE_STR) {
        if (vector_dashes(dash->str, &list))
            shape->dashes = list;
        else
            vector_refuse(lower, site, format("stroke-dasharray {:?}", dash->str),
                          TEXT("Write none or non-negative numbers"));
    } else if (dash->kind == LOWER_VALUE_NUM && dash->num > 0) {
        PUSH(&list, (float)dash->num);
        PUSH(&list, (float)dash->num);
        shape->dashes = list;
    } else if (dash->kind == LOWER_VALUE_BOUND) {
        vector_dynamic_style(lower, site, IDS_STYLE_ID_STROKE_DASHARRAY,
                             TEXT("Write a literal list here, or bind it on each shape"));
    } else {
        vector_refuse(lower, site, format("stroke-dasharray {}", vector_value_debug(*dash)),
                      TEXT("Write it as a literal"));
    }
}

struct vector_inherited vector_paint(struct vector_lowering *lower, uint32_t site,
                                     const struct vector_bindings *bindings,
                                     const struct vector_inherited *inherited) {
    struct vector_inherited paint = *inherited;
    // pathLength converts dashes in place on each receiving shape.
    if (inherited->shape.dashes.count)
        paint.shape.dashes = f32_list_clone(inherited->shape.dashes);
    const struct lower_value *color = get(bindings, IDS_STYLE_ID_TEXT_COLOR);
    if (color)
        vector_color(lower, site, (struct record_dynamic){.kind = RECORD_DYNAMIC_COLOR},
                     *color, inherited->current, &paint.current);
    for (unsigned i = 0; i < 2; i++) {
        enum ids_style_id style = i ? IDS_STYLE_ID_STROKE : IDS_STYLE_ID_FILL;
        const struct lower_value *v = get(bindings, style);
        if (!v)
            continue;
        struct record_dynamic what = {.kind = i ? RECORD_DYNAMIC_STROKE : RECORD_DYNAMIC_FILL};
        struct u16_option reference = vector_gradient_reference(lower, site, style, *v);
        struct record_paint ink = {.kind = RECORD_PAINT_CURRENT};
        if (reference.some || vector_color(lower, site, what, *v, paint.current, &ink)) {
            *(i ? &paint.shape.stroke : &paint.shape.fill) = ink;
            paint.gradients[i] = reference;
        }
    }
    number(lower, site, bindings, IDS_STYLE_ID_STROKE_WIDTH, &paint.shape.width, 0);
    number(lower, site, bindings, IDS_STYLE_ID_STROKE_MITERLIMIT, &paint.shape.miter, 1);
    number(lower, site, bindings, IDS_STYLE_ID_STROKE_DASHOFFSET, &paint.shape.dash_offset, -FLT_MAX);
    opacity(lower, site, bindings, IDS_STYLE_ID_FILL_OPACITY, &paint.shape.fill_opacity);
    opacity(lower, site, bindings, IDS_STYLE_ID_STROKE_OPACITY, &paint.shape.stroke_opacity);
    rule(lower, site, bindings, IDS_STYLE_ID_FILL_RULE, &paint.shape.even_odd);
    rule(lower, site, bindings, IDS_STYLE_ID_CLIP_RULE, &paint.clip_even_odd);
    stroke(lower, site, bindings, &paint.shape);
    return paint;
}
