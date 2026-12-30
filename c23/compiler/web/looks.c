// web/src/state_paint.rs
#include "live-styles.h"
#include "../base/command.h"

bool web_changing_hint(const struct plan *plan, const struct bindings_row *binding) {
    return bindings_row_is_style(*binding, GENERATED_STYLE_ID_PLACEHOLDER_COLOR)
           && !unsettled_is_literal(plan, plan_code(plan, binding->expr));
}

struct generated_style_id_option web_look_part(uint16_t id) {
    switch (id) {
    case GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_BACKGROUND_COLOR};
    case GENERATED_STYLE_ID_PRESS_COLOR:
    case GENERATED_STYLE_ID_PLACEHOLDER_COLOR:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_TEXT_COLOR};
    case GENERATED_STYLE_ID_PRESS_CURSOR:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_CURSOR};
    case GENERATED_STYLE_ID_PRESS_SCALE:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_SCALE};
    case GENERATED_STYLE_ID_PRESS_OPACITY_TO:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_OPACITY};
    case GENERATED_STYLE_ID_HIT_SLOP_TOP:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_PADDING_TOP};
    case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_PADDING_RIGHT};
    case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_PADDING_BOTTOM};
    case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
        return (struct generated_style_id_option){true, GENERATED_STYLE_ID_PADDING_LEFT};
    default:
        return (struct generated_style_id_option){};
    }
}

static int gutter_side(uint16_t id) {
    EACH (side, SIDES_PADDING)
        if (*side == id)
            return (int)(side - SIDES_PADDING.at);
    return -1;
}

bool web_changing_press(const struct plan *plan, const struct bindings_row *binding) {
    struct generated_style_id_option part = web_look_part(binding->id);
    return binding->kind == BINDING_KIND_STYLE && binding->id != GENERATED_STYLE_ID_PLACEHOLDER_COLOR
           && part.some && gutter_side(part.value) < 0
           && !unsettled_is_literal(plan, plan_code(plan, binding->expr));
}

bool web_looks_prepare(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    EACH (look, plan->looks) {
        if (!look->bindings.len)
            continue;
        struct u32_option owner = plan_look_owner(plan, look);
        if (!owner.some || !looks_row_held(look)) {
            *error = TEXT("Use a hover, focus or press style on an enclosing control");
            return false;
        }
        u32_set_add(&context->look_sites, owner.value);
        u32_set_add(&context->look_sites, look->node);
    }
    return true;
}

struct control_rules {
    struct web_projection *context;
    const struct nodes_row *node;
    struct slice selector, previous;
    bool scale, opacity;
};

static bool constant(struct web_projection *context, struct bindings_row binding,
                     struct plan_value *value, struct slice *error) {
    const struct plan *plan = context->plan;
    if (binding.kind != BINDING_KIND_STYLE || !unsettled_is_literal(plan, plan_code(plan, binding.expr))) {
        *error = TEXT("Use a constant value for a control state");
        return false;
    }
    return web_evaluate(context, binding.expr, value, error);
}

static bool pressed_scale(struct control_rules *control, struct plan_value *value, struct slice *error) {
    if (value->kind != PLAN_VALUE_NUMBER)
        return true;
    EACH (base, sites_node_bindings(control->context->plan, control->node)) {
        if (!bindings_row_is_style(*base, GENERATED_STYLE_ID_SCALE))
            continue;
        struct plan_value own;
        TRY(constant(control->context, *base, &own, error));
        if (own.kind == PLAN_VALUE_NUMBER)
            value->number *= own.number;
        else {
            struct style_props style = {};
            enum generated_style_id id;
            if (!style_set_binding_style(&style, *base, &own, control->context->plan, &id)) {
                *error = TEXT("Use a fixed scale for a control with a pressed scale");
                return false;
            }
            struct vec2 size = style_props_get(&style, id).vec2;
            *value = plan_value_str(format("{} {}", (float)(size.x * value->number),
                                           (float)(size.y * value->number)));
        }
        break;
    }
    return true;
}

