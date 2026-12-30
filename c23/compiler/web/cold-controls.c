// web/src/control/doors.rs
#include "cold-controls.h"
#include "action-body.h"
#include "events.h"
#include "field-admission.h"
#include "inert.h"
#include "publish.h"

void web_cold_mount(struct web_projection *context, uint32_t site, struct slice tag, bool enabled) {
    if (!enabled || !context->actions || context->actions->template)
        return;
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    bool press = sites_handles(plan, node, EVENT_KIND_PRESS);
    bool submit = node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT && sites_handles(plan, node, EVENT_KIND_SUBMIT);
    bool listener = sites_handles(plan, node, EVENT_KIND_INPUT) || sites_handles(plan, node, EVENT_KIND_CHANGE);
    if (!press && !submit && !listener)
        return;
    struct web_early_controls *cold = context->page.cold;
    if (!cold) {
        cold = allocate(sizeof *cold);
        context->page.cold = cold;
        cold->routed = plan->router.some;
    }
    bool choice = node->node_type == GENERATED_NODE_TYPE_CONTROL && slice_in(tag, "select", "input")
                  && !sites_file_input(plan, node);
    if (choice && slice_is(tag, "select")) {
        EACH (binding, sites_node_bindings(plan, node))
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_MULTIPLE))
                choice = false;
    }
    if (press && (slice_is(tag, "button") || (cold->routed && choice))) {
        u32_set_add(&cold->buttons, site);
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            const struct actions_row *action = plan_action(plan, handler->action);
            if (handler->event != EVENT_KIND_PRESS || action->params.len != handler->args.len + 1)
                continue;
            uint32_t type = plan->params.at[action->params.start + handler->args.len].ty;
            const struct types_row *param = plan_type(plan, type);
            if (param->kind == TYPE_KIND_RECORD && param->fields.len > 7) {
                put(&context->page.markup, TEXT(" data-exact-point"));
                cold->point = true;
            }
        }
    }
    if (submit)
        u32_set_add(&cold->submitters, site);
    if (!listener || !choice)
        return;
    struct slice type = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE).value;
    cold->select |= slice_is(tag, "select");
    cold->calendar |= slice_in(type, "date", "time", "datetime-local");
    cold->range |= slice_is(type, "range");
    cold->checked |= slice_in(type, "checkbox", "switch");
    u32_set_add(&cold->choices, site);
}

void web_cold_handler(const struct web_projection *context, uint32_t site, enum event_kind kind, uint32_t node,
                      struct builder *out) {
    const struct web_early_controls *cold = context->page.cold;
    if (!cold || context->actions->template)
        return;
    if (kind == EVENT_KIND_PRESS && u32_set_has(cold->buttons, site))
        put_format(out, "n{}._earlyClick=", node);
    else if (kind == EVENT_KIND_SUBMIT && u32_set_has(cold->submitters, site))
        put_format(out, "n{}._earlySubmit=", node);
    else if (u32_set_has(cold->choices, site)) {
        if (kind == EVENT_KIND_INPUT)
            put_format(out, "n{}._earlyInput=", node);
        if (kind == EVENT_KIND_CHANGE)
            put_format(out, "n{}._earlyChange=", node);
    }
}

void web_cold_prepare(struct web_projection *context) {
    struct web_early_controls *cold = context->page.cold;
    if (!cold)
        return;
    cold->admitted = web_field_admitted(context);
    cold->fragment = context->recording && context->recording->has_fragment;
    cold->active = cold->admitted && (cold->buttons.count || cold->submitters.count);
    if (!cold->admitted && !context->client_shell && !context->regions)
        web_cold_candidates(context, cold);
    if (!cold->active && !cold->kept.count && !cold->picks.count)
        return;
    cold->blocked = web_inert_blocks(context, TEXT("n"));
    cold->target_blocked = web_inert_blocks(context, TEXT("e.target"));
}

static void recorder_part(struct builder *out, struct slice source) {
    EACH (line, slice_lines(source)) {
        struct slice text = slice_trim(*line);
        if (!slice_starts(text, TEXT("//")))
            put(out, text);
    }
}

#define SOURCE(name) ((struct slice){name, sizeof name})

static void values(const struct web_early_controls *cold, struct builder *out) {
    static const char data[] = {
#embed "../../../web/src/control/early-values.js"
    };
    struct slice fields = cold->calendar
        ? TEXT("input:not([type=checkbox],[type=range],[type=date],[type=time],[type=datetime-local]),textarea")
        : TEXT("input:not([type=checkbox],[type=range]),textarea");
    struct slice js = slice_replace(SOURCE(data), TEXT("/*control.fields*/"), fields);
    js = slice_replace(js, TEXT("/*control.order*/"), TEXT("const active=document.activeElement;let last;"));
    js = slice_replace(js, TEXT("/*control.visit*/"), TEXT("if(n===active)last=n;else edit(n);"));
    js = slice_replace(js, TEXT("/*control.last*/"), TEXT("if(last)edit(last);"));
    recorder_part(out, js);
}

