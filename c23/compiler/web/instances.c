// web/src/component_factories.rs
#include "instances.h"
#include "action-body.h"
#include "emit-expr.h"
#include "routes.h"

// web/src/list_maximum.rs. Initializers keep the original value and inspect
// only paths leading to a bounded list. Share the checks across all mounts.
struct web_initial_checks {
    struct u32_set seen, bounded;
};

static bool initializer_type(const struct plan *plan, uint32_t ty, struct web_initial_checks *checks,
                             struct builder *script, size_t depth, struct slice *error) {
    if (!u32_set_add(&checks->seen, ty))
        return true;
    if (depth > MAX_SITE_DEPTH) {
        *error = TEXT("State exceeds the plan nesting limit");
        return false;
    }
    const struct types_row *type = plan_type(plan, ty);
    struct builder body = {};
    if (type->kind == TYPE_KIND_LIST || type->kind == TYPE_KIND_OPTION) {
        if (!type->elem.some) {
            *error = TEXT("State needs a typed collection");
            return false;
        }
        uint32_t elem = type->elem.value;
        TRY(initializer_type(plan, elem, checks, script, depth + 1, error));
        struct u32_option limit = plan_list_maximum(plan, ty);
        if (limit.some) {
            put(&body, TEXT("if(!Array.isArray(v))throw Error('expected list');"));
            put_format(&body, "if(v.length>{})throw Error(p+': list length '+v.length+"
                              "' exceeds the declared maximum {}');", limit.value, limit.value);
        }
        if (u32_set_has(checks->bounded, elem)) {
            if (type->kind == TYPE_KIND_OPTION)
                put_format(&body, "if(v!=null)$init{}(v,p);", elem);
            else
                put_format(&body, "for(const item of v)$init{}(item,p+'[]');", elem);
        }
    } else if (type->kind == TYPE_KIND_RECORD) {
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            TRY(initializer_type(plan, field->ty, checks, script, depth + 1, error));
            if (!u32_set_has(checks->bounded, field->ty))
                continue;
            put_format(&body, "$init{}(v[{}],p+'.'+", field->ty, i);
            TRY(web_emit_value(plan_value_str(plan_str(plan, field->name)), &body, error));
            put(&body, TEXT(");"));
        }
    }
    if (body.length) {
        u32_set_add(&checks->bounded, ty);
        put_format(script, "function $init{}(v,p){{{}return v}}", ty, built(&body));
    }
    return true;
}

static bool state_initializer(struct web_projection *page, struct web_timers *timers, uint32_t id,
                              struct builder *out, struct slice *error) {
    const struct plan *plan = page->plan;
    const struct slots_row *slot = plan_slot(plan, id);
    if (!slot->init.len) {
        *error = format("Missing initializer for state `{}`", plan_str(plan, slot->name));
        return false;
    }
    if (!plan->list_maxima.count)
        return web_emit_expr(page, slot->init, out, error);
    struct web_timers *root = timers->root ? timers->root : timers;
    if (!root->initial_checks)
        root->initial_checks = NEW(struct web_initial_checks);
    TRY(initializer_type(plan, slot->ty, root->initial_checks, &root->script, 0, error));
    if (!u32_set_has(root->initial_checks->bounded, slot->ty))
        return web_emit_expr(page, slot->init, out, error);
    put_format(out, "$init{}(", slot->ty);
    TRY(web_emit_expr(page, slot->init, out, error));
    put_byte(out, ',');
    TRY(web_emit_value(plan_value_str(plan_str(plan, slot->name)), out, error));
    put_byte(out, ')');
    return true;
}