static void state_rule(struct control_rules *control, uint16_t id, uint8_t state, struct u32_option owner,
                       struct slice child, struct slice css) {
    struct web_projection *context = control->context;
    struct builder *sheet = &context->page.look_css;
    if (!state) {
        put_format(sheet, "{}::placeholder{{color:{};opacity:1}}", child, css);
        control->previous = (struct slice){};
        return;
    }
    if (state == 3) {
        control->scale |= id == GENERATED_STYLE_ID_SCALE;
        control->opacity |= id == GENERATED_STYLE_ID_OPACITY;
    }
    struct slice pseudo = state == 1 ? TEXT(":hover") : state == 2 ? TEXT(":focus-visible") : TEXT(":active");
    const struct nodes_row *target = owner.some ? &context->plan->nodes.at[owner.value] : control->node;
    if (target->surface.some) {
        if (state == 2) {
            pseudo = TEXT(":is(:focus-visible,:has(>canvas[data-exact-world]:focus-visible))");
            if (!owner.some && id == GENERATED_STYLE_ID_OUTLINE_STYLE && !slice_in(css, "none", "hidden")) {
                put_format(sheet, "{}>canvas[data-exact-world]:focus-visible{{outline:none}}", child);
                control->previous = (struct slice){};
            }
        } else if (state == 3 && id == GENERATED_STYLE_ID_CURSOR) {
            pseudo = TEXT(":has(>canvas[data-world-pressed])");
        }
    }
    struct slice holds = format(":not(:disabled,[aria-disabled=true]){}", pseudo);
    struct builder selector = {};
    if (owner.some) {
        struct slice parent = format("[data-exact-control=\"{}\"]", owner.value);
        put_format(&selector, ":where({}{}) {}", parent, holds, child);
        if (context->plan->component_slots.count)
            put_format(&selector, ":not(:where({}{} {}:not({}) *))", parent, holds, parent, holds);
    } else {
        put_format(&selector, "{}{}", child, holds);
    }
    if (slice_equal(built(&selector), control->previous)) {
        sheet->length -= state == 1 ? 2 : 1;
        put_byte(sheet, ';');
    } else {
        if (state == 1)
            put(sheet, TEXT("@media (any-hover:hover){"));
        control->previous = built(&selector);
        put(sheet, control->previous);
        put_byte(sheet, '{');
    }
    put_format(sheet, "{}:{}!important}}", context->css_names[id], css);
    if (state == 1)
        put_byte(sheet, '}');
}

// A choice selects a rule with an attribute on this instance. Removing it leaves the base
// declaration intact even when two instances of the same component have different values.
bool web_press_choice(struct web_projection *context, const struct nodes_row *node,
                      struct bindings_row binding, struct plan_value value, uint32_t tuple,
                      struct slice *key, struct slice *error) {
    if (value.kind == PLAN_VALUE_OPTION && !value.option) {
        *key = TEXT("");
        return true;
    }
    uint16_t id = binding.id;
    binding.id = web_look_part(id).value;
    struct slice css;
    TRY(web_style_value(context, node, binding, value, tuple, &css, error));
    if (slice_contains(slice_ascii_lower(css), TEXT("</style"))) {
        *error = TEXT("Unsafe control rule terminator");
        return false;
    }
    struct slice declaration = format("{}:{};", context->css_names[binding.id], css);
    struct u8_x32 digest = sha256(declaration);
    *key = base64_text((struct slice){(const char *)digest.at, sizeof digest.at}, BASE64_WEB_BARE);
    uint32_t site = (uint32_t)(node - context->plan->nodes.at);
    struct slice selector = format("[data-exact-control=\"{}\"][data-exact-press-{}=\"{}\"]", site, id, *key);
    if (slice_set_add(&context->page.press_rules, selector)) {
        struct control_rules control = {.context = context, .node = node};
        state_rule(&control, binding.id, 3, (struct u32_option){}, selector, css);
    }
    return true;
}

static bool paint_rule(struct control_rules *control, struct bindings_row binding, uint8_t state,
                       struct u32_option owner, struct slice *error) {
    struct web_projection *context = control->context;
    struct plan_value value;
    TRY(constant(context, binding, &value, error));
    if (!owner.some && state == 3 && binding.id == GENERATED_STYLE_ID_SCALE)
        TRY(pressed_scale(control, &value, error));
    struct slice_list rules = {};
    bool same = true;
    uint32_t count = context->plan->theme_slices.count ? context->tuples : 1;
    for (uint32_t i = 0; i < count; ++i) {
        struct slice css;
        TRY(web_style_value(context, control->node, binding, value, i, &css, error));
        if (slice_contains(slice_ascii_lower(css), TEXT("</style"))) {
            *error = TEXT("Unsafe control rule terminator");
            return false;
        }
        same &= !i || slice_equal(css, rules.at[0]);
        PUSH(&rules, css);
    }
    if (same) {
        state_rule(control, binding.id, state, owner, control->selector, rules.at[0]);
    } else {
        uint32_t site = (uint32_t)(control->node - context->plan->nodes.at);
        u32_set_add(&context->page.mode_controls, site);
        for (uint32_t i = 0; i < count; ++i) {
            struct slice target = format("{}:where([data-exact-control-mode=\"{}\"])", control->selector, i);
            state_rule(control, binding.id, state, owner, target, rules.at[i]);
        }
    }
    return true;
}

