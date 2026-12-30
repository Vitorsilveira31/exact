// web/src/clock.rs and regions.rs (LLP 1172.011 E10)
#include "timers.h"
#include "development.h"
#include "emit-expr.h"
#include "instances.h"

struct timer_gate {
    struct web_reads reads;
    bool active;
};

static bool reads_clock(const struct plan *plan, uint32_t action) {
    struct plan_code body = plan_action(plan, action)->body;
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, body)))
        if (step->ok && step->value.op == OPCODE_CALL && step->value.args.at[0] == STDLIB_PERFORMANCE_NOW)
            return true;
    return false;
}

static bool may_open(const struct timer_gate *gate, const struct u32_set *writable) {
    if (gate->reads.replies)
        return true;
    EACH (slot, gate->reads.slots)
        if (u32_set_has(*writable, *slot))
            return true;
    return false;
}

// Follow the short-circuit path of each gate for this document. A task can open
// another gate by writing a slot, so repeat until no task joins the set.
static bool select_timers(struct web_projection *context, struct u32_set *writable,
                          struct timer_gate *gates, struct slice *error) {
    const struct plan *plan = context->plan;
    size_t root = plan_root_timers(plan);
    for (uint32_t i = 0; i < plan->timers.count; i++) {
        const struct timers_row *t = &plan->timers.at[i];
        if (t->wait || t->tolerance_ms) {
            *error = t->wait ? TEXT("Use the full web publisher for a timer with a wait policy")
                             : TEXT("Use the full web publisher for a timer with wake tolerance");
            return false;
        }
        struct plan_value result;
        struct slice unknown;
        gates[i].active = i >= root || !t->gated
                          || !web_evaluate_tracking(context, t->gate, &result, &gates[i].reads, &unknown)
                          || result.kind != PLAN_VALUE_BOOL || result.bool_;
    }
    struct u32_set scanned = {};
    bool changed;
    do {
        changed = false;
        for (uint32_t i = 0; i < plan->timers.count; i++) {
            if (!gates[i].active && !may_open(&gates[i], writable))
                continue;
            gates[i].active = true;
            uint32_t action = plan->timers.at[i].action;
            if (!u32_set_add(&scanned, action))
                continue;
            struct plan_code body = plan_action(plan, action)->body;
            EACH (step, bytecode_instructions(plan_code(plan, body))) {
                if (!step->ok) {
                    *error = TEXT("Invalid task action bytecode");
                    return false;
                }
                if (step->value.op != OPCODE_STORE_SLOT)
                    continue;
                uint32_t id = (uint32_t)step->value.args.at[0];
                if (!plan->router.some || id != plan->router.value)
                    changed |= u32_set_add(writable, id);
            }
        }
    } while (changed);
    return true;
}

struct clock_features {
    bool repeat, delay, interval, frames, sampled, instances, instance_frames, dynamic;
    bool development, embedded, checked_keys;
};

struct clock_delay {
    uint32_t index;
    bool once;
    struct slice expression;
};
LIST(clock_delays, struct clock_delay);

struct web_clock {
    struct clock_features features;
    struct builder rows, keys;
    struct u32_set factories;
    struct clock_delays delays;
    uint32_t count;
};

static bool replace_hook(struct slice *script, struct slice anchor, struct slice replacement,
                         struct slice *error) {
    if (slice_count(*script, anchor) != 1) {
        *error = format("Expected one timer hook {}", anchor);
        return false;
    }
    *script = slice_replace_first(*script, anchor, replacement);
    return true;
}