// Late state can read any early root, including a later slot that depends on
// persisted state. Collect dependencies in reverse boot order, then hydrate
// the roots before mounting the components that use their values.
bool web_root_initializers(struct web_projection *page, struct builder *out, struct slice *error) {
    const struct plan *plan = page->plan;
    struct web_actions *live = page->actions;
    struct u32_list order = {};
    for (int late = 1; late >= 0; --late) {
        for (uint32_t i = plan->slots.count; i-- > 0;) {
            const struct slots_row *slot = plan_slot(plan, i);
            if (slot->owner.some || slot->late != late || (!late && !u32_set_has(live->hydration, i))
                || !u32_set_has(live->slots, i))
                continue;
            web_action_depends(page, slot->init, true);
            PUSH(&order, i);
        }
    }
    if (!order.count)
        return true;
    put(out, TEXT("(s=>{"));
    while (order.count) {
        uint32_t id = order.at[--order.count];
        const struct slots_row *slot = plan_slot(plan, id);
        put_format(out, "s[{}]=", id);
        if (slot->persist)
            put_format(out, "$persistence.persistHydrate({},", id);
        TRY(state_initializer(page, &live->timers, id, out, error));
        if (slot->persist)
            put_byte(out, ')');
        put_byte(out, ';');
    }
    put(out, TEXT("})(state);"));
    return true;
}

// A request has the visit as its first parameter. Give its expressions the
// same two lexical frames as the page inside the route's keyed list.
static bool visit_context(struct web_projection *page, uint32_t slot, struct slice item,
                          struct web_visit_context *visit, struct slice *error) {
    const struct plan *plan = page->plan;
    struct u32_option owner = plan_slot(plan, slot)->owner;
    if (owner.some) {
        uint32_t region = plan_arm(plan, owner.value)->region;
        struct u32_option parent = plan_region(plan, region)->arm;
        if (parent.some) {
            uint32_t list = plan_arm(plan, parent.value)->region;
            if (plan_region(plan, list)->kind == REGION_KIND_EACH) {
                visit->row = (struct web_scope){.region = {true, list}, .item_js = item, .visit_js = item};
                visit->arm = (struct web_scope){.caller = &visit->row, .region = {true, region},
                                                .mounted_arm = owner.value, .visit_js = item};
                page->scope = &visit->arm;
                return true;
            }
        }
    }
    *error = format("Missing the route visit for request state {}", slot);
    return false;
}

bool web_visit_request(struct web_projection *page, uint32_t id, struct web_visit_context *visit,
                       struct slice *error) {
    EACH (input, page->plan->visit_inputs)
        if (input->resource == id)
            return visit_context(page, input->slot, TEXT("p[0]"), visit, error);
    return true;
}

// A route can request data before its outlet opens. Its initializer applies
// until the visit mounts and again after the visit's last frame retires.
bool web_visit_inputs(struct web_projection *page, struct web_timers *timers, struct slice *error) {
    struct u32_list order = {};
    struct slice scope = {};
    if (web_visits_allowed(page->plan))
        TRY(web_kept_slots(page->plan, &order, &scope, error));
    EACH (slot, order)
        u32_set_add(&page->page.kept, *slot);
    bool requests = page->plan->visit_inputs.count != 0;
    if (!requests && !page->page.kept.count)
        return true;
    struct u32_set seen = {};
    put(&timers->script, TEXT("let $visitValues=new Map,$visitDraft;"
                              "function visitSeed(k,init){return $visitValues.has(k)?$visitValues.get(k):init()}"));
    struct builder initial = {};
    EACH (input, page->plan->visit_inputs) {
        if (!u32_set_add(&seen, input->slot))
            continue;
        struct web_visit_context visit = {};
        const struct web_scope *saved = page->scope;
        TRY(visit_context(page, input->slot, TEXT("visit"), &visit, error));
        struct plan_code init = plan_slot(page->plan, input->slot)->init;
        timers->depends(page, init, true);
        put_format(&initial, "{}:(s,visit)=>", input->slot);
        bool ok = state_initializer(page, timers, input->slot, &initial, error);
        page->scope = saved;
        if (!ok)
            return false;
        put_byte(&initial, ',');
    }
    if (requests) {
        put(&timers->script, TEXT("const visitInitial={"));
        put(&timers->script, built(&initial));
        put(&timers->script, TEXT("};function visitSlot(s,id,visit){"
                                  "return visitSeed(id+':'+visit[0],()=>visitInitial[id](s,visit))}"));
    }
    if (page->page.kept.count) {
        web_visit_history(page, order, scope, &timers->script);
        put(&timers->begin, TEXT("$visitDraft=liveVisits(s);"));
        if (page->plan->route_results.count)
            put(&timers->begin, TEXT("$visitDraft.ids=new Map;"));
    } else {
        put(&timers->begin, TEXT("$visitDraft=new Map;"));
    }
    put(&timers->release, TEXT("$visitValues=$visitDraft;"));
    return true;
}