static void choices(const struct web_early_controls *cold, struct builder *out) {
    static const char data[] = {
#embed "../../../web/src/control/early-choices.js"
    };
    struct slice_list targets = {};
    if (cold->checked || !cold->routed)
        PUSH(&targets, TEXT("input[type=checkbox]"));
    if (cold->select || (!cold->routed && cold->range))
        PUSH(&targets, TEXT("select"));
    if (cold->range)
        PUSH(&targets, TEXT("input[type=range]"));
    if (cold->calendar)
        PUSH(&targets, TEXT("input[type=date],input[type=time],input[type=datetime-local]"));
    struct slice payload = cold->select || cold->range || cold->calendar
        ? TEXT("const choice=n=>n.type==='checkbox'?{checked:n.checked}:{value:n.value,step:n.step,min:n.min,max:n.max};"
               "const initial=n=>{if(n.type==='checkbox')return n.defaultChecked;"
               "if(n.localName==='select')return (n.querySelector('option[selected]')??n.querySelector('option:not(:disabled)'))?.value?" "?'';"
               "const copy=n.cloneNode();copy.value=copy.defaultValue;return copy.value;};")
        : TEXT("const choice=n=>({checked:n.checked}),initial=n=>n.defaultChecked;");
    struct slice js = slice_replace(SOURCE(data), TEXT("/*control.choice-values*/"), payload);
    js = slice_replace(js, TEXT("/*control.targets*/"), slice_join(targets, TEXT(",")));
    recorder_part(out, js);
}

static struct slice places(struct u32_set sites, struct slice separator) {
    struct slice_list ids = {};
    EACH (site, sites)
        PUSH(&ids, format("{}", *site));
    return slice_join(ids, separator);
}

static void clicks(const struct web_early_controls *cold, struct builder *out) {
    static const char data[] = {
#embed "../../../web/src/control/early-press.js"
    };
    struct slice button = cold->queued ? TEXT("e.target.closest('button:enabled,a,input,select,textarea,label,[data-exact-press]')")
                                       : TEXT("e.target.closest('button:enabled,[data-control-press]:enabled')");
    if (!cold->queued && cold->choices.count)
        button = format("mark({})", button);
    struct slice js = slice_replace(SOURCE(data), TEXT("/*control.button*/"), button);
    js = slice_replace(js, TEXT("e.target.closest('[inert]')"), cold->target_blocked);
    js = slice_replace(js, TEXT("/*control.event*/"), TEXT("e"));
    js = slice_replace(js, TEXT("/*control.sample*/"), cold->text ? TEXT("sample(),") : TEXT(""));
    js = slice_replace(js, TEXT("/*control.point*/"), web_hold_point(cold->point));
    recorder_part(out, js);
}

// ShadowRoot has no event handler attributes. Retire its listeners together
// with the composition listeners when the fragment takes over the controls.
static void shadow_listeners(const struct web_early_controls *cold, struct builder *out) {
    if (!cold->fragment)
        return;
    put(out, TEXT("if(!document.currentScript){"));
    if (!cold->text)
        put(out, TEXT("const ime=r._ime=new AbortController();"));
    put(out, TEXT("const options={signal:ime.signal};"));
    if (cold->text || cold->choices.count || cold->queued)
        put(out, TEXT("r.addEventListener('input',r.oninput,options);"));
    if (cold->buttons.count)
        put(out, TEXT("r.addEventListener('click',r.onclick,options);"));
    if (cold->submitters.count && !cold->queued)
        put(out, TEXT("r.addEventListener('submit',r.onsubmit,options);"));
    put_byte(out, '}');
}

