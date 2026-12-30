// web/src/paint_parts.rs, kernel/style/src/{shape,clip}.rs
#include "paint-parts.h"
#include "choices.h"
#include "emit-expr.h"
#include "route-scroll.h"
#include "live-styles.h"
#include "sdui.h"

static void part_css(struct web_page *page, struct slice rule) {
    if (!slice_contains(built(&page->look_css), rule))
        put(&page->look_css, rule);
}

static void color_rule(struct web_page *page, struct slice owner, struct slice property, struct slice css) {
    struct slice name;
    if (slice_strip_prefix(property, TEXT("::backdrop "), &name))
        part_css(page, format("dialog{}::backdrop{{{}:{}}}", owner, name, css));
    else if (slice_strip_prefix(property, TEXT("::selection "), &name)) {
        // A nested editor inherits each unmodified color from the nearest selection theme.
        struct slice var = format("--exact-selection-{}", name);
        part_css(page,
                 format("@media (forced-colors:none){{{}{{{}:{}}}:where({},{} *)::selection{{{}:var({})}}}}",
                        owner, var, css, owner, owner, name, var));
    } else
        part_css(page, format("@media (forced-colors:none){{{}{{scrollbar-color:{}}}}}", owner, css));
}

bool web_part_color(struct web_projection *context, uint32_t site, struct slice property, struct slice value,
                    struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    struct bindings_row binding = {.kind = BINDING_KIND_STYLE, .id = GENERATED_STYLE_ID_TEXT_COLOR};
    struct slice_list colors = {}, rules = {};
    TRY(part_colors_components(property, value, &colors, error));
    bool same = true;
    uint32_t count = plan->theme_slices.count ? context->tuples : 1;
    for (uint32_t i = 0; i < count; ++i) {
        struct builder css = {};
        if (!colors.count)
            put(&css, TEXT("auto"));
        EACH (color, colors) {
            struct slice leaf;
            TRY(web_style_value(context, node, binding, plan_value_str(*color), i, &leaf, error));
            if (css.length)
                put_byte(&css, ' ');
            put(&css, leaf);
        }
        same &= !i || slice_equal(built(&css), rules.at[0]);
        PUSH(&rules, built(&css));
    }
    u32_set_add(&context->look_sites, site);
    struct slice owner = format("[data-exact-control=\"{}\"]", site);
    if (same)
        color_rule(&context->page, owner, property, rules.at[0]);
    else {
        u32_set_add(&context->page.mode_controls, site);
        for (uint32_t i = 0; i < count; ++i) {
            struct slice target = format("{}:where([data-exact-control-mode=\"{}\"])", owner, i);
            color_rule(&context->page, target, property, rules.at[i]);
        }
    }
    return true;
}

