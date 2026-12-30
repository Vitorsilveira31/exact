// web/src/height_drag.rs
#include "height-drag.h"
#include "action-body.h"
#include "choices.h"
#include "emit-expr.h"
#include "keyframes.h"

struct height_choice {
    struct transitions transitions;
    struct slice css, held, name;
};
LIST(height_choices, struct height_choice);
MAP(height_targets, uint32_t, struct height_choices, u32_order);

struct web_height_drags {
    struct height_targets targets;
    struct u32_u32_map handles;
};

static bool property_name(const struct web_projection *context, struct transition_property property,
                          struct slice *name) {
    switch (property.kind) {
    case TRANSITION_PROPERTY_ALL:
        *name = TEXT("all");
        return false;
    case TRANSITION_PROPERTY_BORDER_COLOR:
        *name = TEXT("border-color");
        return true;
    case TRANSITION_PROPERTY_FILTER:
        *name = TEXT("filter");
        return true;
    case TRANSITION_PROPERTY_TRANSFORM:
        *name = TEXT("transform");
        return true;
    case TRANSITION_PROPERTY_PROPERTY:
        break;
    }
    enum property_property id = property.property;
    *name = id == PROPERTY_PROPERTY_TINT_COLOR ? TEXT("color") : property_property_css_name(id);
    if (id == PROPERTY_PROPERTY_LAYOUT || id == PROPERTY_PROPERTY_SHADOW_COLOR)
        return false;
    if (id == PROPERTY_PROPERTY_TRANSLATE || id == PROPERTY_PROPERTY_TINT_COLOR)
        return true;
    EACH (style, GENERATED_STYLE_ID_ALL)
        if (name->length && slice_equal(context->css_names[*style], *name))
            return true;
    return false;
}

// Preserve every other property, in author order, while a contact owns the height.
static bool transition_css(const struct web_projection *context, const struct transitions *transitions,
                           struct builder *out, struct builder *held, struct slice *error) {
    if (!transitions->value.count)
        put(out, TEXT("none"));
    EACH (row, transitions->value) {
        struct slice property;
        if (!property_name(context, row->property, &property)) {
            if (error)
                *error = format("Height drag transition property {:?} needs a single projected animatable CSS "
                                "property. Use a property the web publisher prints, such as height.", property);
            return false;
        }
        double seconds;
        struct slice easing;
        if (!web_transition_timing(row, &seconds, &easing)) {
            if (error)
                *error = format("Height drag transition spring on {} exceeds 8192 CSS segments. "
                                "Use a slower spring.", property);
            return false;
        }
        if (row != transitions->value.at)
            put_byte(out, ',');
        put_format(out, "{} {}s {} {}s", property, seconds, easing, row->delay);
        if (held && !transition_property_covers(row->property, PROPERTY_PROPERTY_HEIGHT))
            put_format(held, "{} {}s {} {}s,", property, seconds, easing, row->delay);
    }
    if (held)
        put(held, TEXT("height 0s"));
    return true;
}

bool web_transitions_css(const struct web_projection *context, struct builder *out,
                         const struct transitions *transitions) {
    return transition_css(context, transitions, out, nullptr, nullptr);
}

static bool transition_choices(const struct web_projection *context, const struct bindings_row *binding,
                               struct height_choices *choices, struct slice *error) {
    const struct plan *plan = context->plan;
    struct slice_set words = {};
    if (!binding)
        slice_set_add(&words, TEXT("none"));
    else {
        struct plan_value_list values = {};
        struct plan_value_option fixed = code_binding_literal_value(plan, *binding);
        if (fixed.some)
            PUSH(&values, fixed.value);
        else if (!context->actions
                 || !web_authored_choices(plan, binding->expr, &context->actions->writable, &values)
                 || !values.count) {
            *error = TEXT("Height drag target transition needs a finite choice of CSS transitions. "
                          "Write a literal or select between authored transitions.");
            return false;
        }
        EACH (value, values) {
            if (value->kind != PLAN_VALUE_STR) {
                *error = TEXT("Height drag transition needs CSS text.");
                return false;
            }
            slice_set_add(&words, value->str);
        }
    }
    EACH (word, words) {
        struct transitions transitions;
        struct parse_error reason;
        if (!transitions_parse(*word, &transitions, &reason)) {
            *error = format("Height drag transition {:?} is invalid ({}). Write a valid CSS transition.",
                            *word, parse_error_text(&reason));
            return false;
        }
        bool seen = false;
        EACH (choice, *choices) {
            if (transitions_equal(&choice->transitions, &transitions)) {
                seen = true;
                break;
            }
        }
        if (seen)
            continue;
        struct builder css = {}, held = {};
        TRY(transition_css(context, &transitions, &css, &held, error));
        PUSH(choices, (struct height_choice){transitions, built(&css), built(&held), {}});
    }
    return true;
}