void web_instances_child(struct web_timers *row, struct web_timers *parent, struct builder *nodes) {
    row->root = parent->root ? parent->root : parent;
    row->factory = nodes;
    row->depends = parent->depends;
    row->action = parent->action;
}

bool web_keyed_scope(const struct plan *plan, const struct web_scope *scope) {
    for (; scope; scope = scope->caller)
        if (scope->item_js.length && scope->region.some
            && plan_region(plan, scope->region.value)->kind == REGION_KIND_EACH)
            return true;
    return false;
}

struct slice web_result_frames(const struct web_projection *context) {
    struct builder frames = {};
    for (const struct web_scope *scope = context->scope; scope; scope = scope->caller)
        if (scope->instance_slots.count && web_keyed_scope(context->plan, scope))
            put_format(&frames, "$f{},", scope->instance_base);
    return built(&frames);
}

// A definition numbers its private slots once. A mounted use has its own copy
// after the root slots. A keyed row carries its copy along when it moves.
bool web_instance_slot(const struct plan *plan, const struct web_scope *scope, uint32_t slot,
                       struct slice *local, struct slice *error) {
    struct u32_option owner = plan_slot(plan, slot)->owner;
    if (!owner.some) {
        *local = format("{}", slot);
        return true;
    }
    for (; scope; scope = scope->caller) {
        if (!scope->instance_base || scope->mounted_arm != owner.value)
            continue;
        for (uint32_t i = 0; i < scope->instance_slots.count; i++) {
            if (scope->instance_slots.at[i] != slot)
                continue;
            *local = web_keyed_scope(plan, scope) ? format("$slot($f{},{})", scope->instance_base, i)
                                                  : format("{}", scope->instance_base + i);
            return true;
        }
        break;
    }
    *error = format("Missing the mounted frame for slot {} in arm {}", slot, owner.value);
    return false;
}

// The row factory owns the identity. Each proposed render stages a new set of
// owners. Reuse released slots only after the previous render has committed.
void web_instances_finish(struct web_timers *timers) {
    // A reply can repaint the current state directly. Keep speculative mounts
    // and retirements off the saved array until the view accepts them.
    if (timers->conditional || timers->dynamic_slots)
        put(&timers->begin, TEXT("if(s===state){s=state.slice();if('mode'in state)s.mode=state.mode}"));
    if (!timers->dynamic_slots)
        return;
    put(&timers->script,
        TEXT("let $frames=new Map,$free=[], $draft,$pool;"
             "function $slot(o,i){return ($frames.get(o)??$draft.get(o)).ids[i]}"
             "function $mount(s,o,n){let f=$frames.get(o);if(f){$draft.set(o,f);return false}"
             "const ids=[];while(ids.length<n){const i=$pool.pop()?? Math.max(s.length,"));
    put_format(&timers->script, "{}", timers->next_slot);
    put(&timers->script,
        TEXT(");ids.push(i);s[i]=undefined}$draft.set(o,{ids,tasks:[]});return true}"
             "function $keep(s){for(const [o,f]of $frames)if(!$draft.has(o)){"
             "for(const i of f.ids){delete s[i];$pool.push(i)}"
             "for(const t of f.tasks)t.epoch++}"
             "$frames=$draft;$free=$pool}"));
    put(&timers->begin, TEXT("$draft=new Map;$pool=$free.slice();"));
    put(&timers->release, TEXT("$keep(s);"));
}

static bool visit_key(const struct web_projection *page, uint32_t id, struct slice *key, struct slice *error) {
    bool visit = u32_set_has(page->page.kept, id);
    EACH (input, page->plan->visit_inputs)
        visit |= input->slot == id;
    if (!visit)
        return true;
    for (const struct web_scope *row = page->scope; row; row = row->caller) {
        if (!row->region.some || plan_region(page->plan, row->region.value)->kind != REGION_KIND_EACH)
            continue;
        struct slice item = row->item_js;
        if (!item.length) {
            struct builder literal = {};
            TRY(web_emit_value(row->item, &literal, error));
            item = built(&literal);
        }
        *key = format("'{}:'+({})[0]", id, item);
        return true;
    }
    *error = format("Missing the mounted visit for state {}", id);
    return false;
}