bool web_part_rule(struct web_projection *context, const struct slice_slice_slice_triple *part,
                   struct slice value, struct slice *error) {
    struct slice name = part->first, key = part->second, property = part->third;
    struct web_page *page = &context->page;
    if (!dataset_part_value(property, value)) {
        *error = format("invalid {}", name);
        return false;
    }
    if (slice_in(property, "frame-sizing", "-exact-block-handles", "-exact-pan-start"))
        return true;
    struct slice attr = format("[data-{}=\"{}\"]", key, value);
    if (slice_in(property, "box-shadow", "transition")) {
        bool hover = slice_starts(name, TEXT(":hover"));
        struct slice pointer = hover ? TEXT(" and (any-hover:hover)") : TEXT("");
        struct slice motion =
            slice_is(property, "transition") ? TEXT("(prefers-reduced-motion:no-preference) and ") : TEXT("");
        struct slice state = hover                                 ? TEXT(":enabled:where(:hover)")
                             : slice_starts(name, TEXT(":active")) ? TEXT(":enabled:active")
                                                                   : TEXT("");
        EACH (pseudo, TEXTS(TEXT("::-webkit-slider-thumb"), TEXT("::-moz-range-thumb")))
            part_css(page, format("@media {}(forced-colors:none){}{{input{}{}{}{{{}:{}}}}}", motion, pointer,
                                  attr, state, *pseudo, property, value));
    } else if (slice_starts(name, TEXT("::slider-"))) {
        static const char base[] = {
#embed "../../../web/src/slider.css"
        };
        if (!slice_contains(built(&page->look_css), TEXT("input[type=range]:is([data-exact-slider-"))) {
            struct slice css = slice_trim((struct slice){base, sizeof base});
            if (!web_custom_properties(context->plan))
                css = slice_replace(css, TEXT("--exact-range-"), TEXT("--"));
            put(&page->look_css, css);
        }
        bool pixels = slice_in(property, "width", "height") && !slice_ends(value, TEXT("px"));
        part_css(page, format("input{}{{--{}:{}{}}}", attr, key, value, pixels ? TEXT("px") : TEXT("")));
    } else if (slice_starts(name, TEXT("::color-swatch "))) {
        struct slice input = format("input[type=color]{}", attr);
        part_css(page, format("{}::-webkit-color-swatch-wrapper{{padding:0}}", input));
        EACH (pseudo, TEXTS(TEXT("::-webkit-color-swatch"), TEXT("::-moz-color-swatch")))
            part_css(page, format("{}{}{{{}:{}{}}}", input, *pseudo, property, value,
                                  slice_ends(value, TEXT("px")) ? TEXT("") : TEXT("px")));
    } else
        part_css(page, format("dialog{}::backdrop{{{}:{}}}", attr, property, value));
    return true;
}

bool web_fills_slider(const struct web_page *page) {
    return slice_contains(built(&page->look_css), TEXT("input[data-exact-slider-fill="));
}

void web_slider_runtime(struct web_page *page) {
    if (!web_fills_slider(page))
        return;
    static const char source[] = {
#embed "../../../web/src/slider.js"
    };
    put_format(&page->markup, "<script>{}document.currentScript.remove();</script>",
               ((struct slice){source, sizeof source}));
}

static bool themed_color(const struct plan *plan, const struct bindings_row *binding, bool *varies) {
    struct plan_value_list choices = {};
    if (!web_finite_choices(plan, binding->expr, &choices))
        return false;
    bool found = false;
    EACH (choice, choices) {
        if (choice->kind != PLAN_VALUE_STR)
            continue;
        EACH (row, plan->theme) {
            if (!slice_equal(choice->str, plan_str(plan, row->name)))
                continue;
            found = true;
            *varies |= row->slices.len != 0;
        }
    }
    return found;
}

// CSS inherits an already resolved color. Pass the token through a custom property
// so that a descendant with another color scheme can resolve it in its own scheme.
void web_ink_prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!plan->theme.count)
        return;
    struct ink_source {
        bool checked, token, varies;
    };
    struct ink_source *sources = nullptr;
    EACH (node, plan->nodes) {
        bool scheme = false, pin = false, own = false, local = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            scheme |= bindings_row_is_style(*binding, GENERATED_STYLE_ID_COLOR_SCHEME);
            pin |= bindings_row_is_style(*binding, GENERATED_STYLE_ID_MODE);
            if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TEXT_COLOR)) {
                local = true;
                struct slice_option fixed = native_tables_literal_string(plan, binding->expr);
                own = binding->written && !(fixed.some && slice_in(fixed.value, "inherit", "unset", "currentColor"));
            }
        }
        if (!scheme && (!pin || own))
            continue;
        struct u32_list path = {};
        bool varies = false;
        uint32_t carried = 0;
        for (struct u32_option n = sites_enclosing_row(plan, node); n.some; n = sites_enclosing(plan, n.value)) {
            const struct bindings_row *ink = nullptr;
            EACH (binding, sites_node_bindings(plan, &plan->nodes.at[n.value]))
                if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TEXT_COLOR))
                    ink = binding;
            if (!ink)
                continue;
            PUSH(&path, n.value);
            if (!sources)
                sources = allocate(plan->nodes.count * sizeof *sources);
            struct ink_source *source = &sources[n.value];
            if (!source->checked) {
                source->token = themed_color(plan, ink, &source->varies);
                source->checked = true;
            }
            varies |= source->varies;
            if (source->token)
                carried = path.count;
        }
        bool modes = pin && varies && !own;
        if (!carried || (!scheme && !modes))
            continue;
        if (!context->ink)
            context->ink = allocate(plan->nodes.count * sizeof *context->ink);
        struct web_ink *reader = &context->ink[node - plan->nodes.at];
        reader->reads = true;
        reader->pin = modes;
        reader->layer = modes && !local;
        for (uint32_t i = 0; i < carried; i++) {
            struct web_ink *owner = &context->ink[path.at[i]];
            owner->carries = true;
            owner->slots |= modes;
        }
    }
}