static bool clock_helpers(struct builder *script, struct clock_features features, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/clock.js"
    };
    struct slice helper = {source, sizeof source};
    if (features.development) {
        TRY(replace_hook(&helper, TEXT("set:setTimeout.bind()"),
                         TEXT("set:(globalThis.exactDeadline??setTimeout).bind()"), error));
        TRY(replace_hook(&helper, TEXT("Math.min(2147483647,Math.ceil(t.at-n))"),
                         TEXT("Math.min(2147483647,Math.ceil(t.at-n)),Math.ceil(t.at-n)"), error));
    }
    if (features.instances) {
        TRY(replace_hook(&helper, TEXT("const t=T.reduce"),
                         TEXT("if(clockRunning)return;const t=T.reduce"), error));
        TRY(replace_hook(&helper, TEXT("t.at=Infinity;turn(t.f);"),
                         TEXT("clockRun(t,t=>{t.at=Infinity;turn(t.f);});"), error));
    }
    if (features.repeat) {
        TRY(replace_hook(&helper, TEXT("t.at=Infinity;turn(t.f);"),
                         TEXT("const at=t.at,key=t.k;t.at=t.repeat?at+t.d:Infinity;turn(t.f);"
                              "if(t.repeat&&t.k===key&&t.at===at+t.d&&!globalThis.exactClock)"
                              "t.at=at+(Math.floor((c.now()-at)/t.d)+1)*t.d;"), error));
    }
    if (features.frames) {
        TRY(replace_hook(&helper, TEXT("t.k=k;"), TEXT("if(t.frame)t.epoch++;t.k=k;"), error));
        TRY(replace_hook(&helper, TEXT("const t=T.reduce"), TEXT("syncFrames();const t=T.reduce"), error));
    }
    put(script, helper);
    if (features.delay) {
        static const char delay[] = {
#embed "../../../web/src/clock-delay.js"
        };
        put(script, (struct slice){delay, sizeof delay});
    }
    if (features.interval) {
        static const char interval[] = {
#embed "../../../web/src/clock-interval.js"
        };
        put(script, (struct slice){interval, sizeof interval});
    }
    if (features.frames) {
        static const char frames[] = {
#embed "../../../web/src/clock-frame.js"
        };
        struct slice frame = {frames, sizeof frames};
        if (features.instance_frames) {
            if (features.dynamic)
                TRY(replace_hook(&frame, TEXT("const frameTasks = T.filter(task => task.frame);"),
                                 TEXT("const frameTasks={some:f=>T.some(t=>t.frame&&f(t)),"
                                      "filter:f=>T.filter(t=>t.frame&&f(t))};"), error));
            TRY(replace_hook(&frame, TEXT("for (const [task, epoch] of due)"),
                             TEXT("let fired = 0;for (const [task, epoch] of due)"), error));
            TRY(replace_hook(&frame, TEXT("turn(task.f);"),
                             TEXT("{clockLimit(task,fired++);turn(task.f);}"), error));
        }
        put(script, frame);
    }
    if (features.instances) {
        // Stable mounts have a fixed row in T. They still share one wake and fire budget.
        static const char instances[] = {
#embed "../../../web/src/clock-instances.js"
        };
        const struct slice source = {instances, sizeof instances};
        uint32_t at = slice_find(source, TEXT("let clockRunning = false;"), 0);
        if (at == NONE) {
            *error = TEXT("Missing the instance clock runner");
            return false;
        }
        put_format(script, "const clockFireLimit={};", (size_t)PLAN_ANALYSIS_TIMER_FIRE_LIMIT);
        put(script, slice_from(source, at));
        if (features.checked_keys)
            put(script, TEXT("function clockKey(k){if(typeof k==='number'&&!Number.isFinite(k))"
                             "throw Error('NonFiniteKey: use a finite number for the key of a task');"
                             "return JSON.stringify([k])}"));
    }
    put(script, TEXT("addEventListener('pagehide',event=>{if(!event.persisted){hidden=true;c.clear(h);"));
    if (features.frames)
        put(script, TEXT("retireFrames();"));
    put(script, TEXT("}});"));
    return true;
}