static bool initialize(struct web_projection *context, struct web_timers *timers,
                       struct builder *values, struct slice guard, struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t base = context->scope->instance_base;
    struct u32_list slots = context->scope->instance_slots;
    struct builder inputs = {};
    struct builder *initial = guard.length || timers->factory ? values : &timers->initial;
    if (timers->factory) {
        put_format(timers->factory, "const $f{}={{}};", base);
        if (guard.length)
            put_format(initial, "if({}){{", guard);
        put_format(initial, "if($mount(s,$f{},{})){{", base, slots.count);
    } else if (guard.length) {
        timers->conditional = true;
        put_format(initial, "if({}){{if(!({} in s)){{", guard, base);
    } else
        put(initial, TEXT("(s=>{"));
    for (uint32_t i = 0; i < slots.count; i++) {
        uint32_t id = slots.at[i];
        const struct slots_row *slot = plan_slot(plan, id);
        timers->depends(context, slot->init, true);
        struct slice local;
        TRY(web_instance_slot(plan, context->scope, id, &local, error));
        struct slice key = {};
        TRY(visit_key(context, id, &key, error));
        put_format(initial, "s[{}]=", local);
        if (key.length)
            put_format(initial, "visitSeed({},()=>", key);
        TRY(state_initializer(context, timers, id, initial, error));
        if (key.length) {
            put_byte(initial, ')');
            put_format(&inputs, "$visitDraft.set({},s[{}]);", key, local);
            if (plan->route_results.count && u32_set_has(context->page.kept, id))
                put_format(&inputs, "$visitDraft.ids.set({},{});", key, local);
        }
        put_byte(initial, ';');
    }
    if (timers->factory)
        put(initial, guard.length ? TEXT("}}") : TEXT("}"));
    else if (guard.length) {
        put(initial, TEXT("}}else{"));
        for (uint32_t i = 0; i < slots.count; i++)
            put_format(initial, "delete s[{}];", base + i);
        put_byte(initial, '}');
    } else
        put(initial, TEXT("})(state);"));
    if (inputs.length) {
        if (guard.length)
            put_format(values, "if({}){{", guard);
        put(values, built(&inputs));
        if (guard.length)
            put_byte(values, '}');
    }
    if (context->scope->region.some)
        return true;
    uint32_t def = plan_component_use(plan, context->scope->use_id)->def;
    return web_timers_mount(context, timers, def, base, guard, values, error);
}

bool web_instance_mount(struct web_projection *context, struct web_scope *scope, struct web_timers *timers,
                        struct builder *values, struct slice guard, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_timers *root = timers->root ? timers->root : timers;
    // Inline state can belong to a branch or a row, with no component definition.
    if (!root->owned) {
        root->owned = allocate(sizeof(*root->owned) * plan->arms.count);
        for (uint32_t i = 0; i < plan->slots.count; i++) {
            struct u32_option owner = plan_slot(plan, i)->owner;
            if (owner.some)
                PUSH(&root->owned[owner.value], i);
        }
    }
    bool timed = false;
    if (!scope->region.some) {
        uint32_t def = plan_component_use(plan, scope->use_id)->def;
        scope->mounted_arm = plan_component_def(plan, def)->arm;
        EACH (tasks, plan->component_def_timers)
            if (tasks->def == def && tasks->timers.len) {
                timed = true;
                break;
            }
    }
    scope->instance_slots = root->owned[scope->mounted_arm];
    if (!scope->instance_slots.count && !timed)
        return true;
    // A timer can call a prop without owning any state. Its clock still needs a
    // distinct identity, including when the plan has no root slots.
    uint32_t width = scope->instance_slots.count ? scope->instance_slots.count : 1;
    if (!root->next_slot)
        root->next_slot = 1;
    if (width > UINT32_MAX - root->next_slot) {
        *error = TEXT("Too many mounted component slots");
        return false;
    }
    root->dynamic_slots |= timers->factory != nullptr;
    scope->instance_base = root->next_slot;
    root->next_slot += width;
    const struct web_scope *saved = context->scope;
    context->scope = scope;
    bool ok = initialize(context, timers, values, guard, error);
    context->scope = saved;
    return ok;
}
