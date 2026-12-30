// web/src/styles.rs and css_sheet.rs, kernel/style/src/style/css.rs
#include "live-styles.h"
#include "editor.h"
#include "preview.h"
#include "closure.h"
#include "height-drag.h"
#include "styles-caption.h"
#include "styles-ground.h"
#include "keyframes.h"
#include "paint-parts.h"
#include "viewport-pointer.h"
#include "actions.h"
#include "emit-expr.h"
#include "../core-link/theme-batch.h"
#include "../style/style/grid-css.h"

static bool accent_sheet(struct web_projection *context, struct slice text, struct slice *error);

// A slice index uses mixed radix, with the first axis most significant (LLP 1121 D5).
bool web_theme_prepare(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t count = 1;
    EACH (axis, plan->axes) {
        struct slice_list values = slice_split(plan_str(plan, axis->values), TEXT("|"));
        if (!values.count || count > UINT32_MAX / values.count) {
            *error = TEXT("The theme has too many mode combinations");
            return false;
        }
        count *= values.count;
        PUSH(&context->axis_values, values);
    }
    uint32_t step = count;
    context->tuples = count;
    EACH (values, context->axis_values) {
        step /= values->count;
        PUSH(&context->axis_steps, step);
    }
    TRY(web_looks_prepare(context, error));
    if (plan->axes.count) {
        EACH (action, plan->actions) {
            EACH (op, bytecode_instructions(plan_code(plan, action->body))) {
                if (op->ok && op->value.op == OPCODE_COMMAND
                    && slice_is(plan_str(plan, (struct str_id){op->value.args.at[0]}), "setMode"))
                    context->window_mode = true;
            }
        }
    }
    EACH (row, plan->theme) {
        if (row->slices.len && (row->slices.len != count || row->slices.start > plan->theme_slices.count
                               || count > plan->theme_slices.count - row->slices.start)) {
            *error = format("Expected one value per mode combination for {}", plan_str(plan, row->name));
            return false;
        }
    }
    if (!plan->theme.count)
        return true;
    web_ink_prepare(context);
    struct declaration_scope profiles = style_bind_profiles(plan);
    EACH (row, plan->theme) {
        struct u8_option role = roles_role(plan_str(plan, row->role));
        if (!role.some)
            continue;
        struct slice text = plan_str(plan, row->value);
        struct color_value_option color = color_value_parse_light_dark(text);
        if (!color.some) {
            struct style_color_option fixed = style_color_parse(text);
            if (!fixed.some)
                continue;
            color.value = (struct color_value){COLOR_VALUE_FIXED, .fixed = fixed.value};
        }
        PUSH(&context->roles.table, {role.value, color.value});
    }
    declaration_scope_drop(&profiles);
    EACH (row, plan->theme) {
        if (slice_is(plan_str(plan, row->role), "AccentColor"))
            return accent_sheet(context, plan_str(plan, row->value), error);
    }
    return true;
}

static bool pinned(const struct web_projection *context, struct slice text, uint32_t *tuple) {
    const struct plan *plan = context->plan;
    uint64_t pinned_axes = 0;
    for (size_t start = 0, i = 0; i <= text.length; i++) {
        if (i != text.length && text.at[i] != ' ' && text.at[i] != ',')
            continue;
        struct slice pin = slice_range(text, start, i);
        start = i + 1;
        if (!pin.length)
            continue;
        struct slice name, value;
        if (!slice_split_once(pin, TEXT("="), &name, &value))
            return false;
        uint32_t a = 0;
        while (a < plan->axes.count && !slice_equal(plan_str(plan, plan->axes.at[a].name), name))
            a++;
        if (a == plan->axes.count || a >= 64 || (pinned_axes & (UINT64_C(1) << a)))
            return false;
        pinned_axes |= UINT64_C(1) << a;
        struct slice_list choices = context->axis_values.at[a];
        uint32_t v = 0;
        while (v < choices.count && !slice_equal(choices.at[v], value))
            v++;
        if (v == choices.count)
            return false;
        uint32_t step = context->axis_steps.at[a];
        uint32_t old = (*tuple / step) % choices.count;
        *tuple = *tuple - old * step + v * step;
    }
    return pinned_axes != 0;
}

static bool node_mode(struct web_projection *context, struct bindings_row_list bindings, uint32_t *tuple,
                      struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t depth = context->depth;
    while (context->mode_at_depth.count <= depth)
        PUSH(&context->mode_at_depth, 0);
    while (context->mode_js.count <= depth)
        PUSH(&context->mode_js, ((struct slice){}));
    struct slice js = depth ? context->mode_js.at[depth - 1] : (struct slice){};
    if (!depth && context->window_mode)
        js = TEXT("(s.mode||0)");
    *tuple = depth ? context->mode_at_depth.at[depth - 1] : 0;
    EACH (binding, bindings) {
        if (binding->kind != BINDING_KIND_STYLE || binding->id != GENERATED_STYLE_ID_MODE)
            continue;
        struct plan_value value;
        TRY(web_evaluate(context, binding->expr, &value, error));
        struct slice_option text = plan_value_as_str(&value);
        if (context->actions && (js.length || !unsettled_is_literal(plan, plan_code(plan, binding->expr)))) {
            struct builder argument = {};
            TRY(web_emit_expr(context, binding->expr, &argument, error));
            js = format("pinMode({},{})", js.length ? js : format("{}", *tuple), built(&argument));
            context->page.mode_helpers = true;
        }
        if (!text.some || !pinned(context, text.value, tuple)) {
            *error = TEXT("Set -exact-mode to declared axis=value pairs");
            return false;
        }
    }
    context->mode_at_depth.at[depth] = *tuple;
    context->mode_js.at[depth] = js;
    return true;
}

static void number(struct builder *out, double value) {
    if (value == 0)
        put_byte(out, '0');
    else if ((float)value == value)
        put_f32(out, (float)value);
    else
        put_f64(out, value);
}

static void css_length_number(struct builder *out, float value) {
    if (fabsf(value) < 1e9f && truncf(value) == value)
        put_format(out, "{}", (int32_t)value);
    else
        put_f32(out, value);
}

static void quoted_css(struct builder *out, struct slice text) {
    put_byte(out, '"');
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t c = text.at[i];
        switch (c) {
        case '<':
            put(out, TEXT("\\3c "));
            break;
        case '\n':
            put(out, TEXT("\\a "));
            break;
        case '\r':
            put(out, TEXT("\\d "));
            break;
        case '\f':
            put(out, TEXT("\\c "));
            break;
        default:
            if (c == '"' || c == '\\')
                put_byte(out, '\\');
            put_byte(out, c);
        }
    }
    put_byte(out, '"');
}