// A turn reads one elapsed time. Frame tasks share the animation frame's sample.
static void origin(struct builder *script, bool sampled, bool development) {
    if (development)
        put(script, TEXT("const $movedAtLoad=globalThis.exactSessionMoved?.()??0;"));
    put(script, TEXT("let $clockOrigin,$turnElapsed;function actionElapsed(){"));
    if (development)
        put(script, TEXT("if(globalThis.exactSessionCold&&!globalThis.exactClock)"
                         "return (globalThis.exactSessionMoved?.()??0)-$movedAtLoad;"));
    put(script, TEXT("return $turnElapsed?" "?=document.prerendering?0:"
                     "(globalThis.exactClock?.now()??performance.now())-$clockOrigin}"));
    if (sampled)
        put(script, TEXT("let prerenderTiming;"
                         "function armClock(timing){if(document.prerendering)prerenderTiming=timing;"
                         "else tick(timing)}"));
    put(script, TEXT("function startClock(){"));
    if (sampled)
        put(script, TEXT("if(hidden||!r.isConnected)return;"));
    put(script, TEXT("$clockOrigin=globalThis.exactClock?.now()??performance.now();"));
    if (sampled)
        put(script, TEXT("if(prerenderTiming)tick(prerenderTiming);prerenderTiming=undefined;"));
    put(script, TEXT("}if(document.prerendering)document.addEventListener('prerenderingchange',startClock,"
                     "{once:true});else startClock();"));
}

static bool timer_row(struct builder *out, const struct timers_row *t, struct slice action, bool clock,
                      struct slice name, struct slice *error) {
    put_byte(out, '{');
    if (name.length) {
        put(out, TEXT("name:"));
        TRY(web_emit_value(plan_value_str(name), out, error));
        put_byte(out, ',');
    }
    put(out, TEXT("d:"));
    if (t->frame)
        put(out, TEXT("Infinity,frame:true,epoch:0,"));
    else {
        put_format(out, "{},", t->interval_ms);
        if (!t->once && !t->change)
            put(out, TEXT("repeat:true,"));
    }
    put(out, TEXT("k:null,at:Infinity,f:s=>"));
    if (clock)
        put(out, t->frame ? TEXT("{$turnElapsed=frameNow-$clockOrigin;")
                          : TEXT("{$turnElapsed=c.now()-$clockOrigin;"));
    put_format(out, "{}(s,[])", action);
    if (clock)
        put_byte(out, '}');
    put_byte(out, '}');
    return true;
}

static struct slice task_name(const struct plan *plan, uint32_t def, const struct timers_row *t) {
    struct slice name = plan_str(plan, plan_component_def(plan, def)->name);
    while (slice_ends(name, TEXT("$a11y")))
        name = slice_to(name, name.length - 5);
    while (slice_ends(name, TEXT("$pop")))
        name = slice_to(name, name.length - 4);
    return format("{}.{}", name, plan_str(plan, t->name));
}

// The definition shares its task descriptions. Every call captures a fresh
// action for the mount, with an independent key, deadline and frame epoch.
static bool timer_factory(struct web_projection *context, struct web_timers *root,
                          const struct component_def_timers_row *row, struct slice *error) {
    if (!u32_set_add(&root->clock->factories, row->def))
        return true;
    const struct plan *plan = context->plan;
    struct builder *out = &root->script;
    put_format(out, "function _c{}(i,run){{", row->def);
    if (row->timers.len > 1)
        put(out, TEXT("switch(i){"));
    for (uint32_t i = 0; i < row->timers.len; ++i) {
        const struct timers_row *t = &plan->timers.at[row->timers.start + i];
        if (row->timers.len > 1)
            put_format(out, "case {}:", i);
        put(out, TEXT("return "));
        TRY(timer_row(out, t, TEXT("run"), reads_clock(plan, t->action), task_name(plan, row->def, t), error));
        put_byte(out, ';');
    }
    if (row->timers.len > 1)
        put_byte(out, '}');
    put_byte(out, '}');
    return true;
}

static bool timer_key(struct web_projection *context, const struct timers_row *t, struct builder *out,
                      bool instance, struct slice *error) {
    put_byte(out, '(');
    TRY(web_emit_expr(context, t->gate, out, error));
    if (t->keyed) {
        put(out, instance ? TEXT(")?clockKey(") : TEXT(")?("));
        TRY(web_emit_expr(context, t->key, out, error));
        put(out, TEXT("):null"));
    } else
        put(out, TEXT(")||null"));
    return true;
}