static int by_owner(const void *left, const void *right) {
    const struct looks_row *a = left, *b = right;
    int distance = (int)looks_row_up(b) - (int)looks_row_up(a);
    return distance ? distance : (int)looks_row_held(a) - (int)looks_row_held(b);
}

static bool spinner(const struct plan *plan, const struct nodes_row *node, const struct bindings_row *binding) {
    if (!bindings_row_is_style(*binding, GENERATED_STYLE_ID_APPEARANCE))
        return false;
    struct slice_option type = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE);
    struct slice_option appearance = native_tables_literal_string(plan, binding->expr);
    return type.some && slice_is(type.value, "number") && appearance.some
           && slice_in(appearance.value, "textfield", "none");
}

static bool hit_slop(struct control_rules *control, struct bindings_row_list bindings,
                     struct slice sides[4], struct slice *error) {
    bool button = control->node->node_type == GENERATED_NODE_TYPE_PRESSABLE;
    EACH (binding, bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF))
            button = false;
    for (size_t i = 0; i < 4; i++)
        if (!sides[i].length)
            sides[i] = TEXT("0px");
    if (!button || !slice_equal(sides[0], sides[2]) || !slice_equal(sides[1], sides[3])) {
        *error = TEXT("Use a button with symmetric hit slop");
        return false;
    }
    // Include the button border in the target without moving its children.
    struct builder *sheet = &control->context->page.look_css;
    put_format(sheet, ":where({}){{position:relative;isolation:isolate}}{}::before{{content:\"\";"
                      "position:absolute;z-index:-1;top:50%;left:50%;translate:-50% -50%;"
                      "width:100%;height:100%;box-sizing:content-box;border:inherit;"
                      "border-color:transparent;padding:{} {}}}",
               control->selector, control->selector, sides[0], sides[3]);
    return true;
}

static bool control_paint(struct web_projection *context, const struct nodes_row *node, uint32_t site,
                          struct bindings_row_list bindings, struct slice *error) {
    const struct plan *plan = context->plan;
    struct control_rules control = {.context = context, .node = node,
                                    .selector = format("[data-exact-control=\"{}\"]", site)};
    struct looks_row_list looks = {};
    EACH (look, plan->looks)
        if (look->node == site && look->bindings.len)
            PUSH(&looks, *look);
    // The nearest owner wins, then the child's own focus and press states.
    if (looks.count > 1)
        sort(looks.at, looks.count, sizeof *looks.at, by_owner);
    EACH (look, looks) {
        struct u32_option owner = {};
        if (looks_row_up(look))
            owner = plan_look_owner(plan, look);
        for (uint32_t i = 0; i < look->bindings.len; i++) {
            struct bindings_row binding = plan_binding(plan, look->bindings.start + i);
            TRY(paint_rule(&control, binding, looks_row_held(look), owner, error));
        }
    }
    struct slice sides[4] = {};
    bool gutter = false;
    EACH (binding, bindings) {
        if (binding->kind != BINDING_KIND_STYLE)
            continue;
        if (spinner(plan, node, binding)) {
            put_format(&context->page.look_css, "input{}[type=number]::-webkit-inner-spin-button"
                       "{{-webkit-appearance:none;margin:0}}input{}[type=number]::-webkit-outer-spin-button"
                       "{{-webkit-appearance:none;margin:0}}", control.selector, control.selector);
            control.previous = (struct slice){};
        }
        struct generated_style_id_option part = web_look_part(binding->id);
        if (!part.some)
            continue;
        // Each mounted field sets its own hint color. Removing it restores the user agent's.
        if (web_changing_hint(plan, binding)) {
            state_rule(&control, part.value, 0, (struct u32_option){}, control.selector,
                       TEXT("var(--exact-placeholder,revert)"));
            continue;
        }
        if (web_changing_press(plan, binding)) {
            control.scale |= part.value == GENERATED_STYLE_ID_SCALE;
            control.opacity |= part.value == GENERATED_STYLE_ID_OPACITY;
            continue;
        }
        struct bindings_row mapped = *binding;
        mapped.id = part.value;
        int side = gutter_side(mapped.id);
        if (side >= 0) {
            struct plan_value value;
            TRY(constant(context, mapped, &value, error));
            TRY(web_style_value(context, node, mapped, value, 0, &sides[side], error));
            for (uint32_t i = 1; i < context->tuples; i++) {
                struct slice other;
                TRY(web_style_value(context, node, mapped, value, i, &other, error));
                if (!slice_equal(sides[side], other)) {
                    *error = TEXT("Use the same button hit slop in every mode");
                    return false;
                }
            }
            gutter = true;
            continue;
        }
        uint8_t state = binding->id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR ? 0 : 3;
        TRY(paint_rule(&control, mapped, state, (struct u32_option){}, error));
    }
    if (control.scale || control.opacity) {
        struct builder *sheet = &context->page.look_css;
        put(sheet, TEXT("@media (prefers-reduced-motion:no-preference){"));
        put_format(sheet, ":where({}){{transition:", control.selector);
        if (control.scale)
            put(sheet, TEXT("scale .12s ease-out"));
        if (control.scale && control.opacity)
            put_byte(sheet, ',');
        if (control.opacity)
            put(sheet, TEXT("opacity .12s ease-out"));
        put(sheet, TEXT("}}"));
    }
    return !gutter || hit_slop(&control, bindings, sides, error);
}