bool web_font_faces(struct web_projection *context, struct slice *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct builder sheet = {};
    EACH (family, plan->families) {
        for (uint32_t i = 0; i < family->faces.len; i++) {
            const struct faces_row *face = plan_face(plan, family->faces.start + i);
            struct slice source = plan_str(plan, face->source), name;
            if (!web_local_asset(source, &name, nullptr) || !slice_slice_map_has(context->assets.urls, name)) {
                *error = format("Place the local font {} under assets/", source);
                return false;
            }
            put(&sheet, TEXT("@font-face{font-family:"));
            quoted_css(&sheet, plan_str(plan, family->name));
            put(&sheet, TEXT(";src:url("));
            quoted_css(&sheet, web_asset_url_for(&context->assets.urls, source));
            put_format(&sheet, ") format(\"woff2\");font-weight:{}", face->weight);
            if (face->weight_max != face->weight)
                put_format(&sheet, " {}", face->weight_max);
            put_format(&sheet, ";font-stretch:{}%", face->stretch_min / 10.0);
            if (face->stretch_max != face->stretch_min)
                put_format(&sheet, " {}%", face->stretch_max / 10.0);
            put(&sheet, TEXT(";font-style:"));
            put(&sheet, face->italic ? TEXT("italic") : TEXT("normal"));
            put(&sheet, TEXT(";font-display:swap}"));
        }
    }
    *out = built(&sheet);
    return true;
}

static bool font_stack(struct builder *out, const struct plan *plan, uint32_t handle) {
    if (handle >= plan->stacks.count)
        return false;
    struct stack_members_range members = plan_stack(plan, handle)->members;
    for (uint32_t i = 0; i < members.len; i++) {
        if (i)
            put_byte(out, ',');
        const struct stack_members_row *member = plan_stack_member(plan, members.start + i);
        if (member->kind != STACK_MEMBER_KIND_FAMILY)
            put(out, stack_member_kind_name(member->kind));
        else if (member->family.some)
            quoted_css(out, plan_str(plan, plan_familie(plan, member->family.value)->name));
        else
            return false;
    }
    return members.len != 0;
}

static bool font_bits(struct builder *out, enum generated_style_id id, uint32_t bits) {
    struct slice_list names = generated_style_id_enum_names(id);
    if (!names.count)
        return false;
    if (!bits) {
        put(out, names.at[0]);
        return true;
    }
    // The ligature keyword "none" combines several bits and owns no bit of its own.
    for (uint32_t i = 1; i < names.count && bits; i++) {
        if (id == GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES && slice_is(names.at[i], "none"))
            continue;
        if (bits & 1) {
            if (out->length)
                put_byte(out, ' ');
            put(out, names.at[i]);
        }
        bits >>= 1;
    }
    return !bits;
}

static void offset(struct builder *out, float value) {
    put(out, value < 0 ? TEXT(" - ") : TEXT(" + "));
    css_length_number(out, fabsf(value));
    put(out, TEXT("px)"));
}

static bool needs_owner(void *, const struct calc_node *node) {
    if (node->kind == CALC_NODE_VALUE)
        return node->value.unit.kind == CALC_UNIT_CONTAINER;
    if (node->kind != CALC_NODE_ENV)
        return false;
    switch (node->env.kind) {
    case ENV_TERM_INSET:
    case ENV_TERM_SEGMENT:
    case ENV_TERM_REGION:
    case ENV_TERM_TITLE_BAR:
    case ENV_TERM_TITLE_BAR_OR:
        return false;
    default:
        return true;
    }
}

// The kernel serializes checked trees. Raw fallback text still needs the web publisher's
// token-boundary checks, and owner-relative lengths require a containing element's rules.
static bool comparison(struct builder *out, const struct calc_comparison *value) {
    const struct calc_node *tree = calc_comparison_node(value);
    if (!tree || calc_node_any(tree, needs_owner, nullptr))
        return false;
    struct builder text = {};
    calc_comparison_css(value, &text);
    struct slice css = built(&text);
    if (slice_contains(css, TEXT("-exact-"))) {
        EACH (region, REGION_ALL)
            css = slice_replace(css, region_prefix(*region), TEXT("safe-area-inset-"));
    }
    put(out, css);
    return true;
}

static bool dimension(struct builder *out, enum generated_style_id id, struct dimension d) {
    switch (d.kind) {
    case DIMENSION_AUTO:
        put(out, id == GENERATED_STYLE_ID_MAX_HEIGHT || id == GENERATED_STYLE_ID_MAX_WIDTH ? TEXT("none")
                                                                                           : TEXT("auto"));
        break;
    case DIMENSION_INTRINSIC:
        put(out, intrinsic_size_name(d.intrinsic));
        break;
    case DIMENSION_POINTS:
        css_length_number(out, d.points);
        put(out, TEXT("px"));
        break;
    case DIMENSION_PERCENT:
        css_length_number(out, d.percent);
        put_byte(out, '%');
        break;
    case DIMENSION_CALC:
        put(out, TEXT("calc("));
        css_length_number(out, d.calc.percent);
        put_byte(out, '%');
        offset(out, d.calc.pixels);
        break;
    case DIMENSION_VIEWPORT:
        css_length_number(out, d.viewport.value);
        put(out, viewport_unit_name(d.viewport.unit));
        break;
    case DIMENSION_SEGMENT:
        if (!ENV_LINKED.some)
            return false;
        ENV_LINKED.value.css(d.segment.first, d.segment.second, d.segment.third, d.segment.fourth, out);
        break;
    case DIMENSION_COMPARE:
        return comparison(out, &d.compare);
    case DIMENSION_REGION:
    case DIMENSION_ENV: {
        float plus = d.kind == DIMENSION_REGION ? d.region.third : d.env.fallback;
        enum env_edge edge = d.kind == DIMENSION_REGION ? d.region.second : d.env.edge;
        if (plus != 0)
            put(out, TEXT("calc("));
        put_format(out, "env(safe-area-inset-{})", env_edge_name(edge));
        if (plus != 0)
            offset(out, plus);
        break;
    }
    default:
        return false;
    }
    return true;
}

static bool relative(struct builder *out, struct relative_unit unit, float value) {
    switch (unit.kind) {
    case RELATIVE_UNIT_EM:
    case RELATIVE_UNIT_REM:
        css_length_number(out, value);
        put(out, unit.kind == RELATIVE_UNIT_EM ? TEXT("em") : TEXT("rem"));
        break;
    case RELATIVE_UNIT_VIEWPORT:
        css_length_number(out, value);
        put(out, viewport_unit_name(unit.viewport));
        break;
    case RELATIVE_UNIT_TEXT_STYLE:
    case RELATIVE_UNIT_RAMP: {
        struct env_env env = env_env_default();
        css_length_number(out, value * relative_unit_basis(&unit, MEDIUM, MEDIUM, 1, &env) / MEDIUM);
        put(out, TEXT("rem"));
        break;
    }
    case RELATIVE_UNIT_HAIRLINE:
        put(out, TEXT("var(--exact-hairline, 1px)"));
        break;
    case RELATIVE_UNIT_TEXT_STYLE_AT_MOST: {
        struct env_env env = env_env_default();
        float rem = relative_unit_basis(&unit, MEDIUM, MEDIUM, 1, &env) / MEDIUM;
        put_format(out, "min({}rem, {}px)", (double)rem, (double)value);
        break;
    }
    case RELATIVE_UNIT_FONT_MATH:
        return comparison(out, &unit.font_math);
    default:
        return false;
    }
    return true;
}