// Evaluate an interval only when a new key arms the task. Keep the old clock
// untouched until all candidate state and rendering expressions have succeeded.
static void delay_row(struct web_timers *timers, const struct clock_delay *delay, bool sampled) {
    struct builder *before = &timers->prepare;
    uint32_t index = delay->index;
    put_format(before, "const delay{}=timing[{}]!==null&&timing[{}]!==", index, index, index);
    if (sampled)
        put_format(before, "(prerenderTiming?prerenderTiming[{}]:T[{}].k)", index, index);
    else
        put_format(before, "T[{}].k", index);
    put(before, delay->once ? TEXT("?clockDelay(") : TEXT("?clockInterval("));
    put(before, delay->expression);
    put(before, TEXT("):null;"));
    put_format(&timers->release, "if(delay{}!==null)T[{}].d=delay{};", index, index, index);
}

static bool register_timer(struct web_projection *context, struct web_timers *timers, uint32_t id,
                           uint32_t base, struct slice guard, struct builder *dynamic, uint32_t index,
                           struct slice *error) {
    const struct plan *plan = context->plan;
    const struct timers_row *t = &plan->timers.at[id];
    struct web_clock *clock = timers->clock;
    struct clock_features *features = &clock->features;
    struct slice name;
    TRY(timers->action(context, t->action, UINT32_MAX - base, &name, error));
    bool sample = reads_clock(plan, t->action);
    timers->active = true;
    timers->elapsed |= sample;
    features->sampled |= sample;
    features->frames |= t->frame;
    features->instances |= base != 0;
    features->instance_frames |= base && t->frame;
    features->checked_keys |= base && t->keyed;
    features->repeat |= !t->frame && !t->once && !t->change;
    features->dynamic |= dynamic != nullptr;
    timers->depends(context, t->gate, true);
    if (t->keyed)
        timers->depends(context, t->key, true);
    if (dynamic)
        put_format(dynamic, "$task($f{},{},", base, index);
    else if (clock->count) {
        put_byte(&clock->rows, ',');
        put_byte(&clock->keys, ',');
    }
    struct builder *rows = dynamic ? dynamic : &clock->rows;
    if (base) {
        uint32_t def = plan_component_use(plan, context->scope->use_id)->def;
        if (u32_set_has(clock->factories, def))
            put_format(rows, "_c{}({},{})", def, index, name);
        else
            TRY(timer_row(rows, t, name, sample, task_name(plan, def, t), error));
    } else {
        TRY(timer_row(rows, t, name, sample, (struct slice){}, error));
    }
    if (dynamic)
        put_byte(dynamic, ',');
    if (guard.length)
        put_format(&clock->keys, "({})?(", guard);
    TRY(timer_key(context, t, dynamic ? dynamic : &clock->keys, base != 0, error));
    if (guard.length)
        put(&clock->keys, TEXT("):null"));
    struct plan_code_option delay = plan_delay_for_timer(plan, id);
    if (delay.some) {
        features->delay |= t->once;
        features->interval |= !t->once;
        timers->depends(context, delay.value, true);
        struct builder expression = {};
        TRY(web_emit_expr(context, delay.value, &expression, error));
        if (dynamic)
            put_format(dynamic, ",()=>{}({})", t->once ? TEXT("clockDelay") : TEXT("clockInterval"),
                       built(&expression));
        else
            PUSH(&clock->delays, {clock->count, t->once, built(&expression)});
    }
    if (dynamic)
        put(dynamic, TEXT(");"));
    else
        clock->count++;
    return true;
}

bool web_timers_prepare(struct web_projection *context, struct web_timers *timers,
                        struct u32_set *writable,
                        bool (*depends)(struct web_projection *, struct plan_code, bool),
                        bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *,
                                       struct slice *),
                        struct slice *error) {
    const struct plan *plan = context->plan;
    timers->next_slot = plan->slots.count;
    timers->development = web_development(context);
    timers->depends = depends;
    timers->action = action;
    TRY(web_visit_inputs(context, timers, error));
    if (plan->timers.count) {
        timers->clock = NEW(struct web_clock);
        timers->clock->features.development = timers->development;
        timers->clock->features.embedded = context->recording && context->recording->embed;
        struct timer_gate *gates = allocate(sizeof(*gates) * plan->timers.count);
        TRY(select_timers(context, writable, gates, error));
        size_t root = plan_root_timers(plan);
        for (uint32_t i = 0; i < root; i++)
            if (gates[i].active)
                TRY(register_timer(context, timers, i, 0, (struct slice){}, nullptr, 0, error));
    }
    for (uint32_t i = 0; i < plan->actions.count && !timers->elapsed; i++)
        timers->elapsed = reads_clock(plan, i);
    return true;
}

