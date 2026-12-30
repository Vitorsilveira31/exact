// web/src/{census,active,resource}.rs
#include "closure.h"
#include "webmcp.h"
#include "publish.h"
#include "action-body.h"
#include "editor.h"
#include "modules.h"
#include "list-window.h"
#include "viewport-pointer.h"

enum { CLOSURE_MARKUP = 1, CLOSURE_SCRIPT = 2 };

struct web_closure {
    struct u64_set props, styles;
    struct u32_set slots, slot_inputs, view_inputs;
    uint8_t *bindings, *handlers, *resources;
    // A document can activate a different set of sites than the preceding route.
    struct u32_set sites, writers;
    bool script, view;
};

void web_closure_begin(struct web_projection *context) {
    if (!context->recording || !context->recording->report_closure)
        return;
    const struct plan *plan = context->plan;
    context->closure = BOX((struct web_closure){
        .bindings = allocate(plan->bindings.count),
        .handlers = allocate(plan->handlers.count),
        .resources = allocate(plan->resources.count),
    });
}

// web/src/events.rs::extended_events
static bool extended(enum event_kind event) {
    switch (event) {
    case EVENT_KIND_HOVER:
    case EVENT_KIND_DBLCLICK:
    case EVENT_KIND_SUBMIT:
    case EVENT_KIND_SELECT:
    case EVENT_KIND_SELECTIONCHANGE:
    case EVENT_KIND_COMPOSITIONSTART:
    case EVENT_KIND_COMPOSITIONEND:
    case EVENT_KIND_BEFOREINPUT:
    case EVENT_KIND_COPY:
    case EVENT_KIND_PASTE:
    case EVENT_KIND_DRAGENTER:
    case EVENT_KIND_DRAGLEAVE:
    case EVENT_KIND_FULLSCREENCHANGE:
    case EVENT_KIND_WHEEL:
    case EVENT_KIND_RESIZE:
    case EVENT_KIND_INTERSECT:
    case EVENT_KIND_POINTERDOWN:
    case EVENT_KIND_POINTERMOVE:
    case EVENT_KIND_POINTERUP:
    case EVENT_KIND_POINTERCANCEL:
        return true;
    default:
        return false;
    }
}

void web_closure_site(struct web_projection *context, uint32_t site) {
    struct web_closure *c = context->closure;
    if (!c)
        return;
    // A dormant arm contributes the view code but no initial DOM properties.
    c->view |= context->page.hidden != 0;
    if (!u32_set_add(&c->sites, site))
        return;
    const struct nodes_row *node = context->plan->nodes.at + site;
    c->view |= node->handlers.len > 1;
    for (uint32_t j = 0; j < node->handlers.len && !c->view; ++j)
        c->view |= extended(plan_handler(context->plan, node->handlers.start + j)->event);
}

void web_closure_prop(struct web_projection *context, uint32_t site, enum generated_prop_id id) {
    if (context->closure && !context->page.hidden)
        u64_set_add(&context->closure->props, ((uint64_t)site << 32) | id);
}

void web_closure_style(struct web_projection *context, uint32_t site, enum generated_style_id id) {
    if (context->closure && !context->page.hidden && id != GENERATED_STYLE_ID_MODE)
        u64_set_add(&context->closure->styles, ((uint64_t)site << 32) | id);
}

// Properties with a scalar assignment in web/src/bindings.rs::direct_prop.
static bool direct(const struct bindings_row *binding) {
    if (binding->kind != BINDING_KIND_PROP)
        return false;
    switch (binding->id) {
    case GENERATED_PROP_ID_TEXT:
    case GENERATED_PROP_ID_IMAGE_SOURCE:
    case GENERATED_PROP_ID_ACCESSIBILITY_INVALID:
    case GENERATED_PROP_ID_REFRESHING:
    case GENERATED_PROP_ID_ACCESSIBILITY_PRESSED:
    case GENERATED_PROP_ID_HEAD_TITLE:
    case GENERATED_PROP_ID_HEAD_DESCRIPTION:
    case GENERATED_PROP_ID_HEAD_ROBOTS:
    case GENERATED_PROP_ID_SRC:
    case GENERATED_PROP_ID_VALUE:
    case GENERATED_PROP_ID_ACCESSIBILITY_LABEL:
    case GENERATED_PROP_ID_TITLE:
    case GENERATED_PROP_ID_DISABLED:
    case GENERATED_PROP_ID_PLACEHOLDER:
    case GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED:
        return true;
    default:
        return false;
    }
}

void web_closure_writer(struct web_projection *context, const struct bindings_row *binding) {
    struct web_closure *c = context->closure;
    if (!c)
        return;
    c->view |= !direct(binding);
    u32_set_add(&c->writers, (uint32_t)(binding - context->plan->bindings.at));
}

static void reads(const struct plan *plan, struct plan_code code, struct u32_set *slots,
                  struct u32_list *pending) {
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!step->ok || step->value.op != OPCODE_LOAD_SLOT)
            continue;
        uint32_t id = (uint32_t)step->value.args.at[0];
        if ((!plan->router.some || id != plan->router.value) && u32_set_add(slots, id))
            PUSH(pending, id);
    }
}