static bool paired(struct color_value color) {
    struct color_value_option override = roles_painted_override(color);
    if (override.some)
        color = override.value;
    switch (color.kind) {
    case COLOR_VALUE_LIGHT_DARK:
        return true;
    case COLOR_VALUE_WIDE: {
        const struct wide_value *value = wide(color.wide);
        return value && value->dark.some;
    }
    case COLOR_VALUE_PLATFORM: {
        const struct platform_color *p = roles_platform(color.platform);
        return p && (p->web.some ? slice_contains(p->web.value, TEXT("light-dark(")) : paired(p->fallback));
    }
    case COLOR_VALUE_ROLE: {
        const struct color_role *role = roles_role_of(color.role);
        return role && !roles_is_css_system(role) && !roles_web_accent(role);
    }
    default:
        return false;
    }
}

void web_paint_color(struct web_page *page, struct builder *out, struct color_value color) {
    page->paired_paint |= paired(color);
    gradient_color_css(out, color);
}

static void svg_url(struct builder *out, struct slice id) {
    put(out, TEXT("url(#"));
    for (uint32_t i = 0; i < id.length; i++) {
        uint8_t c = id.at[i];
        if (c <= ' ' || c == 127 || c == '<') {
            put_format(out, "\\{:x} ", (uint32_t)c);
        } else {
            if (c == '(' || c == ')' || c == '"' || c == '\'' || c == '\\')
                put_byte(out, '\\');
            put_byte(out, c);
        }
    }
    put_byte(out, ')');
}

static void svg_paint(struct web_page *page, struct builder *out, const struct paint *value) {
    switch (value->kind) {
    case PAINT_NONE:
        put(out, TEXT("none"));
        break;
    case PAINT_CURRENT_COLOR:
        put(out, TEXT("currentcolor"));
        break;
    case PAINT_COLOR:
        web_paint_color(page, out, value->color);
        break;
    case PAINT_URL:
        svg_url(out, value->url.url);
        switch (value->url.fallback.kind) {
        case PAINT_FALLBACK_DEFAULT:
            break;
        case PAINT_FALLBACK_NONE:
            put(out, TEXT(" none"));
            break;
        case PAINT_FALLBACK_CURRENT_COLOR:
            put(out, TEXT(" currentcolor"));
            break;
        case PAINT_FALLBACK_COLOR:
            put_byte(out, ' ');
            web_paint_color(page, out, value->url.fallback.color);
            break;
        }
        break;
    }
}

bool web_svg_region(const struct nodes_row *node, enum generated_style_id id) {
    if (node->node_type != GENERATED_NODE_TYPE_SVG_PATTERN && node->node_type != GENERATED_NODE_TYPE_SVG_FILTER
        && node->node_type != GENERATED_NODE_TYPE_SVG_FE)
        return false;
    return id == GENERATED_STYLE_ID_X || id == GENERATED_STYLE_ID_Y || id == GENERATED_STYLE_ID_WIDTH
           || id == GENERATED_STYLE_ID_HEIGHT;
}

// At Y = .17913, black and white have the same contrast against the accent (web/src/tint.rs).
const struct slice WEB_ACCENT_TEXT =
    TEXT("color(from var(--exact-accent) xyz calc((.17913 - y)*1e6) "
         "calc((.17913 - y)*1e6) calc((.17913 - y)*1e6)/1)");
static const struct slice READ_ACCENT = TEXT("accent-color:var(--exact-accent,auto);");

static bool accent_sheet(struct web_projection *context, struct slice text, struct slice *error) {
    struct bindings_row binding = {
        .kind = BINDING_KIND_STYLE, .id = GENERATED_STYLE_ID_ACCENT_COLOR, .written = true};
    struct plan_value value = {PLAN_VALUE_STR, .str = text};
    struct style_props style = {};
    enum generated_style_id id;
    if (!style_set_binding_style(&style, binding, &value, context->plan, &id)) {
        *error = TEXT("Set the theme's AccentColor to a web color");
        return false;
    }
    struct row_value accent = style_props_get(&style, id);
    struct builder sheet = {};
    put(&sheet, TEXT(":root{--exact-accent:"));
    if (accent.kind == ROW_VALUE_COLOR_VALUE) {
        struct roles *saved = BOUND;
        BOUND = &context->roles;
        context->theme_paired = paired(accent.color_value);
        gradient_color_css(&sheet, accent.color_value);
        BOUND = saved;
    } else {
        put(&sheet, accent.enum_);
    }
    put(&sheet, TEXT(";--exact-linktext:var(--exact-accent);"));
    put_format(&sheet, "--exact-accent-text:{};", WEB_ACCENT_TEXT);
    put(&sheet, TEXT("}html,body{accent-color:var(--exact-accent)}"));
    context->theme_css = built(&sheet);
    return true;
}

static void local_accent(struct builder *css, struct slice value) {
    if (slice_is(value, "unset")) {
        put(css, READ_ACCENT);
        return;
    }
    put_format(css, "accent-color:{};", value);
    if (slice_is(value, "auto"))
        put(css, TEXT("--exact-accent:initial;--exact-accent-text:initial;"));
    else if (!slice_contains(value, TEXT("--exact-accent"))) {
        put_format(css, "--exact-accent:{};", value);
        put_format(css, "--exact-accent-text:{};", WEB_ACCENT_TEXT);
    }
}

static bool shadows(struct web_page *page, struct builder *out, const struct box_shadows *box) {
    struct box_shadow_list values = box_shadows_shadows(box);
    if (!values.count)
        put(out, TEXT("none"));
    EACH (s, values) {
        if (!isfinite(s->offset.x) || !isfinite(s->offset.y) || !isfinite(s->blur) || !isfinite(s->spread))
            return false;
        if (s->color.kind != COLOR_VALUE_FIXED && s->color.kind != COLOR_VALUE_LIGHT_DARK
            && s->color.kind != COLOR_VALUE_WIDE)
            return false;
        if (s != values.at)
            put(out, TEXT(", "));
        if (s->inset)
            put(out, TEXT("inset "));
        put_format(out, "{}px {}px {}px {}px ", s->offset.x, s->offset.y, s->blur, s->spread);
        web_paint_color(page, out, s->color);
    }
    return true;
}

static void position(struct builder *out, struct gradient_length_x2 pair, bool circle) {
    for (unsigned i = 0; i < (circle ? 1u : 2u); i++) {
        struct gradient_length length = pair.at[i];
        if (length.kind == GRADIENT_LENGTH_PX)
            put_format(out, " {}px", length.px);
        else
            put_format(out, " {}%", length.percent);
    }
}