bool web_ink_slots(struct web_projection *context, const struct nodes_row *node, struct bindings_row binding,
                   struct plan_value value, struct builder *css, struct slice *error) {
    for (uint32_t i = 0; i < context->tuples; i++) {
        struct slice text;
        TRY(web_style_value(context, node, binding, value, i, &text, error));
        put_format(css, "--exact-mode-c-{}:{};", i, text);
    }
    return true;
}

void web_ink_pin(struct web_projection *context, uint32_t site, uint32_t node, uint32_t value,
                 struct builder *values, struct builder *updates, struct slice guard, bool *needed) {
    struct slice mode = context->mode_js.at[context->depth];
    if (!mode.length)
        return;
    *needed = true;
    if (guard.length) {
        put_format(values, "const v{}={}?{}:null;", value, guard, mode);
        put_format(updates, "if({})", guard);
    } else
        put_format(values, "const v{}={};", value, mode);
    put_format(updates, "{{const el=n{};el.style.setProperty('--exact-mode-c','var(--exact-mode-c-'+v{}+')');",
               node, value);
    if (context->ink[site].layer) {
        struct slice rule = TEXT("@layer exact-host{[data-exact-ink=revert-layer]{color:var(--exact-mode-c,revert-layer)}}");
        if (!slice_contains(built(&context->page.look_css), rule))
            put(&context->page.look_css, rule);
        put(updates, TEXT("if(!el.hasAttribute('data-exact-ink')){el.style.removeProperty('color');"
                          "el.dataset.exactInk='revert-layer'}"));
    }
    put_byte(updates, '}');
}

static bool own_ink(const struct plan *plan, uint32_t site) {
    EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site]))
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TEXT_COLOR)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_GROUPED_ACTION))
            return true;
    for (struct u32_option n = sites_enclosing(plan, site); n.some; n = sites_enclosing(plan, n.value)) {
        struct slice_option list = sites_literal_text(plan, &plan->nodes.at[n.value], GENERATED_PROP_ID_LIST_STYLE);
        if (list.some && slice_in(list.value, "grouped", "inset-grouped"))
            return true;
    }
    return false;
}

void web_destructive_button(struct web_projection *context, uint32_t site, struct builder *out) {
    if (own_ink(context->plan, site)) {
        put(out, TEXT(" data-exact-own-ink"));
        return;
    }
    struct builder *css = &context->page.look_css;
    struct slice selector = TEXT("button[data-destructive=true]:enabled:not([data-exact-own-ink])");
    if (slice_contains(built(css), selector))
        return;
    struct u8_option red = roles_role(TEXT("-exact-system-red"));
    if (!red.some)
        UNREACHABLE("system red role");
    put(css, selector);
    put_byte(css, '{');
    if (context->page.scheme.length)
        put_format(css, "color-scheme:{};", context->page.scheme);
    put(css, TEXT("color:var(--exact-system-red,"));
    gradient_color_css(css, roles_role_pair(red.value, ROLES_COLUMN_NEUTRAL));
    put(css, TEXT(")!important}"));
}

static void length_css(struct builder *out, struct shape_length n) {
    bool px = n.kind == SHAPE_LENGTH_PX;
    put_f32(out, px ? n.px : n.percent);
    put(out, px ? TEXT("px") : TEXT("%"));
}

