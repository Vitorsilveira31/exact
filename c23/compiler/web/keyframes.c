// web/src/keyframes.rs and kernel/style/src/timeline/range.rs
#include "keyframes.h"
#include "publish.h"
#include "choices.h"
#include "emit-expr.h"
#include "resources.h"
#include "route-requests.h"
#include "list-window.h"
#include "../base/css.h"

struct closing_style {
    struct slice css, held;
    double seconds;
    uint32_t effect;
};
LIST(closing_styles, struct closing_style);

struct closing_site {
    uint32_t site;
    struct closing_styles styles;
    struct slice_u32_map index;
    bool layout, closes, copy;
};
LIST(closing_sites, struct closing_site);

struct web_closing {
    struct closing_sites sites;
    struct slice_set names;
    struct slice_list timings, effects;
    bool dialog, popover, named, fields;
};

bool web_closes_dialogs(const struct web_projection *context) {
    return context->page.closing && context->page.closing->dialog;
}

// A computed shorthand with no finite set of values can name any rule.
static bool collect_names(const struct plan *plan, struct bindings_row binding, struct slice_set *used) {
    if (!bindings_row_is_style(binding, GENERATED_STYLE_ID_ANIMATION))
        return true;
    struct plan_value_list values = {};
    if (!web_finite_choices(plan, binding.expr, &values) || !values.count)
        return false;
    EACH (value, values) {
        struct animations list;
        struct parse_error error;
        if (value->kind != PLAN_VALUE_STR || !animations_parse(value->str, &list, &error))
            return false;
        EACH (a, list.value)
            slice_set_add(used, a->name);
    }
    return true;
}

static bool collect_rules(const struct plan *plan, struct slice_set *used) {
    EACH (node, plan->nodes)
        EACH (binding, sites_node_bindings(plan, node))
            TRY(collect_names(plan, *binding, used));
    EACH (look, plan->looks)
        for (uint32_t i = 0; i < look->bindings.len; i++)
            TRY(collect_names(plan, plan_binding(plan, look->bindings.start + i), used));
    return true;
}

static struct slice motion_root(const struct web_projection *context) {
    return context->recording && context->recording->embed ? TEXT("r") : TEXT("document.currentScript.parentElement");
}

bool web_keyframes(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    const struct web_closing *closing = context->page.closing;
    if (!plan->keyframes.count)
        return true;
    struct slice_set used = {};
    bool finite = collect_rules(plan, &used);
    struct builder rules = {};
    EACH (rule, plan->keyframes) {
        struct slice name = plan_str(plan, rule->name);
        if (finite && !slice_set_has(used, name) && !(closing && slice_set_has(closing->names, name)))
            continue;
        put(&rules, TEXT("@keyframes "));
        css_put_identifier(&rules, name);
        put_byte(&rules, '{');
        put(&rules, plan_str(plan, rule->css));
        put_byte(&rules, '}');
    }
    // The HTML tokenizer sees the style element before the CSS parser sees any strings.
    put(&context->page.look_css, slice_replace(built(&rules), TEXT("<"), TEXT("\\3c ")));
    if (closing && (closing->dialog || closing->popover)) {
        static const char source[] = {
#embed "../../../web/src/closing-exit.js"
        };
        struct slice script = {source, sizeof source};
        TRY(web_alternative(&script, TEXT("dialog"), closing->dialog, error));
        TRY(web_alternative(&script, TEXT("named"), closing->named, error));
        TRY(web_alternative(&script, TEXT("popover"), closing->popover, error));
        script = slice_replace(script, TEXT("/*root*/null"), motion_root(context));
        put_format(&context->page.markup, "<script>{}</script>", script);
    }
    return true;
}

static void animation_range_css(struct builder *out, const struct animation_range *range) {
    if (!range->value.some) {
        put(out, TEXT("normal"));
        return;
    }
    for (uint32_t i = 0; i < 2; i++) {
        if (i)
            put_byte(out, ' ');
        struct range_edge edge = range->value.value.at[i];
        if (edge.name.some) {
            EACH (name, RANGE_NAME_NAMES)
                if (name->second == edge.name.value) {
                    put(out, name->first);
                    put_byte(out, ' ');
                    break;
                }
        } else if (edge.offset.kind == RANGE_OFFSET_PERCENT && edge.offset.percent == (i ? 100 : 0)) {
            put(out, TEXT("normal"));
            continue;
        }
        range_offset_write(edge.offset, out);
    }
}