static void gradient(struct web_page *page, struct builder *out, const struct gradient *g) {
    if (g->repeating)
        put(out, TEXT("repeating-"));
    const struct gradient_kind *kind = &g->kind;
    switch (kind->kind) {
    case GRADIENT_KIND_LINEAR:
        if (kind->linear.kind == GRADIENT_DIRECTION_ANGLE)
            put_format(out, "linear-gradient({}deg", kind->linear.angle);
        else
            put_format(out, "linear-gradient(to {} {}",
                       kind->linear.corner.bottom ? TEXT("bottom") : TEXT("top"),
                       kind->linear.corner.right ? TEXT("right") : TEXT("left"));
        break;
    case GRADIENT_KIND_CONIC:
        put_format(out, "conic-gradient(from {}deg at", kind->conic.from);
        position(out, kind->conic.at, false);
        break;
    case GRADIENT_KIND_RADIAL: {
        static const struct slice extent[] = {
            [EXTENT_CLOSEST_SIDE] = TEXT(" closest-side"),
            [EXTENT_CLOSEST_CORNER] = TEXT(" closest-corner"),
            [EXTENT_FARTHEST_SIDE] = TEXT(" farthest-side"),
            [EXTENT_FARTHEST_CORNER] = TEXT(" farthest-corner"),
        };
        put(out, kind->radial.circle ? TEXT("radial-gradient(circle") : TEXT("radial-gradient(ellipse"));
        if (kind->radial.size.kind == RADIAL_SIZE_EXTENT)
            put(out, extent[kind->radial.size.extent]);
        else
            position(out, kind->radial.size.radii, kind->radial.circle);
        put(out, TEXT(" at"));
        position(out, kind->radial.at, false);
        break;
    }
    }
    if (g->interpolation.some) {
        static const struct slice method[] = {
            [HUE_METHOD_SHORTER] = TEXT(""),
            [HUE_METHOD_LONGER] = TEXT(" longer hue"),
            [HUE_METHOD_INCREASING] = TEXT(" increasing hue"),
            [HUE_METHOD_DECREASING] = TEXT(" decreasing hue"),
        };
        struct interpolation how = g->interpolation.value;
        put_format(out, " in {}{}", space_name(mix_space_own(how.space)), method[how.hue]);
    }
    EACH (stop, g->stops) {
        put(out, TEXT(", "));
        web_paint_color(page, out, stop->color);
        if (stop->unit == STOP_UNIT_PERCENT)
            put_format(out, " {}%", stop->at);
        else if (stop->unit == STOP_UNIT_PX)
            put_format(out, " {}px", stop->at);
    }
    put_byte(out, ')');
}

static bool filters(struct web_page *page, struct builder *out, const struct filter_list *list) {
    if (!list->value.count)
        put(out, TEXT("none"));
    EACH (f, list->value) {
        if (f != list->value.at)
            put_byte(out, ' ');
        switch (f->kind) {
        case FILTER_FN_URL:
            svg_url(out, f->url);
            break;
        case FILTER_FN_BLUR:
            put_format(out, "blur({}px)", (double)f->blur);
            break;
        case FILTER_FN_BRIGHTNESS:
            put_format(out, "brightness({})", (double)f->brightness);
            break;
        case FILTER_FN_CONTRAST:
            put_format(out, "contrast({})", (double)f->contrast);
            break;
        case FILTER_FN_GRAYSCALE:
            put_format(out, "grayscale({})", (double)f->grayscale);
            break;
        case FILTER_FN_HUE_ROTATE:
            put_format(out, "hue-rotate({}deg)", (double)f->hue_rotate);
            break;
        case FILTER_FN_INVERT:
            put_format(out, "invert({})", (double)f->invert);
            break;
        case FILTER_FN_OPACITY:
            put_format(out, "opacity({})", (double)f->opacity);
            break;
        case FILTER_FN_SATURATE:
            put_format(out, "saturate({})", (double)f->saturate);
            break;
        case FILTER_FN_SEPIA:
            put_format(out, "sepia({})", (double)f->sepia);
            break;
        case FILTER_FN_DROP_SHADOW:
            put_format(out, "drop-shadow({}px {}px {}px", (double)f->drop_shadow.x,
                       (double)f->drop_shadow.y, (double)f->drop_shadow.blur);
            if (f->drop_shadow.color.some) {
                put_byte(out, ' ');
                web_paint_color(page, out, f->drop_shadow.color.value);
            }
            put_byte(out, ')');
            break;
        }
    }
    return true;
}

static bool corners(struct builder *out, const struct corner_shape *shape) {
    const struct corner *values = shape->value.at;
    bool uniform = true;
    for (unsigned i = 1; i < 4; i++)
        uniform &= corner_equal(values[0], values[i]);
    for (unsigned i = 0; i < (uniform ? 1u : 4u); i++) {
        if (values[i].kind != CORNER_SUPERELLIPSE)
            return false;
        if (i)
            put_byte(out, ' ');
        struct slice name = {};
        EACH (keyword, CORNER_KEYWORDS) {
            if (corner_equal(values[i], keyword->second)) {
                name = keyword->first;
                break;
            }
        }
        if (name.length)
            put(out, name);
        else
            put_format(out, "superellipse({})", values[i].superellipse);
    }
    return true;
}

static bool origin(struct builder *out, struct dimension d) {
    if (d.kind == DIMENSION_PERCENT)
        put_format(out, "{}%", (double)d.percent);
    else if (d.kind == DIMENSION_POINTS)
        put_format(out, "{}px", (double)d.points);
    else
        return false;
    return true;
}

static void axis(struct builder *out, struct rotate_axis axis) {
    float x = axis.value.at[0], y = axis.value.at[1], z = axis.value.at[2];
    if (x == 1 && y == 0 && z == 0)
        put(out, TEXT("x "));
    else if (x == 0 && y == 1 && z == 0)
        put(out, TEXT("y "));
    else if (x != 0 || y != 0)
        put_format(out, "{} {} {} ", x, y, z);
}

static struct slice text_box_edge(struct slice value) {
    if (slice_is(value, "text"))
        return value;
    if (slice_in(value, "cap", "ex"))
        return format("{} text", value);
    if (slice_in(value, "cap-alphabetic", "ex-alphabetic", "text-alphabetic"))
        return slice_replace(value, TEXT("-"), TEXT(" "));
    return TEXT("auto");
}