static void radius_css(struct builder *out, struct shape_radius n) {
    if (n.kind == SHAPE_RADIUS_LENGTH)
        length_css(out, n.length);
    else
        put(out, n.kind == SHAPE_RADIUS_CLOSEST ? TEXT("closest-side") : TEXT("farthest-side"));
}

static void point_css(struct builder *out, struct shape_length_x2 center) {
    put(out, TEXT(" at "));
    length_css(out, center.at[0]);
    put_byte(out, ' ');
    length_css(out, center.at[1]);
}

bool web_shape_css(struct builder *out, const struct basic_shape *shape, bool position) {
    switch (shape->kind) {
    case BASIC_SHAPE_NONE:
        put(out, TEXT("none"));
        return true;
    case BASIC_SHAPE_CIRCLE:
        put(out, TEXT("circle("));
        radius_css(out, shape->circle.radius);
        if (position)
            point_css(out, shape->circle.position);
        break;
    case BASIC_SHAPE_ELLIPSE:
        put(out, TEXT("ellipse("));
        radius_css(out, shape->ellipse.radii.at[0]);
        put_byte(out, ' ');
        radius_css(out, shape->ellipse.radii.at[1]);
        if (position)
            point_css(out, shape->ellipse.position);
        break;
    case BASIC_SHAPE_INSET:
        put(out, TEXT("inset("));
        for (uint32_t i = 0; i < 4; i++) {
            if (i)
                put_byte(out, ' ');
            length_css(out, shape->inset.edges.at[i]);
        }
        put(out, TEXT(" round "));
        length_css(out, shape->inset.radius);
        break;
    case BASIC_SHAPE_POLYGON:
        put(out, shape->polygon.evenodd ? TEXT("polygon(evenodd, ") : TEXT("polygon("));
        EACH (point, shape->polygon.points) {
            if (point != shape->polygon.points.at)
                put(out, TEXT(", "));
            length_css(out, point->first);
            put_byte(out, ' ');
            length_css(out, point->second);
        }
        break;
    }
    put_byte(out, ')');
    return true;
}

bool web_clip_css(struct builder *out, const struct clip *clip) {
    switch (clip->kind) {
    case CLIP_NONE:
        put(out, TEXT("none"));
        return true;
    case CLIP_URL:
        return false;
    case CLIP_SHAPE:
        return web_shape_css(out, &clip->shape->geometry, clip->shape->position_written);
    case CLIP_PATH:
        put(out, clip->path.rule == FILL_RULE_EVENODD ? TEXT("path(evenodd, \"") : TEXT("path(\""));
        EACH (command, clip->path.commands) {
            if (command != clip->path.commands.at)
                put_byte(out, ' ');
            put_byte(out, (char)command->first);
            EACH (value, command->second) {
                put_byte(out, ' ');
                put_f32(out, *value);
            }
        }
        put(out, TEXT("\")"));
        return true;
    }
    return false;
}

static struct slice paint(struct slice marked, struct slice tint, struct slice filter) {
    return format(":where({}){{background-color:{}}}{}{{--exact-tint:{}!important;backdrop-filter:{}!important}}",
                  marked, tint, marked, tint, filter);
}

static struct slice material_rule(struct slice name, struct material row, struct slice tag) {
    struct slice marked = format("[data-exact-material={}]", name);
    struct slice opaque = paint(marked, TEXT("Canvas"), TEXT("none"));
    struct builder css = {};
    if (slice_is(name, "progressive-blur")) {
        put_format(&css, ":where({}){{position:relative;isolation:isolate;--exact-blur:{}px}}"
                         "{}{{backdrop-filter:none!important}}{}::after",
                   marked, (double)row.blur, marked, marked);
        put(&css, TEXT("{content:\"\";position:absolute;inset:0;z-index:-2147483648;border-radius:inherit;"
                       "pointer-events:none;backdrop-filter:blur(var(--exact-blur));"
                       "mask-image:linear-gradient(#000,#0000 calc(100% - .5px))}"));
        opaque = format("{}{}::after{{display:none}}", opaque, marked);
        if (slice_is(tag, "dialog"))
            put_format(&css, "dialog:where({}){{position:revert}}", marked);
    } else {
        struct slice tint = format("light-dark(#{},#{})", hex_text(row.light.at, 4), hex_text(row.dark.at, 4));
        struct slice filter = format("blur({}px) saturate({}%)", (double)row.blur, (double)row.saturate);
        put(&css, paint(marked, tint, filter));
    }
    put_format(&css, "@media (prefers-reduced-transparency:reduce),(forced-colors:active){{{}}}", opaque);
    return built(&css);
}