static bool target_choices(const struct web_projection *context, uint32_t site, struct height_choices *choices,
                           struct slice *error) {
    const struct plan *plan = context->plan;
    struct bindings_row_list bindings = sites_node_bindings(plan, &plan->nodes.at[site]);
    const struct bindings_row *height = nullptr, *transition = nullptr;
    EACH (binding, bindings) {
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_HEIGHT))
            height = binding;
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TRANSITION))
            transition = binding;
    }
    if (height && height->written) {
        struct u32_option slot = bytecode_direct(plan_code(plan, height->expr), OPCODE_LOAD_SLOT);
        if (slot.some && plan_type(plan, plan_slot(plan, slot.value)->ty)->kind == TYPE_KIND_NUMBER)
            return transition_choices(context, transition, choices, error);
    }
    *error = TEXT("Height drag target height must be an inline number bound to state. "
                  "Write height=sheetPx using numeric state on the target.");
    return false;
}

static struct u32_option parent(const struct plan *plan, const struct nodes_row *node) {
    struct u32_option at = node->parent, arm = node->arm;
    while (!at.some && arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        at = region->parent;
        arm = region->arm;
    }
    return at;
}

static bool handle_target(const struct plan *plan, const struct nodes_row *node,
                          uint32_t *out, struct slice *error) {
    struct slice_option id = sites_literal_text(plan, node, GENERATED_PROP_ID_HEIGHT_DRAG_FOR);
    if (!id.some) {
        *error = TEXT("heightDragFor must be a literal. Write the target's quoted id on the handle.");
        return false;
    }
    struct u32_option target = {};
    for (struct u32_option at = parent(plan, node); at.some; at = parent(plan, &plan->nodes.at[at.value])) {
        struct slice_option name = sites_literal_text(plan, &plan->nodes.at[at.value], GENERATED_PROP_ID_ID);
        if (!name.some || !slice_equal(name.value, id.value))
            continue;
        if (target.some) {
            target.some = false;
            break;
        }
        target = at;
    }
    if (!target.some) {
        *error = TEXT("heightDragFor must name a strict ancestor with a literal id. Move the handle "
                      "inside its target and write the same quoted id on both nodes.");
        return false;
    }
    *out = target.value;
    return true;
}

static void height_rules(struct web_page *page) {
    struct builder *css = &page->look_css;
    put(css, TEXT(":where([data-exact-height-target]){box-sizing:border-box}"
                  ":where([data-exact-height-handle]){touch-action:pan-x pinch-zoom}"
                  "[data-exact-hold-height]{transition:height 0s!important}"));
    uint32_t next = 0;
    EACH (target, page->height_drags->targets) {
        struct height_choices choices = target->value;
        struct slice held;
        if (choices.count == 1) {
            choices.at[0].name = format("{}", target->key);
            held = choices.at[0].held;
        } else {
            EACH (choice, choices)
                choice->name = format("d{}", next++);
            // Nested targets must not inherit their outer drawer's selection.
            put_format(css, ":where([data-exact-height-target=\"{}\"])"
                            "{{--exact-height-choice:none;--exact-height-hold:height 0s}}", target->key);
            held = TEXT("var(--exact-height-hold)");
        }
        if (!slice_is(held, "height 0s"))
            put_format(css, "[data-exact-height-target=\"{}\"][data-exact-hold-height]"
                            "{{transition:{}!important}}", target->key, held);
    }
}