bool web_animation_css(struct builder *out, enum generated_style_id id, struct row_value row) {
    switch (row.kind) {
    case ROW_VALUE_ANIMATIONS:
        if (id != GENERATED_STYLE_ID_ANIMATION)
            return false;
        put(out, animations_css(row.animations));
        break;
    case ROW_VALUE_ANIMATION_TIMELINE:
        if (animation_timeline_clock(row.animation_timeline).some)
            return false;
        put(out, row.animation_timeline->value.some ? row.animation_timeline->value.value : TEXT("auto"));
        break;
    case ROW_VALUE_ANIMATION_RANGE:
        animation_range_css(out, row.animation_range);
        break;
    case ROW_VALUE_TIMELINE_NAME:
        put(out, row.timeline_name->value.some ? row.timeline_name->value.value : TEXT("none"));
        break;
    case ROW_VALUE_TIMELINE_SCOPE:
        if (row.timeline_scope->kind == TIMELINE_SCOPE_NAMES)
            put(out, row.timeline_scope->names);
        else
            put(out, row.timeline_scope->kind == TIMELINE_SCOPE_ALL ? TEXT("all") : TEXT("none"));
        break;
    case ROW_VALUE_VIEW_TIMELINE_INSET:
        put(out, view_timeline_inset_css(row.view_timeline_inset));
        break;
    default:
        return false;
    }
    return true;
}

// web/src/motion.rs. A dialog stays modal until its exit finishes. A popover
// leaves the top layer in the box measured before the browser hid it.
static const struct slice HELD = TEXT(
    "display:var(--exact-exit-display)!important;position:fixed!important;position-area:none!important;"
    "inset:auto!important;left:var(--exact-exit-left)!important;top:var(--exact-exit-top)!important;"
    "width:var(--exact-exit-width)!important;height:var(--exact-exit-height)!important;"
    "margin:0!important;box-sizing:border-box!important;");

static void closing_rules(struct builder *sheet, const struct closing_site *site, bool dialog, bool popover) {
    struct slice owner = format("[data-exact-control=\"{}\"]", site->site);
    put(sheet, TEXT("@media (prefers-reduced-motion:no-preference){"));
    if (dialog)
        put_format(sheet, "{}[data-exact-closing]{{animation:none!important}}", owner);
    EACH (entry, site->styles) {
        uint32_t id = (uint32_t)(entry - site->styles.at);
        struct slice selector = format("{}[data-exact-exit=\"{}\"][data-exact-closing=play]", owner, id);
        struct slice held = slice_replace(entry->held, TEXT("<"), TEXT("\\3c "));
        if (dialog) {
            put_format(sheet, "{}{{animation:{}!important}}", selector, held);
            put_format(sheet, "{}::backdrop{{animation:exact-dim {}s both!important}}", selector, entry->seconds);
        }
        if (popover)
            put_format(sheet, "{}:not({}:popover-open){{{}animation:{}!important;"
                              "transition:overlay {}s allow-discrete!important}}",
                       selector, dialog ? TEXT("[open],") : TEXT(""), HELD, held, entry->seconds);
    }
    put_byte(sheet, '}');
}

static uint32_t shared_index(struct slice_list *values, struct slice value) {
    EACH (previous, *values)
        if (slice_equal(*previous, value))
            return (uint32_t)(previous - values->at);
    PUSH(values, value);
    return values->count - 1;
}

// web/src/height_drag.rs. Bound the linear interpolation error at 400 CSS pixels.
bool web_transition_timing(const struct transition *row, double *seconds, struct slice *css) {
    if (row->timing.kind == TIMING_FUNCTION_EASING) {
        *seconds = row->duration;
        *css = parse_easing_css(&row->timing.easing);
        return true;
    }
    struct spring_config spring = row->timing.spring;
    *seconds = spring_config_settle_time(spring, 1, 0);
    double stiffness = spring.stiffness / spring.mass;
    double acceleration = stiffness + spring.damping / spring.mass * sqrt(stiffness);
    double count = fmax(1, ceil(*seconds * sqrt(acceleration / (8 * (0.49 / 400)))));
    if (count > 8192)
        return false;
    struct builder curve = {};
    put(&curve, TEXT("linear(0"));
    for (uint32_t i = 1; i <= (uint32_t)count; ++i) {
        double t = *seconds * i / count;
        double progress = 1 - spring_config_sample(spring, 1, 0, t).displacement;
        put_format(&curve, ",{:.6}", progress);
    }
    put(&curve, TEXT(" 100%,1 100%)"));
    *css = built(&curve);
    return true;
}