static bool declaration(struct web_projection *context, const struct nodes_row *node,
                        const struct style_props *style, enum generated_style_id id, struct builder *out) {
    struct web_page *page = &context->page;
    switch (id) {
    case GENERATED_STYLE_ID_WRAP_FLOW:
    case GENERATED_STYLE_ID_ZOOM:
    case GENERATED_STYLE_ID_VERTICAL_ALIGN:
    case GENERATED_STYLE_ID_BASELINE_SHIFT:
    case GENERATED_STYLE_ID_ANIMATION_TRIGGER:
    case GENERATED_STYLE_ID_SHAPE_OUTSIDE:
        return false;
    default:
        break;
    }
    if (!style_mask_has(style->mask, id)) {
        if (id == GENERATED_STYLE_ID_MARGIN_TOP || id == GENERATED_STYLE_ID_MARGIN_RIGHT
            || id == GENERATED_STYLE_ID_MARGIN_BOTTOM || id == GENERATED_STYLE_ID_MARGIN_LEFT
            || id == GENERATED_STYLE_ID_MARGIN_INLINE_START || id == GENERATED_STYLE_ID_MARGIN_INLINE_END) {
            struct slice_option tag = sites_literal_text(context->plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
            if (slice_in(tag.value, "dl", "dd")) {
                put(out, TEXT("revert-layer"));
                return true;
            }
        }
        if (id == GENERATED_STYLE_ID_DISPLAY && web_preview_grid(context, node))
            put(out, TEXT("inline-grid"));
        else
            put(out, id == GENERATED_STYLE_ID_PRESS_HAPTIC ? TEXT("none") : TEXT("unset"));
        return true;
    }
    struct relative_unit_f32_pair_option rel = relative_get(&style->relative, id);
    if (rel.some)
        return relative(out, rel.value.first, rel.value.second);
    struct row_value row = style_props_get(style, id);
    switch (row.kind) {
    case ROW_VALUE_ENUM:
        if (id == GENERATED_STYLE_ID_DISPLAY && web_preview_grid(context, node)
            && slice_in(row.enum_, "block", "flex", "unset"))
            put(out, slice_is(row.enum_, "unset") ? TEXT("inline-grid") : TEXT("grid"));
        else
            put(out, id == GENERATED_STYLE_ID_TEXT_BOX_EDGE ? text_box_edge(row.enum_) : row.enum_);
        break;
    case ROW_VALUE_NUMBER: {
        double n = row.number;
        switch (id) {
        case GENERATED_STYLE_ID_FONT_FAMILY:
            return font_stack(out, context->plan, (uint32_t)n);
        case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
        case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
            return font_bits(out, id, (uint32_t)n);
        case GENERATED_STYLE_ID_LINE_CLAMP:
        case GENERATED_STYLE_ID_COLUMN_COUNT:
            if (!n)
                put(out, id == GENERATED_STYLE_ID_LINE_CLAMP ? TEXT("none") : TEXT("auto"));
            else
                number(out, n);
            break;
        case GENERATED_STYLE_ID_FONT_STRETCH:
            number(out, n);
            put_byte(out, '%');
            break;
        case GENERATED_STYLE_ID_ROTATE:
            axis(out, style_props_get(style, GENERATED_STYLE_ID_ROTATE_AXIS).rotate_axis);
            number(out, n);
            put(out, TEXT("deg"));
            break;
        case GENERATED_STYLE_ID_FIT:
            if (n == 100)
                put(out, TEXT("none"));
            else
                put_format(out, "shrink {}%", (float)n);
            break;
        case GENERATED_STYLE_ID_FLEX_GROW:
        case GENERATED_STYLE_ID_FILL_OPACITY:
        case GENERATED_STYLE_ID_STROKE_OPACITY:
        case GENERATED_STYLE_ID_STOP_OPACITY:
        case GENERATED_STYLE_ID_FLOOD_OPACITY:
        case GENERATED_STYLE_ID_FLEX_SHRINK:
        case GENERATED_STYLE_ID_FONT_WEIGHT:
        case GENERATED_STYLE_ID_OPACITY:
        case GENERATED_STYLE_ID_Z_INDEX:
        case GENERATED_STYLE_ID_ORDER:
        case GENERATED_STYLE_ID_ORPHANS:
        case GENERATED_STYLE_ID_WIDOWS:
            number(out, n);
            break;
        case GENERATED_STYLE_ID_STROKE_MITERLIMIT:
            number(out, fmax(n, 1));
            break;
        case GENERATED_STYLE_ID_PERSPECTIVE:
            if (!n)
                put(out, TEXT("none"));
            else
                put_format(out, "{}px", (float)n);
            break;
        case GENERATED_STYLE_ID_OUTLINE_WIDTH:
        case GENERATED_STYLE_ID_STROKE_WIDTH:
        case GENERATED_STYLE_ID_STROKE_DASHOFFSET:
        case GENERATED_STYLE_ID_SHAPE_MARGIN:
        case GENERATED_STYLE_ID_OUTLINE_OFFSET:
        case GENERATED_STYLE_ID_COLUMN_RULE_WIDTH:
        case GENERATED_STYLE_ID_BORDER_SPACING:
        case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
        case GENERATED_STYLE_ID_TEXT_INDENT:
        case GENERATED_STYLE_ID_FONT_SIZE:
        case GENERATED_STYLE_ID_LETTER_SPACING:
        case GENERATED_STYLE_ID_ROW_GAP:
        case GENERATED_STYLE_ID_COLUMN_GAP:
        case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
        case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
        case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
        case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
            number(out, n);
            put(out, TEXT("px"));
            break;
        default:
            return false;
        }
        break;
    }
    case ROW_VALUE_DIMENSION:
        if (web_svg_region(node, id) && node->node_type != GENERATED_NODE_TYPE_SVG_PATTERN
            && row.dimension.kind == DIMENSION_POINTS) {
            number(out, row.dimension.points);
            break;
        }
        if (context->depth == 0
            && (id == GENERATED_STYLE_ID_HEIGHT || id == GENERATED_STYLE_ID_MIN_HEIGHT
                || id == GENERATED_STYLE_ID_MAX_HEIGHT))
            page->root_height |= dimension_has_percent(&row.dimension);
        return dimension(out, id, row.dimension);
    case ROW_VALUE_COLOR_VALUE:
        web_paint_color(page, out, row.color_value);
        break;
    case ROW_VALUE_PAINT:
        svg_paint(page, out, row.paint);
        break;
    case ROW_VALUE_DASH_ARRAY:
        if (!row.dash_array->value.count)
            put(out, TEXT("none"));
        EACH (n, row.dash_array->value) {
            if (n != row.dash_array->value.at)
                put_byte(out, ' ');
            put_f64(out, *n);
        }
        break;
    case ROW_VALUE_PAINT_ORDER: {
        const struct slice words[] = {TEXT("fill"), TEXT("stroke"), TEXT("markers")};
        uint8_t *order = row.paint_order.value.at;
        if (order[0] == 0 && order[1] == 1 && order[2] == 2)
            put(out, TEXT("normal"));
        else
            put_format(out, "{} {} {}", words[order[0]], words[order[1]], words[order[2]]);
        break;
    }
    case ROW_VALUE_MARKER:
        if (row.marker->value.some)
            svg_url(out, row.marker->value.value);
        else
            put(out, TEXT("none"));
        break;
    case ROW_VALUE_VEC2:
        if (id == GENERATED_STYLE_ID_SCALE) {
            number(out, row.vec2.x);
            if (row.vec2.y != row.vec2.x) {
                put_byte(out, ' ');
                number(out, row.vec2.y);
            }
        } else if (id == GENERATED_STYLE_ID_TRANSLATE) {
            struct vec2 pct = style_props_get(style, GENERATED_STYLE_ID_TRANSLATE_PERCENT).vec2;
            number(out, pct.x ? pct.x : row.vec2.x);
            put(out, pct.x ? TEXT("% ") : TEXT("px "));
            number(out, pct.y ? pct.y : row.vec2.y);
            put(out, pct.y ? TEXT("%") : TEXT("px"));
        } else {
            return false;
        }
        break;
    case ROW_VALUE_FONT_VARIATIONS:
        put(out, font_variations_css(row.font_variations));
        break;
    case ROW_VALUE_FONT_FEATURES:
        put(out, font_features_css(row.font_features));
        break;
    case ROW_VALUE_ASPECT_RATIO:
        if (row.aspect_ratio.auto_)
            put(out, TEXT("auto"));
        if (row.aspect_ratio.ratio.some) {
            struct f32_x2 pair = row.aspect_ratio.ratio.value;
            if (row.aspect_ratio.auto_)
                put_byte(out, ' ');
            put_format(out, "{} / {}", pair.at[0], pair.at[1]);
        }
        break;
    case ROW_VALUE_BOX_SHADOW:
        return shadows(page, out, row.box_shadow);
    case ROW_VALUE_TRANSFORM:
        put(out, transform_list_css(row.transform));
        break;
    case ROW_VALUE_TRANSITIONS:
        return id == GENERATED_STYLE_ID_TRANSITION && web_transitions_css(context, out, row.transitions);
    case ROW_VALUE_ANIMATIONS:
    case ROW_VALUE_ANIMATION_TIMELINE:
    case ROW_VALUE_ANIMATION_RANGE:
    case ROW_VALUE_TIMELINE_SCOPE:
    case ROW_VALUE_TIMELINE_NAME:
    case ROW_VALUE_VIEW_TIMELINE_INSET:
        return web_animation_css(out, id, row);
    case ROW_VALUE_TRANSFORM_ORIGIN:
        TRY(origin(out, row.transform_origin->x));
        put_byte(out, ' ');
        return origin(out, row.transform_origin->y);
    case ROW_VALUE_CORNER_SHAPE:
        return corners(out, row.corner_shape);
    case ROW_VALUE_FILTER:
        return filters(page, out, row.filter);
    case ROW_VALUE_CLIP_PATH:
        return web_clip_css(out, &row.clip_path->value);
    case ROW_VALUE_SHAPE_OUTSIDE:
        return web_shape_css(out, &row.shape_outside->value, true);
    case ROW_VALUE_TEXT_SHADOW: {
        const struct glyph_shadow *s = text_shadow_shadow(row.text_shadow);
        if (!s)
            put(out, TEXT("none"));
        else {
            put_format(out, "{}px {}px {}px ", s->offset.x, s->offset.y, s->blur);
            if (s->color.some)
                web_paint_color(page, out, s->color.value);
            else
                put(out, TEXT("currentcolor"));
        }
        break;
    }
    case ROW_VALUE_BACKDROP_FILTER:
        if (!row.backdrop_filter->value.count)
            put(out, TEXT("none"));
        EACH (op, row.backdrop_filter->value) {
            if (op != row.backdrop_filter->value.at)
                put_byte(out, ' ');
            if (op->kind == BACKDROP_OP_BLUR)
                put_format(out, "blur({}px)", op->blur);
            else
                put_format(out, "saturate({})", op->saturate);
        }
        break;
    case ROW_VALUE_BACKGROUND_IMAGE:
    case ROW_VALUE_MASK_IMAGE: {
        const struct background_image *image =
            row.kind == ROW_VALUE_BACKGROUND_IMAGE ? row.background_image : row.mask_image;
        if (!image->value.count)
            put(out, TEXT("none"));
        EACH (layer, image->value) {
            if (layer != image->value.at)
                put(out, TEXT(", "));
            gradient(page, out, layer);
        }
        break;
    }
    case ROW_VALUE_LINE_HEIGHT:
        if (row.line_height.kind == LINE_HEIGHT_NORMAL)
            put(out, TEXT("normal"));
        else if (row.line_height.kind == LINE_HEIGHT_NUMBER)
            number(out, row.line_height.number);
        else {
            number(out, row.line_height.length);
            put(out, TEXT("px"));
        }
        break;
    case ROW_VALUE_TRACKS:
        put(out, grid_tracks_css(row.tracks));
        break;
    case ROW_VALUE_PLACEMENT:
#if EXACT_WASM
        put(out, row.placement->css);
#else
        put(out, grid_placement_css(&row.placement->start, &row.placement->end));
#endif
        break;
    default:
        return false;
    }
    return true;
}

struct css_entry {
    struct slice name, value;
};

// Contract's table gives both the property spelling and the order of the four longhands.
void web_style_names(struct web_projection *context) {
    EACH (row, STYLE_NAMES) {
        if (row->third.kind != ATTR_TARGET_STYLES || row->third.styles.count != 1
            || (!slice_starts(row->second, TEXT("css ")) && !slice_starts(row->first, TEXT("--"))))
            continue;
        struct slice *name = &context->css_names[row->third.styles.at[0]];
        if (!name->length)
            *name = row->first;
    }
    context->css_names[GENERATED_STYLE_ID_FONT_SMOOTHING] = TEXT("-webkit-font-smoothing");
    context->css_names[GENERATED_STYLE_ID_TINT_COLOR] = TEXT("color");
    context->css_names[GENERATED_STYLE_ID_PLACEHOLDER_COLOR] = TEXT("--exact-placeholder");
    context->css_names[GENERATED_STYLE_ID_PRESS_HAPTIC] = TEXT("--exact-press-haptic");
    context->css_names[GENERATED_STYLE_ID_ROTATE] = TEXT("rotate");
    context->css_names[GENERATED_STYLE_ID_TRANSLATE] = TEXT("translate");
    context->css_names[GENERATED_STYLE_ID_LINE_CLAMP] = TEXT("-webkit-line-clamp");
    context->css_names[GENERATED_STYLE_ID_TEXT_BOX_EDGE] = TEXT("text-box-edge");
    context->css_names[GENERATED_STYLE_ID_COLUMN_COUNT] = TEXT("column-count");
    context->css_names[GENERATED_STYLE_ID_TEXT_STROKE_WIDTH] = TEXT("-webkit-text-stroke-width");
    context->css_names[GENERATED_STYLE_ID_TEXT_STROKE_COLOR] = TEXT("-webkit-text-stroke-color");
    context->css_names[GENERATED_STYLE_ID_COLUMN_RULE_WIDTH] = TEXT("column-rule-width");
}

static void collapse(struct css_entry *entries, struct style_mask excluded) {
    EACH (row, STYLE_NAMES) {
        if (row->third.kind != ATTR_TARGET_STYLES || row->third.styles.count != 4
            || !slice_in(row->first, "padding", "margin", "border-radius"))
            continue;
        const enum generated_style_id *ids = row->third.styles.at;
        struct slice edges[4];
        bool complete = true, wide = false;
        for (size_t i = 0; i < 4; i++) {
            edges[i] = entries[ids[i]].value;
            complete &= edges[i].length && !style_mask_has(excluded, ids[i]);
            if (slice_is(row->first, "border-radius") && slice_contains(edges[i], TEXT("/")))
                complete = false;
            wide |= slice_in(edges[i], "initial", "inherit", "unset", "revert", "revert-layer");
        }
        if (!complete)
            continue;
        int n = !slice_equal(edges[3], edges[1])   ? 4
                : !slice_equal(edges[2], edges[0]) ? 3
                : !slice_equal(edges[1], edges[0]) ? 2
                                                   : 1;
        if (n > 1 && wide)
            continue;
        struct builder short_value = {};
        for (int i = 0; i < n; i++) {
            if (i)
                put_byte(&short_value, ' ');
            put(&short_value, edges[i]);
        }
        entries[ids[0]] = (struct css_entry){row->first, built(&short_value)};
        for (int i = 1; i < 4; i++)
            entries[ids[i]] = (struct css_entry){};
    }
    struct css_entry *row = &entries[GENERATED_STYLE_ID_ROW_GAP];
    struct css_entry *column = &entries[GENERATED_STYLE_ID_COLUMN_GAP];
    if (row->value.length && !style_mask_has(excluded, GENERATED_STYLE_ID_ROW_GAP)
        && !style_mask_has(excluded, GENERATED_STYLE_ID_COLUMN_GAP) && slice_equal(row->value, column->value)) {
        row->name = TEXT("gap");
        *column = (struct css_entry){};
    }
}

struct node_style {
    struct web_projection *context;
    const struct nodes_row *node;
    struct bindings_row_list bindings;
    struct builder *css;
    struct slice *error;
    struct slice root_tag;
    struct builder *live_css;
};

bool web_read_style_binding(const struct plan *plan, struct style_props *style, struct bindings_row binding,
                            const struct plan_value *value) {
    enum generated_style_id id;
    if (value->kind == PLAN_VALUE_OPTION) {
        if (!value->option) {
            style_mask_clear(&style->mask, binding.id);
            style_mask_clear(&style->written, binding.id);
            return true;
        }
        value = value->option;
    }
    // Resolve only the compiler's grouped sheet. A written style sharing its
    // string in the plan retains the author's choice.
    struct plan_value neutral;
    if (!binding.written && value->kind == PLAN_VALUE_STR
        && slice_starts(value->str, TEXT("-exact-grouped-"))) {
        struct sheet_metric_option metric = metrics_sheet(value->str);
        if (metric.some && slice_starts(metric.value.row->name, TEXT("grouped-"))) {
            struct metric_value resolved = sheet_metric_value(&metric.value, METRICS_COLUMN_NEUTRAL);
            if (resolved.kind == METRIC_VALUE_TEXT) {
                if (slice_is(resolved.text, "unset"))
                    return true;
                neutral = plan_value_str(resolved.text);
            } else if (resolved.kind == METRIC_VALUE_NUMBER) {
                neutral = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = resolved.number};
            } else {
                return false;
            }
            value = &neutral;
        }
    }
    if (style_unsets(binding.id, value)) {
        style_mask_clear(&style->mask, binding.id);
        style_mask_set(&style->written, binding.id);
        return true;
    }
    if (binding.id == GENERATED_STYLE_ID_ROTATE || binding.id == GENERATED_STYLE_ID_TRANSLATE) {
        struct bindings_row companion = binding;
        companion.id = binding.id == GENERATED_STYLE_ID_ROTATE ? GENERATED_STYLE_ID_ROTATE_AXIS
                                                                : GENERATED_STYLE_ID_TRANSLATE_PERCENT;
        TRY(style_set_binding_style(style, companion, value, plan, &id));
    }
    return style_set_binding_style(style, binding, value, plan, &id);
}