bool web_height_prepare(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_height_drags *drags = nullptr;
    EACH (node, plan->nodes) {
        bool release = false, handle = false;
        for (uint32_t i = 0; i < node->handlers.len; ++i)
            release |= plan_handler(plan, node->handlers.start + i)->event == EVENT_KIND_HEIGHTRELEASE;
        for (uint32_t i = 0; i < node->bindings.len; ++i)
            handle |= bindings_row_is_prop(plan_binding(plan, node->bindings.start + i),
                                           GENERATED_PROP_ID_HEIGHT_DRAG_FOR);
        if (!handle) {
            if (!release || presentation_may_have_gesture(plan, node))
                continue;
            *error = TEXT("heightrelease needs heightDragFor on the same handle. "
                          "Add the target's quoted id.");
            return false;
        }
        if (!release) {
            *error = TEXT("heightDragFor needs heightrelease on the same handle. "
                          "Add an action that takes height and velocity.");
            return false;
        }
        uint32_t target;
        TRY(handle_target(plan, node, &target, error));
        if (context->snapshot) {
            *error = TEXT("heightrelease needs a live document. Publish the sheet on a live route.");
            return false;
        }
        if (!drags) {
            drags = NEW(struct web_height_drags);
            if (!context->css_names[GENERATED_STYLE_ID_WIDTH].length)
                web_style_names(context);
        }
        u32_u32_map_put(&drags->handles, (uint32_t)(node - plan->nodes.at), target);
        bool fresh;
        struct height_choices *choices = height_targets_entry(&drags->targets, target, &fresh);
        if (fresh)
            TRY(target_choices(context, target, choices, error));
    }
    context->page.height_drags = drags;
    if (drags)
        height_rules(&context->page);
    return true;
}

void web_height_attributes(struct web_page *page, uint32_t site) {
    const struct web_height_drags *drags = page->height_drags;
    if (!drags)
        return;
    if (height_targets_has(drags->targets, site))
        web_attribute(&page->markup, TEXT("data-exact-height-target"), format("{}", site));
    const uint32_t *target = u32_u32_map_get(drags->handles, site);
    if (target)
        web_attribute(&page->markup, TEXT("data-exact-height-for"), format("{}", *target));
}

bool web_height_varying(const struct web_page *page, uint32_t site) {
    if (!page->height_drags)
        return false;
    const struct height_choices *choices = height_targets_get(page->height_drags->targets, site);
    return choices && choices->count > 1;
}

bool web_height_choice(const struct web_page *page, uint32_t site, struct slice text, bool live,
                       struct builder *out, struct slice *error) {
    const struct height_choices *choices = height_targets_get(page->height_drags->targets, site);
    EACH (choice, *choices) {
        if (!slice_equal(choice->css, text))
            continue;
        if (live) {
            put_byte(out, '[');
            TRY(web_emit_value(plan_value_str(text), out, error));
            put_format(out, ",'{}',", choice->name);
            TRY(web_emit_value(plan_value_str(choice->held), out, error));
            put_byte(out, ']');
        } else
            put_format(out, "--exact-height-choice:{};--exact-height-hold:{};", choice->name, choice->held);
        return true;
    }
    *error = TEXT("Height drag transition must match one of the authored choices.");
    return false;
}

void web_height_script(struct web_page *page, struct builder *out) {
    const struct web_height_drags *drags = page->height_drags;
    if (!drags)
        return;
    struct builder configs = {};
    bool varying = false;
    EACH (target, drags->targets) {
        varying |= target->value.count > 1;
        EACH (choice, target->value) {
            const struct transition *height = transitions_matching(&choice->transitions, PROPERTY_PROPERTY_HEIGHT);
            if (!height || height->timing.kind != TIMING_FUNCTION_SPRING)
                continue;
            struct spring_config spring = height->timing.spring;
            if (configs.length)
                put_byte(&configs, ',');
            put_format(&configs, "{}:[{},{},{},{}]", choice->name, spring.stiffness, spring.damping,
                       spring.mass, height->delay);
        }
    }
    if (!configs.length)
        return;
    EACH (target, drags->targets)
        if (target->value.count > 1)
            put_format(&configs, ",{}:true", target->key);
    // Keep the host's rest threshold and ten-second cap aligned with motion/spring.c.
    put_format(out, "const heightSpringRate={},heightSpringLimit={},heightSpringRest=0.001,"
                    "heightSpringConfigs={{{}}};", SAMPLE_RATE, (uint32_t)(10 * SAMPLE_RATE), built(&configs));
    if (varying)
        put(out, TEXT("function heightSpringConfig(target){const config=heightSpringConfigs[target.dataset.exactHeightTarget];"
                      "return config===true?heightSpringConfigs[getComputedStyle(target).getPropertyValue('--exact-height-choice').trim()]:config}"));
    else
        put(out, TEXT("function heightSpringConfig(target){return heightSpringConfigs[target.dataset.exactHeightTarget]}"));
    static const char source[] = {
#embed "../../../web/src/height-drag-spring.js"
    };
    put(out, (struct slice){source, sizeof source});
}