bool web_looks_node(struct web_projection *context, const struct nodes_row *node,
                    struct bindings_row_list bindings, struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t site = (uint32_t)(node - plan->nodes.at);
    bool selected = u32_set_has(context->look_sites, site);
    EACH (binding, bindings)
        selected |= (binding->kind == BINDING_KIND_STYLE && web_look_part(binding->id).some)
                    || spinner(plan, node, binding);
    if (!selected)
        return true;
    if (!u32_slice_map_has(context->page.styled_looks, site)) {
        struct builder saved = TAKE(&context->page.look_css);
        TRY(control_paint(context, node, site, bindings, error));
        u32_slice_map_put(&context->page.styled_looks, site, built(&context->page.look_css));
        context->page.look_css = saved;
    }
    web_attribute(&context->page.markup, TEXT("data-exact-control"), format("{}", site));
    if (u32_set_has(context->page.mode_controls, site))
        web_attribute(&context->page.markup, TEXT("data-exact-control-mode"),
                      format("{}", context->mode_at_depth.at[context->depth]));
    EACH (binding, bindings) {
        if (!web_changing_press(plan, binding))
            continue;
        struct plan_value value;
        struct slice key;
        uint32_t tuple = plan->axes.count ? context->mode_at_depth.at[context->depth] : 0;
        TRY(web_evaluate(context, binding->expr, &value, error));
        TRY(web_press_choice(context, node, *binding, value, tuple, &key, error));
        if (key.length)
            web_attribute(&context->page.markup, format("data-exact-press-{}", binding->id), key);
    }
    return true;
}

// An element has a single control number. Only the rule order within a control
// matters, so equal groups can share one selector across the document.
void web_control_sheet(const struct web_page *page, struct builder *out) {
    struct slice_slice_list_map groups = {};
    EACH (entry, page->styled_looks) {
        if (!entry->value.length)
            continue;
        struct slice owner = format("[data-exact-control=\"{}\"]", entry->key);
        struct slice key = slice_replace(entry->value, owner, TEXT("&"));
        struct slice_list *group = slice_slice_list_map_entry(&groups, key, nullptr);
        if (!group->count)
            PUSH(group, entry->value);
        PUSH(group, owner);
    }
    EACH (group, groups) {
        struct slice_list rows = group->value;
        if (rows.count == 2) {
            put(out, rows.at[0]);
            continue;
        }
        struct builder owners = {};
        put(&owners, TEXT(":is("));
        for (uint32_t i = 1; i < rows.count; i++) {
            if (i > 1)
                put_byte(&owners, ',');
            put(&owners, rows.at[i]);
        }
        put_byte(&owners, ')');
        put(out, slice_replace(rows.at[0], rows.at[1], built(&owners)));
    }
}

bool web_control_mode(struct web_projection *context, uint32_t site, uint32_t node, uint32_t value,
                      struct builder *values, struct builder *updates, struct slice guard, bool *needed,
                      struct slice *error) {
    (void)error;
    if (!u32_set_has(context->page.mode_controls, site))
        return true;
    struct slice mode = context->mode_js.at[context->depth];
    if (!mode.length)
        return true;
    *needed = true;
    put_format(values, "const v{}=", value);
    if (guard.length) {
        put_format(values, "{}?{}:null;", guard, mode);
        put_format(updates, "if({})", guard);
    } else {
        put_format(values, "{};", mode);
    }
    put_format(updates, "n{}.setAttribute('data-exact-control-mode',v{});", node, value);
    return true;
}