struct web_style_leaf {
    struct web_projection *context;
    const struct nodes_row *node;
    struct bindings_row binding;
    struct plan_value value;
    struct builder css;
};

static bool print_leaf(void *raw) {
    struct web_style_leaf *leaf = raw;
    struct style_props style = {};
    TRY(web_read_style_binding(leaf->context->plan, &style, leaf->binding, &leaf->value));
    return declaration(leaf->context, leaf->node, &style, leaf->binding.id, &leaf->css);
}

bool web_style_value(struct web_projection *context, const struct nodes_row *node, struct bindings_row binding,
                     struct plan_value value, uint32_t tuple, struct slice *css, struct slice *error) {
    struct web_style_leaf leaf = {context, node, binding, value, {}};
    if (!context->css_names[GENERATED_STYLE_ID_WIDTH].length)
        web_style_names(context);
    struct roles *saved = BOUND;
    BOUND = &context->roles;
    bool ok = context->plan->theme.count ? theme_batch_at_bool(context->plan, tuple, print_leaf, &leaf)
                                         : print_leaf(&leaf);
    BOUND = saved;
    if (!ok || !context->css_names[binding.id].length) {
        *error = format("Use the full web publisher for the {} style", generated_style_id_name(binding.id));
        return false;
    }
    *css = built(&leaf.css);
    return true;
}