void web_cold_recorder(const struct web_page *page, bool starts, struct builder *out) {
    const struct web_early_controls *cold = page->cold;
    if (!cold || (!cold->active && !cold->large))
        return;
    put(out, TEXT("<script>{const s=document.currentScript,r=s.parentNode;"));
    if (cold->large && cold->picks.count) {
        static const char picks[] = {
#embed "../../../web/src/control/early-picks.js"
        };
        recorder_part(out, slice_replace(SOURCE(picks), TEXT("/*control.sites*/"), places(cold->picks, TEXT("|"))));
        if (cold->routed)
            put(out, TEXT("if((globalThis.navigation?navigation.currentEntry?.getState():history.state)?.router)picks.end();"));
        if (!cold->queued) {
            put(out, TEXT("s.remove()}</script>"));
            return;
        }
    }
    if (cold->buttons.count && !cold->submitters.count && !cold->text && !cold->choices.count
        && !starts && !cold->point && !cold->queued) {
        put_format(out, "r._log=[];r.onclick=e=>{}||r._log.push([e.target.closest('button:enabled'),e]);",
                   cold->target_blocked);
        shadow_listeners(cold, out);
        put(out, TEXT("s.remove()}</script>"));
        return;
    }
    put(out, TEXT("const q=r._log=[];"));
    if (cold->text)
        values(cold, out);
    if (cold->choices.count && !cold->queued) {
        choices(cold, out);
        if (!cold->text)
            put(out, TEXT("r.oninput=choiceInput;"));
    }
    if (cold->text) {
        static const char reader[] = {
#embed "../../../web/src/control/early-composition.js"
        };
        struct slice edit = cold->choices.count
            ? TEXT("if(e.type==='input'){sample(n);choiceInput(e);if(!n.matches('select,[type=checkbox],[type=range],[type=date],[type=time],[type=datetime-local]'))edit(n);}")
            : TEXT("if(e.type==='input'){sample(n);edit(n);}");
        recorder_part(out, slice_replace(SOURCE(reader), TEXT("/*control.edit*/"), edit));
    }
    if (!cold->queued && (cold->text || cold->choices.count)) {
        put(out, TEXT("q.sample=()=>{"));
        if (cold->text)
            put(out, TEXT("sample();"));
        if (cold->choices.count)
            put(out, TEXT("sampleChoices();"));
        put(out, TEXT("};"));
    }
    if (cold->buttons.count)
        clicks(cold, out);
    if (cold->queued)
        put(out, TEXT("r.oninput=()=>{q.off=1;r.onclick=r.oninput=null;};"
                      "document.addEventListener('readystatechange',()=>{if(r._log)r._log=r.onclick=r.oninput=null;},{once:true});"));
    if (cold->queued && cold->routed)
        put(out, TEXT("if((globalThis.navigation?navigation.currentEntry?.getState():history.state)?.router)r.oninput();"));
    if (cold->submitters.count && !cold->queued) {
        static const char submit[] = {
#embed "../../../web/src/control/early-submit.js"
        };
        struct slice js = slice_replace(SOURCE(submit), TEXT("/*control.sample*/"), cold->text ? TEXT("sample();") : TEXT(""));
        js = slice_replace(js, TEXT("/*control.event*/"), TEXT("e"));
        js = slice_replace(js, TEXT("/*control.target*/"), cold->choices.count ? TEXT("mark(n)") : TEXT("n"));
        recorder_part(out, js);
    }
    shadow_listeners(cold, out);
    put(out, TEXT("s.remove()}</script>"));
}

void web_cold_drain(const struct web_page *page, bool single, struct builder *out) {
    const struct web_early_controls *cold = page->cold;
    if (!cold || (!cold->active && !cold->large))
        return;
    if (cold->large && cold->picks.count) {
        static const char deliver[] = {
#embed "../../../web/src/control/deliver-picks.js"
        };
        struct slice same = cold->still ? TEXT("") : TEXT("&&p.at===picks.site(n._k??n.dataset.k??n.dataset.x)");
        struct slice js = slice_replace(SOURCE(deliver), TEXT("/*control.same*/"), same);
        // The generated listeners use addEventListener. Only a captured control has a value key.
        js = slice_replace(js, TEXT("n['on'+type]"), TEXT("p.key"));
        put(out, TEXT("{const r=document.body;"));
        recorder_part(out, js);
        put(out, TEXT("deliverPicks()}"));
        if (!cold->queued)
            return;
    }
    put(out, TEXT("{const r=document.body,q=r._log||[];r._log=r.oninput=r.onclick=r.onsubmit=null;"));
    if (cold->fragment && !cold->text)
        put(out, TEXT("r._ime?.abort();delete r._ime;"));
    if (cold->queued) {
        put_format(out, "const kept=[{}],held=[{}];let ran=false;", places(cold->kept, TEXT(",")), places(cold->held, TEXT(",")));
        put(out, TEXT("for(const [n,e]of q)if(!q.off&&n&&r.contains(n)&&n.matches('button:enabled')"
                      "&&kept.includes(n._earlySite)&&!(ran&&held.includes(n._earlySite))&&!"));
        put(out, cold->blocked);
        put(out, TEXT("){ran=true;n._earlyClick?.(e)}}"));
        return;
    }
    put(out, TEXT("for(const [n,e,p]of q){if(!n||!r.contains(n)||n._retired||n.matches(':disabled')||"));
    put(out, cold->blocked);
    put(out, TEXT(")continue;"));
    if (cold->text) {
        put(out, TEXT("if(typeof e==='string'){if(!n._input)continue;n._hold=false;n._delivered=true;"));
        if (single)
            put(out, TEXT("const value={value:e};if(n===active)textHold(n,value);textEarly(n,value,n._input);"));
        else
            put(out, TEXT("controlRun(n,{type:'input'},n._input,{value:e});"));
        put(out, TEXT("continue;}"));
    }
    if (cold->choices.count)
        put(out, TEXT("if(p){const v={target:p,currentTarget:n,stopPropagation(){},preventDefault(){}};"
                      "n._earlyInput?.(v);n._earlyChange?.(v);continue;}"));
    put(out, TEXT("if(!e.isTrusted)continue;"));
    if (cold->submitters.count)
        put(out, TEXT("if(e.type==='submit'){n._earlySubmit?.(e);continue;}"));
    if (cold->buttons.count)
        put(out, TEXT("n._earlyClick?.(e);"));
    put(out, TEXT("}}"));
}