// Equal deadlines run in mount order even if the view sorts the rows again.
// Stage new callbacks without touching the live clock until the view commits.
static void dynamic_rows(struct web_timers *timers, uint32_t fixed) {
    put(&timers->script, TEXT("function $task(o,i,row,k,delay){"
                              "const t=$draft.get(o).tasks[i]??row;"
                              "const d=delay&&k!==null&&t.pending!==k?delay():null;"
                              "$draft.tasks.set(t,[o,i,row.f,k,d])}"));
    put_format(&timers->begin, "$draft.tasks=new Map;for(let i={};i<T.length;i++)$draft.tasks.set(T[i],null);", fixed);
    put_format(&timers->release, "T.length={};", fixed);
    put(&timers->release, TEXT("for(const [t,entry]of $frames.tasks){if(!entry)continue;"
                               "const [o,i,f,k,d]=entry;$frames.get(o).tasks[i]=t;t.f=f;"
                               "if(d!==null)t.d=d;t.pending=k;T.push(t);timing.push(k)}$frames.tasks=null;"));
    if (!fixed)
        put(&timers->release, TEXT("if(!T.length)T.push({at:Infinity});"));
}

// A single use inside a constant list still mounts once for every item.
static bool shared_timer(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    for (const struct web_scope *scope = context->scope; scope; scope = scope->caller) {
        if (scope->region.some) {
            if (plan_region(plan, scope->region.value)->kind == REGION_KIND_EACH)
                return true;
            continue;
        }
        const struct component_uses_row *site = plan_component_use(plan, scope->use_id);
        EACH (use, plan->component_uses)
            if (use != site && use->def == site->def)
                return true;
    }
    return false;
}

bool web_timers_mount(struct web_projection *context, struct web_timers *timers, uint32_t def,
                      uint32_t base, struct slice guard, struct builder *values, struct slice *error) {
    EACH (row, context->plan->component_def_timers) {
        if (row->def != def)
            continue;
        if (timers->factory || shared_timer(context))
            TRY(timer_factory(context, timers->root ? timers->root : timers, row, error));
        if (timers->factory && guard.length)
            put_format(values, "if({}){{", guard);
        for (uint32_t i = 0; i < row->timers.len; i++) {
            uint32_t id = row->timers.start + i;
            if (timers->factory)
                TRY(register_timer(context, timers->root, id, base, (struct slice){}, values, i, error));
            else
                TRY(register_timer(context, timers, id, base, guard, nullptr, i, error));
        }
        if (timers->factory && guard.length)
            put_byte(values, '}');
        break;
    }
    return true;
}

bool web_timers_finish(struct web_timers *timers, struct slice *error) {
    web_instances_finish(timers);
    struct builder *script = &timers->script;
    const struct web_clock *clock = timers->clock;
    if (timers->active) {
        if (clock->features.dynamic)
            dynamic_rows(timers, clock->count);
        put(script, clock->features.embedded ? TEXT("const T=[") : TEXT("const r=document.body,T=["));
        put_format(script, "{}];let hidden=false;", built(&clock->rows));
        put_format(&timers->prepare, "const timing=[{}];", built(&clock->keys));
        EACH (delay, clock->delays)
            delay_row(timers, delay, clock->features.sampled);
        put(&timers->release, clock->features.sampled ? TEXT("armClock(timing);") : TEXT("tick(timing);"));
        TRY(clock_helpers(script, clock->features, error));
    }
    if (timers->elapsed)
        origin(script, timers->active && clock->features.sampled, timers->development);
    return true;
}