static bool layout_style(struct web_closing *closing, struct closing_site *site, struct slice text,
                         const struct transitions *transitions, struct slice *error) {
    const struct transition *row = transitions_matching(transitions, PROPERTY_PROPERTY_LAYOUT);
    if (!row)
        return true;
    struct slice easing;
    double seconds;
    if (!web_transition_timing(row, &seconds, &easing)) {
        *error = TEXT("Use a slower -exact-layout-transition spring with at most 8192 CSS segments");
        return false;
    }
    double duration = round(seconds * 1e6) / 1e3, delay = round(row->delay * 1e6) / 1e3;
    if (duration + delay > 0) {
        struct slice spring = row->timing.kind == TIMING_FUNCTION_SPRING ? TEXT(",1") : TEXT("");
        struct slice timing = format("[{},{},'{}'{}]", duration, delay, easing, spring);
        slice_u32_map_put(&site->index, text, shared_index(&closing->timings, timing));
    }
    return true;
}

bool web_layout_script(const struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_closing *closing = context->page.closing;
    if (!closing || !closing->timings.count)
        return true;
    static const char source[] = {
#embed "../../../web/src/layout-motion.js"
    };
    struct slice script = {source, sizeof source};
    TRY(web_alternative(&script, TEXT("windows"), web_list_windows(context->plan), error));
    const struct web_commands *commands = &context->page.commands;
    TRY(web_alternative(&script, TEXT("still"), commands->still || commands->motion_result, error));
    TRY(web_alternative(&script, TEXT("ends"), commands->motion_result, error));
    bool embed = context->recording && context->recording->embed;
    bool fragment = context->recording && context->recording->has_fragment;
    TRY(web_alternative(&script, TEXT("embed"), embed, error));
    TRY(web_alternative(&script, TEXT("page"), !embed && !fragment, error));
    struct slice timings = format("[{}]", slice_join(closing->timings, TEXT(",")));
    // A deferred activation runs after the browser has cleared currentScript.
    struct slice root = web_startup(context) && !embed ? TEXT("$sessionRoot") : motion_root(context);
    script = slice_replace(script, TEXT("/*root*/null"), root);
    put(out, slice_replace(script, TEXT("/*timings*/[]"), timings));
    return true;
}

bool web_leaves_copies(const struct web_projection *context) {
    return context->page.closing && context->page.closing->effects.count;
}

bool web_exit_runtime(const struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_closing *closing = context->page.closing;
    return !web_leaves_copies(context)
           || web_exit_script(context, closing->effects, closing->fields, out, error);
}

static bool closing_style(const struct plan *plan, struct web_closing *closing, struct closing_site *site,
                          struct bindings_row binding, struct plan_value value, struct slice *error) {
    if (value.kind == PLAN_VALUE_OPTION || style_unsets(binding.id, &value))
        return true;
    struct style_props style = {};
    enum generated_style_id id;
    if (value.kind != PLAN_VALUE_STR || !style_set_binding_style(&style, binding, &value, plan, &id)) {
        *error = site->layout ? TEXT("Use a valid -exact-layout-transition")
                              : TEXT("Use a finite, unpaused animation for -exact-exit-animation");
        return false;
    }
    if (site->layout)
        return layout_style(closing, site, value.str, style_props_get(&style, id).transitions, error);
    const struct animations *exit = style_props_get(&style, id).animations;
    if (!exit->value.count)
        return true;
    struct slice css = animations_css(exit);
    EACH (entry, site->styles)
        if (slice_equal(entry->css, css)) {
            slice_u32_map_put(&site->index, value.str, (uint32_t)(entry - site->styles.at));
            return true;
        }
    struct animations held = {};
    double seconds = 0;
    EACH (animation, exit->value) {
        bool found = false;
        EACH (rule, plan->keyframes)
            if (slice_equal(animation->name, plan_str(plan, rule->name))) {
                found = true;
                break;
            }
        if (!found) {
            *error = format("-exact-exit-animation names missing keyframes {}", animation->name);
            return false;
        }
        if (site->closes)
            slice_set_add(&closing->names, animation->name);
        seconds = fmax(seconds, animation_end_time(animation));
        struct animation copy = *animation;
        if (copy.fill == FILL_MODE_NONE)
            copy.fill = FILL_MODE_FORWARDS;
        else if (copy.fill == FILL_MODE_BACKWARDS)
            copy.fill = FILL_MODE_BOTH;
        PUSH(&held.value, copy);
    }
    uint32_t effect = 0;
    if (site->copy) {
        struct slice code;
        TRY(web_keyframe_effect(plan, exit, &code, error));
        effect = shared_index(&closing->effects, code);
    }
    slice_u32_map_put(&site->index, value.str, site->styles.count);
    PUSH(&site->styles, {css, animations_css(&held), seconds, effect});
    return true;
}