// An initializer may read another slot even when it was settled before emission.
static void view_slots(struct web_closure *c, const struct plan *plan) {
    struct u32_list pending = {};
    EACH (frame, plan->component_def_frames)
        for (uint32_t j = 0; j < frame->slots.len; ++j)
            u32_set_add(&c->slots, frame->slots.start + j);
    EACH (mutation, plan->mutations)
        u32_set_add(&c->slots, mutation->slot);
    EACH (id, c->slots)
        if (!u32_set_has(c->slot_inputs, *id))
            PUSH(&pending, *id);
    EACH (site, c->sites) {
        if (!u32_set_add(&c->view_inputs, *site))
            continue;
        const struct nodes_row *node = plan->nodes.at + *site;
        for (uint32_t j = 0; j < node->bindings.len; ++j) {
            const struct bindings_row *binding = plan->bindings.at + node->bindings.start + j;
            if (binding->kind != BINDING_KIND_PROP || !web_inert_prop(binding->id))
                reads(plan, binding->expr, &c->slots, &pending);
        }
    }
    for (uint32_t i = 0; i < pending.count; ++i) {
        uint32_t id = pending.at[i];
        u32_set_add(&c->slot_inputs, id);
        reads(plan, plan_slot(plan, id)->init, &c->slots, &pending);
    }
}

void web_closure_script(struct web_projection *context) {
    struct web_closure *c = context->closure;
    if (!c)
        return;
    const struct plan *plan = context->plan;
    const struct web_actions *live = context->actions;
    c->script = true;
    // A complete view writes every row. Direct scalar assignments own only the
    // properties they change, leaving the rest to the opening document.
    c->view |= live->branch_count || live->rows || live->child_handlers || live->timers.active
               || live->resources.script.length || live->hydration.count || live->route_dynamic
               || live->router_writes || live->languages || live->gestures || context->window_mode
               || context->page.draws || context->page.media || context->worlds || context->drawings
               || web_tools_enabled(context) || plan->mutations.count || plan->component_defs.count
               || web_modules_enabled(context) || web_editor_enabled(plan) || context->page.decorations
               || web_list_windows(plan);
    EACH (id, live->slots)
        if (!plan->router.some || *id != plan->router.value)
            u32_set_add(&c->slots, *id);
    if (c->view)
        view_slots(c, plan);
    if (!web_pointer_only(context))
        for (uint32_t id = 0; id < plan->resources.count; ++id)
            if (!web_pointer_unused(context, id))
                c->resources[id] |= CLOSURE_SCRIPT;
}

void web_closure_page(struct web_projection *context) {
    struct web_closure *c = context->closure;
    if (!c)
        return;
    EACH (site, c->sites) {
        const struct nodes_row *node = &context->plan->nodes.at[*site];
        for (uint32_t j = 0; j < node->bindings.len; ++j) {
            uint32_t id = node->bindings.start + j;
            bool dynamic = c->script && (c->view || u32_set_has(c->writers, id));
            c->bindings[id] |= dynamic ? CLOSURE_SCRIPT : CLOSURE_MARKUP;
        }
        for (uint32_t j = 0; j < node->handlers.len; ++j)
            c->handlers[node->handlers.start + j] |= c->script ? CLOSURE_SCRIPT : CLOSURE_MARKUP;
    }
    c->sites.count = c->writers.count = 0;
    c->view = c->script = false;
}

void web_closure_finish(struct web_projection *context) {
    struct web_closure *c = context->closure;
    if (!c)
        return;
    const struct plan *plan = context->plan;
    struct json out = json_object();
    // Sites absent from every emitted page were settled by the build.
    const struct json classes[] = {
        json_texts(TEXTS(TEXT("build"))),
        json_texts(TEXTS(TEXT("markup"))),
        json_texts(TEXTS(TEXT("script"))),
        json_texts(TEXTS(TEXT("markup"), TEXT("script"))),
    };
    EACH (node, plan->nodes) {
        for (uint32_t j = 0; j < node->bindings.len; ++j) {
            uint32_t id = node->bindings.start + j;
            json_set(&out, format("binding {}", id), classes[c->bindings[id]]);
        }
        for (uint32_t j = 0; j < node->handlers.len; ++j) {
            uint32_t id = node->handlers.start + j;
            json_set(&out, format("handler {}", id), classes[c->handlers[id]]);
        }
    }
    EACH (key, c->props)
        json_set(&out, format("property {}:{}", *key >> 32, generated_prop_id_name((uint32_t)*key)),
                 classes[CLOSURE_MARKUP]);
    for (uint32_t i = 0; i < plan->resources.count; ++i)
        json_set(&out, format("resource {}", i), classes[c->resources[i]]);
    EACH (id, c->slots)
        json_set(&out, format("slot {}", *id), classes[CLOSURE_SCRIPT]);
    EACH (key, c->styles)
        json_set(&out, format("style {}:{}", *key >> 32, generated_style_id_name((uint32_t)*key)),
                 classes[CLOSURE_MARKUP]);
    context->recording->closure = out;
}