bool web_keep_style(struct slice tag, const struct bindings_row *binding) {
    switch (binding->id) {
    case GENERATED_STYLE_ID_GLASS_TINT:
    case GENERATED_STYLE_ID_SAFE_AREA:
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT:
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN:
        return false;
    default:
        break;
    }
    if (binding->written)
        return true;
    if (slice_in(tag, "option", "optgroup", "datalist", "source"))
        return binding->id != GENERATED_STYLE_ID_DISPLAY;
    // The browser positions a modal dialog and scrolls it when it exceeds the viewport.
    if (slice_is(tag, "dialog"))
        return binding->id != GENERATED_STYLE_ID_POSITION_TYPE && binding->id != GENERATED_STYLE_ID_DISPLAY
               && binding->id != GENERATED_STYLE_ID_FLEX_DIRECTION;
    return !slice_is(tag, "hr");
}

static bool node_declarations(void *raw) {
    struct node_style *args = raw;
    struct web_projection *context = args->context;
    const struct nodes_row *node = args->node;
    struct slice *error = args->error;
    struct style_props style = {};
    struct web_ink ink = context->ink ? context->ink[node - context->plan->nodes.at] : (struct web_ink){};
    bool any = ink.reads;
    const struct bindings_row *color_binding = nullptr;
    struct plan_value color_value = {};
    struct style_mask excluded = {};
    struct slice_option tag = sites_literal_text(context->plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
    EACH (binding, args->bindings) {
        if (binding->kind != BINDING_KIND_STYLE)
            continue;
        if (!web_keep_style(tag.value, binding)) {
            // A native separator retains the browser's border. Its paired
            // default ink still selects the document's color scheme.
            if (slice_is(tag.value, "hr") && !context->page.paired_paint) {
                struct style_props defaults = {};
                struct plan_value value;
                TRY(web_evaluate(context, binding->expr, &value, error));
                if (web_read_style_binding(context->plan, &defaults, *binding, &value)) {
                    struct row_value row = style_props_get(&defaults, binding->id);
                    if (row.kind == ROW_VALUE_COLOR_VALUE)
                        context->page.paired_paint |= paired(row.color_value);
                }
            }
            continue;
        }
        uint32_t site = (uint32_t)(node - context->plan->nodes.at);
        web_closure_style(context, site, binding->id);
        // An independently updated edge must not be folded into a shorthand.
        if (web_pointer_style(context, site, binding->id, false)
            || !unsettled_is_literal(context->plan, plan_code(context->plan, binding->expr)))
            style_mask_set(&excluded, binding->id);
        if (web_pointer_style(context, site, binding->id, true))
            continue;
        if (binding->id == GENERATED_STYLE_ID_EXIT_ANIMATION || binding->id == GENERATED_STYLE_ID_LAYOUT_TRANSITION)
            continue;
        if (web_look_part(binding->id).some && !web_changing_hint(context->plan, binding))
            continue;
        if (binding->id == GENERATED_STYLE_ID_MODE) {
            if (!context->plan->axes.count) {
                *error = TEXT("Declare theme axes before using -exact-mode");
                return false;
            }
            continue;
        }
        struct plan_value value;
        // The implied link ink also reads href. An inactive row has no path parameter yet.
        if (!binding->written && binding->id == GENERATED_STYLE_ID_TEXT_COLOR
            && web_defer_binding(context, binding->expr))
            value = plan_value_str(TEXT("inherit"));
        else
            TRY(web_evaluate(context, binding->expr, &value, error));
        if (ink.slots && binding->id == GENERATED_STYLE_ID_TEXT_COLOR) {
            color_binding = binding;
            color_value = value;
        }
        if (!web_read_style_binding(context->plan, &style, *binding, &value)) {
            *error = format("Use the full web publisher for {} at node {}",
                            generated_style_id_name(binding->id), (size_t)(node - context->plan->nodes.at));
            return false;
        }
        any = true;
    }
    if (!any)
        return true;
    // A changing animation shorthand also resets both longhands.
    if (style_mask_has(excluded, GENERATED_STYLE_ID_ANIMATION)) {
        style_mask_set(&excluded, GENERATED_STYLE_ID_ANIMATION_TIMELINE);
        style_mask_set(&excluded, GENERATED_STYLE_ID_ANIMATION_RANGE);
    }
    if (!context->css_names[GENERATED_STYLE_ID_WIDTH].length)
        web_style_names(context);
    struct css_entry entries[GENERATED_STYLE_ID_COUNT] = {};
    struct style_mask mask = style_mask_union(style.mask, style.written);
    EACH (id, GENERATED_STYLE_ID_ALL) {
        if (!style_mask_has(mask, *id))
            continue;
        web_closure_style(context, (uint32_t)(node - context->plan->nodes.at), *id);
        if (*id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR && !style_mask_has(style.mask, *id))
            continue;
        switch (*id) {
        case GENERATED_STYLE_ID_MODE:
        case GENERATED_STYLE_ID_ROTATE_AXIS:
        case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
            continue;
        case GENERATED_STYLE_ID_TRANSLATE_Z:
            if (!style_props_get(&style, *id).number)
                continue;
            break;
        default:
            break;
        }
        struct builder value = {};
        struct slice name = context->css_names[*id];
        if (!name.length || !declaration(context, node, &style, *id, &value)) {
            *error = format("Use the full web publisher for the {} style", generated_style_id_name(*id));
            return false;
        }
        struct slice text = built(&value);
        if (web_svg_region(node, *id)) {
            web_attribute(&context->page.markup, name, text);
            continue;
        }
        if (*id == GENERATED_STYLE_ID_CONTENT_VISIBILITY && slice_in(text, "visible", "unset"))
            continue;
        if (*id == GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT) {
            if (slice_in(text, "auto", "unset"))
                continue;
            text = format("auto {}", text);
        }
        entries[*id] = (struct css_entry){name, web_editor_padding(context, node, *id, text)};
    }
    if (args->root_tag.length)
        web_ground(context, node, args->root_tag, &style, entries[GENERATED_STYLE_ID_BACKGROUND_COLOR].value,
                   entries[GENERATED_STYLE_ID_COLOR_SCHEME].value, entries[GENERATED_STYLE_ID_ACCENT_COLOR].value);
    collapse(entries, excluded);
    struct web_caption caption = web_button_caption(context, node);
    if (ink.pin)
        put_format(args->css, "--exact-mode-c:var(--exact-mode-c-{});", context->mode_at_depth.at[context->depth]);
    if (ink.reads && !entries[GENERATED_STYLE_ID_TEXT_COLOR].name.length)
        put(args->css, TEXT("color:var(--exact-mode-c,revert-layer);"));
    for (size_t i = 0; i < GENERATED_STYLE_ID_COUNT; i++) {
        if (!entries[i].name.length)
            continue;
        struct builder *css = args->live_css && style_mask_has(excluded, i) ? args->live_css : args->css;
        struct builder extra = {};
        struct slice text = web_caption_place(caption, i, entries[i].value, &extra);
        if (!text.length)
            continue;
        if (i == GENERATED_STYLE_ID_ACCENT_COLOR && context->theme_css.length) {
            local_accent(css, text);
            continue;
        }
        if (i == GENERATED_STYLE_ID_TINT_COLOR) {
            if (slice_equal_ignore_case(text, TEXT("currentcolor")) || slice_is(text, "unset"))
                text = TEXT("currentColor");
            else
                put_format(css, "color:{};", text);
            if (context->style_template && style_mask_has(style.mask, i))
                put_format(css, "--exact-original:none;--exact-template:{};--exact-mask-size:contain;", text);
            continue;
        }
        if (i == GENERATED_STYLE_ID_LINE_CLAMP && !slice_in(text, "none", "unset"))
            put(css, TEXT("display:-webkit-box;-webkit-box-orient:vertical;overflow:hidden;"));
        bool inherits = i == GENERATED_STYLE_ID_TEXT_COLOR && slice_in(text, "inherit", "unset", "currentColor", "currentcolor");
        if (i == GENERATED_STYLE_ID_TEXT_COLOR && ink.carries && !inherits) {
            if (color_binding)
                TRY(web_ink_slots(context, node, *color_binding, color_value, css, error));
            put_format(css, "--exact-mode-c:{};color:var(--exact-mode-c);", text);
        } else if (i == GENERATED_STYLE_ID_TEXT_COLOR && ink.reads && inherits)
            put(css, TEXT("color:var(--exact-mode-c,inherit);"));
        else
            put_format(css, "{}:{};", entries[i].name, text);
        if (i == GENERATED_STYLE_ID_TRANSITION) {
            uint32_t site = (uint32_t)(node - context->plan->nodes.at);
            if (web_height_varying(&context->page, site))
                TRY(web_height_choice(&context->page, site, text, false, css, error));
        }
        if (extra.length)
            put(css, built(&extra));
        if (i == GENERATED_STYLE_ID_POSITION_AREA && context->page.named_positions)
            put_format(css, "--exact-area:{};", text);
        if (i == GENERATED_STYLE_ID_COLOR_SCHEME && context->theme_css.length
            && !style_mask_has(style.written, GENERATED_STYLE_ID_ACCENT_COLOR))
            put(css, READ_ACCENT);
        if (i == GENERATED_STYLE_ID_USER_SELECT)
            put_format(css, "-webkit-user-select:{};", text);
        if (i == GENERATED_STYLE_ID_FONT_SMOOTHING)
            put_format(css, "-moz-osx-font-smoothing:{};",
                       slice_is(text, "antialiased") ? TEXT("grayscale") : text);
    }
    return true;
}

bool web_node_styles(struct web_projection *context, const struct nodes_row *node, struct slice tag, bool templated,
                     struct builder *css, struct builder *live_css, struct slice *error) {
    context->style_template = templated;
    struct bindings_row_list bindings = sites_node_bindings(context->plan, node);
    uint32_t tuple = 0;
    if (context->plan->axes.count)
        TRY(node_mode(context, bindings, &tuple, error));
    EACH (binding, bindings)
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_EXIT_ANIMATION)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_LAYOUT_TRANSITION))
            TRY(web_closing_node(context, node, binding, error));
    TRY(web_looks_node(context, node, bindings, error));
    struct node_style args = {context, node, bindings, css, error, {}, live_css};
    if (!context->depth && !context->page.has_root && !web_head_hidden(context)) {
        context->page.has_root = true;
        args.root_tag = tag;
    }
    struct roles *saved = BOUND;
    BOUND = &context->roles;
    bool ok = context->plan->theme.count
                  ? theme_batch_at_bool(context->plan, tuple, node_declarations, &args)
                  : node_declarations(&args);
    BOUND = saved;
    return ok;
}