static bool progressive(const struct plan *plan, uint32_t site) {
    EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site])) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_BACKGROUND_MATERIAL))
            continue;
        struct plan_value_list values = {};
        if (!web_finite_choices(plan, binding->expr, &values))
            return true;
        EACH (leaf, values)
            if (leaf->kind == PLAN_VALUE_STR && slice_is(leaf->str, "progressive-blur"))
                return true;
    }
    return false;
}

static bool material_value(struct web_projection *context, uint32_t site, struct slice tag,
                           enum generated_prop_id id, const struct plan_value *value, struct slice *rendered,
                           struct slice *error) {
    struct slice rule;
    if (id == GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS) {
        if (!progressive(context->plan, site)) {
            *error = TEXT("progressiveBlurRadius needs backgroundMaterial=\"progressive-blur\" on the same box");
            return false;
        }
        if (value->kind != PLAN_VALUE_NUMBER || !isfinite(value->number)) {
            *error = TEXT("progressiveBlurRadius needs a finite number");
            return false;
        }
        *rendered = format("{}", fmin(100, fmax(0, value->number)));
        rule = format("[data-exact-blur=\"{}\"]{{--exact-blur:{}px}}", *rendered, *rendered);
    } else {
        struct slice name = value->kind == PLAN_VALUE_STR ? value->str : (struct slice){};
        if (slice_is(name, "none")) {
            *rendered = (struct slice){};
            return true;
        }
        struct material_option material = generated_material(name);
        if (!material.some) {
            *error = TEXT("backgroundMaterial needs a material's name or none");
            return false;
        }
        if (slice_is(name, "progressive-blur")) {
            if (web_route_scroller(context->plan, site))
                tag = TEXT("scroll");
            if (slice_in(tag, "input", "textarea", "select", "progress", "img", "svg", "audio", "video",
                         "iframe", "canvas", "scroll")) {
                *error = format("a {} cannot show progressive-blur; put it on a box around it", tag);
                return false;
            }
        }
        *rendered = name;
        rule = material_rule(name, material.value, tag);
    }
    if (!slice_contains(built(&context->page.look_css), rule))
        put(&context->page.look_css, rule);
    return true;
}

bool web_material_attribute(struct web_projection *context, uint32_t site, struct slice tag,
                            enum generated_prop_id id, const struct plan_value *value,
                            struct builder *out, struct slice *error) {
    struct slice text;
    TRY(material_value(context, site, tag, id, value, &text, error));
    if (text.length)
        web_attribute(out, id == GENERATED_PROP_ID_BACKGROUND_MATERIAL ? TEXT("data-exact-material")
                                                                       : TEXT("data-exact-blur"), text);
    return true;
}

bool web_material_live(struct web_projection *context, uint32_t site, struct slice tag,
                       const struct bindings_row *binding, struct builder *out, struct slice *error) {
    struct plan_value_list values = {};
    if (!web_finite_choices(context->plan, binding->expr, &values)) {
        *error = format("Use literal choices for changing {}", generated_prop_id_name(binding->id));
        return false;
    }
    put(out, TEXT("(x=>{switch(x){"));
    EACH (value, values) {
        struct slice text;
        TRY(material_value(context, site, tag, binding->id, value, &text, error));
        put(out, TEXT("case "));
        TRY(web_emit_value(*value, out, error));
        put(out, TEXT(":return "));
        put(out, text.length ? json_print(json_text(text)) : TEXT("null"));
        put_byte(out, ';');
    }
    put(out, TEXT("default:throw RangeError('invalid material choice')}})("));
    TRY(web_emit_expr(context, binding->expr, out, error));
    put_byte(out, ')');
    return true;
}