static const struct closing_site *find_closing(const struct web_closing *closing, uint32_t site, bool layout) {
    EACH (entry, closing->sites)
        if (entry->site == site && entry->layout == layout)
            return entry;
    return nullptr;
}

static bool prepare_closing(struct web_projection *context, const struct nodes_row *node,
                            struct bindings_row binding, struct closing_site *site, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_closing *closing = context->page.closing;
    struct plan_value_list choices = {};
    if (!web_finite_choices(plan, binding.expr, &choices) || !choices.count) {
        *error = format("Use a finite set of choices for {}", generated_style_id_name(binding.id));
        return false;
    }
    struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
    bool dialog = tag.some && slice_is(tag.value, "dialog");
    bool popover = false, named = false;
    EACH (prop, sites_node_bindings(plan, node)) {
        popover |= bindings_row_is_prop(*prop, GENERATED_PROP_ID_POPOVER);
        named |= bindings_row_is_prop(*prop, GENERATED_PROP_ID_POSITION_ANCHOR);
    }
    if (site->layout && (dialog || popover))
        return true;
    site->closes = dialog || popover;
    site->copy = !site->layout && node->arm.some && context->actions;
    if (site->copy && !web_exit_copyable(context, site->site, &closing->fields, error)) {
        if (!site->closes)
            return false;
        *error = (struct slice){};
        site->copy = false;
    }
    EACH (choice, choices)
        TRY(closing_style(plan, closing, site, binding, *choice, error));
    if (!site->styles.count || !site->closes)
        return true;
    u32_set_add(&context->look_sites, site->site);
    closing_rules(&context->page.look_css, site, dialog, popover);
    if (dialog && !closing->dialog)
        put(&context->page.look_css, TEXT("@keyframes exact-dim{to{opacity:0}}"));
    closing->dialog |= dialog;
    closing->popover |= popover;
    closing->named |= named;
    return true;
}

bool web_closing_node(struct web_projection *context, const struct nodes_row *node,
                      const struct bindings_row *binding, struct slice *error) {
    uint32_t site = (uint32_t)(node - context->plan->nodes.at);
    if (!context->page.closing)
        context->page.closing = allocate(sizeof(struct web_closing));
    struct web_closing *closing = context->page.closing;
    bool layout = binding->id == GENERATED_STYLE_ID_LAYOUT_TRANSITION;
    const struct closing_site *entry = find_closing(closing, site, layout);
    if (!entry) {
        struct closing_site next = {.site = site, .layout = layout};
        TRY(prepare_closing(context, node, *binding, &next, error));
        PUSH(&closing->sites, next);
        entry = &closing->sites.at[closing->sites.count - 1];
    }
    if (!entry->index.count)
        return true;
    struct plan_value value;
    TRY(web_evaluate(context, binding->expr, &value, error));
    if (value.kind == PLAN_VALUE_OPTION && value.option)
        value = *value.option;
    const uint32_t *id = value.kind == PLAN_VALUE_STR ? slice_u32_map_get(entry->index, value.str) : nullptr;
    if (entry->layout || entry->closes)
        web_attribute(&context->page.markup, layout ? TEXT("data-exact-move") : TEXT("data-exact-exit"),
                      id ? format("{}", *id) : TEXT(""));
    if (entry->copy && id)
        web_attribute(&context->page.markup, TEXT("data-exact-leave"), format("{}", entry->styles.at[*id].effect));
    return true;
}

bool web_closing_writer(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                        uint32_t node, uint32_t value, struct builder *values, struct builder *updates,
                        struct slice *error) {
    bool layout = binding->id == GENERATED_STYLE_ID_LAYOUT_TRANSITION;
    const struct closing_site *entry = find_closing(context->page.closing, site, layout);
    if (!entry || !entry->index.count) {
        put(values, TEXT("''"));
        return true;
    }
    put(values, TEXT("(x=>{switch(x){"));
    EACH (choice, entry->index) {
        put(values, TEXT("case "));
        TRY(web_emit_value(plan_value_str(choice->key), values, error));
        put_format(values, ":return '{}';", choice->value);
    }
    put(values, TEXT("default:return ''}})("));
    TRY(web_emit_expr(context, binding->expr, values, error));
    put_byte(values, ')');
    if (entry->layout || entry->closes)
        put_format(updates, "n{}.dataset.{}=v{};", node, layout ? TEXT("exactMove") : TEXT("exactExit"), value);
    if (entry->copy) {
        put_format(updates, "if(v{}==='')delete n{}.dataset.exactLeave;else n{}.dataset.exactLeave=[",
                   value, node, node);
        EACH (style, entry->styles)
            put_format(updates, "{},", style->effect);
        put_format(updates, "][v{}];", value);
    }
    return true;
}
