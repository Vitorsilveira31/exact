// web/src/control.rs, control/text.rs and events.rs
#include "cold-controls.h"
#include "login-form.h"
#include "field-input.h"
#include "field-admission.h"
#include "inert.h"
#include "editor.h"
#include "action-body.h"
#include "resources.h"
#include "routes.h"
#include "regions.h"
#include "development.h"
#include "tx-lazy.h"
#include "list-window.h"
#include "paint-parts.h"

enum field_feature {
    FIELD_INPUT = 1,
    FIELD_CHANGE = 2,
    FIELD_MODEL = 4,
    FIELD_TYPED = 8,
    FIELD_AREA = 16,
    FIELD_START = 32,
    FIELD_END = 64,
    FIELD_DETAIL = 128,
    FIELD_KEYS = 256,
    FIELD_WRITER = 512,
    FIELD_CALENDAR = 1024,
    FIELD_TEXT = 2048,
    FIELD_COLD_READER = 4096,
    FIELD_COLD_START = 8192,
    FIELD_EDITABLE = 16384,
    FIELD_ACTIVE = 32768,
    FIELD_MIXED = 65536,
    FIELD_GENERAL = 131072,
    FIELD_ROW = 262144,
    FIELD_UPGRADE = 524288,
};

// A styled textarea can toggle a task during composition. Deliver its pending value
// through the same reader that defers writes and deduplicates the final input.
static bool managed_text_field(const struct plan *plan, const struct nodes_row *row) {
    return row->node_type == GENERATED_NODE_TYPE_TEXT_INPUT && !sites_file_input(plan, row);
}

static bool calendar_field(const struct plan *plan, const struct nodes_row *row) {
    return row->node_type == GENERATED_NODE_TYPE_CONTROL
           && slice_in(sites_literal_text(plan, row, GENERATED_PROP_ID_TYPE).value, "date", "time", "datetime-local");
}

static bool listener(const struct plan *plan, const struct nodes_row *row) {
    return sites_handles(plan, row, EVENT_KIND_INPUT) || sites_handles(plan, row, EVENT_KIND_CHANGE);
}

bool web_field_rows(const struct web_projection *context) {
    if (web_regions_data(context))
        return true;
    // Development and release can also load an activation as a classic script.
    if (!context->plan->router.some || context->client_shell)
        return false;
    return web_development(context) || web_tx_may_share(context);
}

// The first keyed paint replaces the fields in the document. Match each edit
// to the same component and row, even when the browser opens a different tab.
static struct slice row_field(struct web_projection *context, uint32_t site) {
    struct builder key = {};
    bool repeated = false;
    put_format(&key, "[{}", site);
    for (const struct web_scope *f = context->scope; f; f = f->caller) {
        if (!f->region.some) {
            put_format(&key, ",{}", f->use_id);
            continue;
        }
        const struct regions_row *region = plan_region(context->plan, f->region.value);
        if (region->kind != REGION_KIND_EACH)
            continue;
        if (web_window_region(context->plan, region).active)
            return (struct slice){};
        if (f->item_js.length) {
            context->page.row_keys = true;
            put_format(&key, ",$rowKey{}", f->item_js);
        } else if (f->row_key.length) {
            put_byte(&key, ',');
            put(&key, slice_replace(json_print(json_text(f->row_key)), TEXT("<"), TEXT("\\u003c")));
        } else
            return (struct slice){};
        repeated = true;
    }
    put_byte(&key, ']');
    return repeated ? built(&key) : (struct slice){};
}

static bool editable(const struct plan *plan, const struct nodes_row *row) {
    if (sites_handles(plan, row, EVENT_KIND_COMPOSITIONEND))
        return true;
    EACH (binding, sites_node_bindings(plan, row))
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_EDITABLE))
            return true;
    return false;
}

bool web_field_readonly(const struct plan *plan, const struct nodes_row *row) {
    if (listener(plan, row) || editable(plan, row) || !managed_text_field(plan, row) || web_editor_site(plan, row))
        return false;
    bool turns = plan->handlers.count || plan->resources.count || plan->timers.count || plan->mutations.count
                 || (plan->router.some && web_route_writes(plan));
    if (!turns && !slice_is(sites_literal_text(plan, row, GENERATED_PROP_ID_SEMANTIC_TAG).value, "textarea"))
        return false;
    EACH (binding, sites_node_bindings(plan, row))
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_VALUE)
            && !unsettled_is_literal(plan, plan_code(plan, binding->expr)))
            return true;
    return false;
}

static void field_type(struct web_projection *context, const struct nodes_row *row, bool reader) {
    struct slice type = sites_literal_text(context->plan, row, GENERATED_PROP_ID_TYPE).value;
    if (reader && slice_in(type, "number", "date", "time", "datetime-local"))
        context->page.fields |= FIELD_KEYS;
    if (calendar_field(context->plan, row)) {
        context->page.fields |= FIELD_CALENDAR;
        return;
    }
    if (reader)
        context->page.fields |= FIELD_TEXT;
    struct slice tag = sites_literal_text(context->plan, row, GENERATED_PROP_ID_SEMANTIC_TAG).value;
    if (slice_is(tag, "textarea"))
        context->page.fields |= FIELD_AREA;
    if (sites_literal_text(context->plan, row, GENERATED_PROP_ID_ATOMS).some)
        context->page.fields |= FIELD_UPGRADE;
    if (!reader && (slice_is(tag, "textarea") || !slice_in(type, "number", "email")))
        context->page.fields |= FIELD_WRITER;
    EACH (prop, sites_node_bindings(context->plan, row))
        if (bindings_row_is_prop(*prop, GENERATED_PROP_ID_TYPE))
            context->page.fields |= FIELD_TYPED;
}

bool web_field_listener(struct web_projection *context, uint32_t site, uint32_t node, enum event_kind kind,
                        struct builder *out) {
    const struct plan *plan = context->plan;
    const struct nodes_row *row = &plan->nodes.at[site];
    if (row->node_type == GENERATED_NODE_TYPE_CONTROL && (kind == EVENT_KIND_INPUT || kind == EVENT_KIND_CHANGE))
        context->page.fields |= FIELD_MIXED;
    if (row->node_type == GENERATED_NODE_TYPE_TEXT_INPUT && kind != EVENT_KIND_INPUT)
        context->page.fields |= FIELD_GENERAL;
    if (kind == EVENT_KIND_COMPOSITIONSTART || kind == EVENT_KIND_COMPOSITIONEND) {
        bool start = kind == EVENT_KIND_COMPOSITIONSTART;
        context->page.fields |= start ? FIELD_START : FIELD_END;
        put_format(out, "$field.{}(n{},e=>{{return ", start ? TEXT("start") : TEXT("end"), node);
        return true;
    }
    if (row->node_type == GENERATED_NODE_TYPE_CONTROL && !calendar_field(plan, row) && !sites_file_input(plan, row)
        && (kind == EVENT_KIND_CHANGE || kind == EVENT_KIND_INPUT)
        && (context->authored_inert || web_inert_covered(context).length)) {
        struct slice type = sites_literal_text(plan, row, GENERATED_PROP_ID_TYPE).value;
        struct slice prop = slice_in(type, "checkbox", "switch") ? TEXT("checked")
                            : slice_is(type, "range") ? TEXT("value") : TEXT("");
        if (prop.length)
            put_format(out, "n{}.model=n{}.{};", node, node, prop);
        put_format(out, "n{}.addEventListener('{}',", node, event_kind_name(kind));
        web_cold_handler(context, site, kind, node, out);
        put_format(out, "e=>{{const n=e.currentTarget;if(!n.isConnected||n._retired||n.matches(':disabled')||{}){{",
                   web_inert_blocks(context, TEXT("n")));
        if (prop.length)
            put_format(out, "n.{}=n.model;", prop);
        put(out, TEXT("return}"));
        return true;
    }
    if (!managed_text_field(plan, row) && !calendar_field(plan, row))
        return false;
    if (kind == EVENT_KIND_SELECT || kind == EVENT_KIND_SELECTIONCHANGE || kind == EVENT_KIND_BEFOREINPUT) {
        // Unlike reader selections, a field's range belongs to the control itself.
        put_format(out, "n{}.addEventListener('{}',e=>{{if(!n{}.isConnected||n{}._retired)return;",
                   node, event_kind_name(kind), node, node);
        return true;
    }
    if (kind != EVENT_KIND_INPUT && kind != EVENT_KIND_CHANGE)
        return false;
    if (context->actions->template && managed_text_field(plan, row) && web_field_rows(context)
        && (kind == EVENT_KIND_INPUT || !sites_handles(plan, row, EVENT_KIND_INPUT))) {
        struct slice key = row_field(context, site);
        if (key.length) {
            context->page.fields |= FIELD_ROW;
            put_format(out, "$field.row(n{},{});", node, key);
        }
    }
    context->page.fields |= kind == EVENT_KIND_INPUT ? FIELD_INPUT : FIELD_CHANGE;
    field_type(context, row, true);
    for (uint32_t i = 0; i < row->handlers.len; i++) {
        const struct handlers_row *handler = plan_handler(plan, row->handlers.start + i);
        if (handler->event == kind && plan_action(plan, handler->action)->params.len > handler->args.len + 1)
            context->page.fields |= FIELD_DETAIL;
    }
    put_format(out, "$field.{}(n{},e=>{{return ", kind == EVENT_KIND_INPUT ? TEXT("input") : TEXT("change"), node);
    return true;
}

bool web_field_binding(struct web_projection *context, const struct nodes_row *row, uint32_t node, uint32_t value,
                       struct builder *out) {
    if (row->node_type == GENERATED_NODE_TYPE_CONTROL
        && slice_is(sites_literal_text(context->plan, row, GENERATED_PROP_ID_TYPE).value, "range")
        && web_fills_slider(&context->page)) {
        put_format(out, "if(n{}.value!==v{}){{n{}.value=v{};document.body._rangePaint?.(n{});}}",
                   node, value, node, value, node);
        if (context->authored_inert || web_inert_covered(context).length)
            put_format(out, "n{}.model=n{}.value;", node, node);
        return true;
    }
    if (!managed_text_field(context->plan, row) && !calendar_field(context->plan, row))
        return false;
    context->page.fields |= FIELD_MODEL;
    field_type(context, row, false);
    // A cold document need not repaint before the first action. Keep the parser's value as its model.
    if (listener(context->plan, row))
        put_format(&context->actions->listeners, "n{}.model=n{}.defaultValue;", node, node);
    else if (managed_text_field(context->plan, row) && editable(context->plan, row)) {
        context->page.fields |= FIELD_EDITABLE;
        put_format(&context->actions->listeners, "$field.edit(n{});", node);
    }
    // Match the native textarea's line endings before carrying a selection
    // through the old and new strings.
    if (slice_is(sites_literal_text(context->plan, row, GENERATED_PROP_ID_SEMANTIC_TAG).value, "textarea"))
        put_format(out, "$field.publish(n{},v{}.replace(/\\r\\n?/g,'\\n'));", node, value);
    else
        put_format(out, "$field.publish(n{},v{});", node, value);
    return true;
}

static struct slice compact(struct slice source) {
    struct builder script = {};
    EACH (line, slice_lines(source)) {
        struct slice text = slice_trim(*line);
        if (!slice_starts(text, TEXT("//")))
            put(&script, text);
    }
    return built(&script);
}

#define SOURCE(name) ((struct slice){name, sizeof name})

static bool parts(struct builder *out, struct slice source, struct slice_slice_pair_list hooks, struct slice *error) {
    EACH (hook, hooks) {
        struct slice key = format("/*control.{}*/", hook->first);
        if (!slice_contains(source, key)) {
            *error = format("Missing control template hook {}", key);
            return false;
        }
        source = slice_replace(source, key, hook->second);
    }
    if (slice_contains(source, TEXT("/*control."))) {
        *error = TEXT("Unresolved control template hook");
        return false;
    }
    put(out, compact(source));
    return true;
}

void web_field_mounted(struct web_projection *context, const struct nodes_row *row, bool enabled) {
    const struct plan *plan = context->plan;
    if (context->actions && context->actions->template)
        return;
    if (sites_handles(plan, row, EVENT_KIND_COMPOSITIONSTART))
        context->page.fields |= FIELD_COLD_START;
    if (enabled && managed_text_field(plan, row) && listener(plan, row)) {
        context->page.fields |= FIELD_COLD_READER;
        if (!context->actions && web_field_rows(context)) {
            struct slice key = row_field(context, (uint32_t)(row - plan->nodes.at));
            if (key.length)
                web_attribute(&context->page.markup, TEXT("data-exact-field"), key);
        }
    }
}

void web_field_early(const struct web_page *page, struct builder *out) {
    if (page->login_count && !page->login_embed) {
        put(out, TEXT("<script>{const s=document.currentScript,r=s.parentNode;if(!r._login){r._login=1;"));
        web_login_guard(out, false);
        put(out, TEXT("}s.remove()}</script>"));
    }
    web_cold_recorder(page, page->fields & FIELD_COLD_START, out);
    bool reader = (page->fields & FIELD_COLD_READER) && !(page->cold && page->cold->text);
    if (!(page->fields & FIELD_ACTIVE) || (!reader && !(page->fields & FIELD_COLD_START)))
        return;
    put(out, TEXT("<script>{const s=document.currentScript,r=s.parentNode;"));
    if (page->fields & FIELD_COLD_START)
        put(out, TEXT("for(const type of ['compositionstart','compositionend'])r.addEventListener(type,e=>{"
                      "e.target._began=e.type==='compositionstart'?{value:e.target.value,data:e.data}:null;});"));
    if (reader) {
        static const char early[] = {
#embed "../../../web/src/control/early-composition.js"
        };
        put(out, compact(slice_replace(SOURCE(early), TEXT("/*control.edit*/"), TEXT(""))));
    }
    put(out, TEXT("s.remove()}</script>"));
}

static bool textarea_writer(uint32_t flags, struct builder *out, struct slice *error) {
    static const char area[] = {
#embed "../../../web/src/control/textarea.js"
    };
    static const char unsupported[] = {
#embed "../../../web/src/control/unsupported.js"
    };
    bool plain = !(flags & (FIELD_AREA | FIELD_TYPED));
    struct slice source = SOURCE(area);
    TRY(web_alternative(&source, TEXT("atoms"), flags & FIELD_UPGRADE, error));
    struct slice_slice_pair_list hooks = LIST_OF(struct slice_slice_pair_list,
        {TEXT("unsupported"), plain ? TEXT("||n.selectionStart==null") : SOURCE(unsupported)},
        {TEXT("single"), plain ? TEXT("") : TEXT("&&n.localName==='input'")});
    return parts(out, source, hooks, error);
}

static bool text_support(uint32_t flags, struct builder *out, struct slice *error) {
    if (flags & FIELD_WRITER)
        TRY(textarea_writer(flags, out, error));
    if (flags & FIELD_KEYS) {
        static const char keys[] = {
#embed "../../../web/src/control/typed-keys.js"
        };
        put(out, compact(SOURCE(keys)));
    }
    return true;
}

static bool debt(uint32_t flags) {
    return (flags & (FIELD_CHANGE | FIELD_EDITABLE))
           || ((flags & FIELD_TEXT) && (flags & (FIELD_GENERAL | FIELD_MIXED | FIELD_COLD_READER)));
}

static void writer(uint32_t flags, struct builder *out) {
    put(out, TEXT("function controlRepair(n,write=false){if(n.model===undefined)return;"));
    if (debt(flags))
        put(out, TEXT("if(n.composing||n._hold){if(write)n._owed=true;return}"));
    else
        put(out, TEXT("if(n.composing||n._hold)return;"));
    if (flags & FIELD_KEYS)
        put(out, TEXT("if(controlTyping(n))return;"));
    if (flags & FIELD_WRITER)
        put(out, TEXT("writeTextarea(n,n.model)}"));
    else
        put(out, TEXT("if(n.value!==n.model)n.value=n.model;}"));
    put(out, TEXT("function controlPublish(n,value){n.model=value;"));
    if (flags & FIELD_KEYS)
        put(out, TEXT("if(n._reading===undefined)n._keys=false;"));
    if (flags & FIELD_CHANGE)
        put(out, TEXT("if(n._offer&&n._reading===undefined&&!n.composing&&!n._hold)controlRetire(n);"));
    if (debt(flags))
        put(out, TEXT("if(n._reading===value){n._owed=false;return}controlRepair(n,true)}"));
    else
        put(out, TEXT("if(n._reading!==value)controlRepair(n,true)}"));
}

static bool readers(uint32_t flags, struct slice blocked, struct builder *out, struct slice *error) {
    static const char events[] = {
#embed "../../../web/src/control/events.js"
    };
    static const char offer[] = {
#embed "../../../web/src/control/offer.js"
    };
    bool changes = flags & FIELD_CHANGE;
    struct slice detail = flags & FIELD_DETAIL ? TEXT("raw:e,field:n,") : TEXT("");
    struct slice delivery = format("return run?.call(n,{{target:p,{}stopPropagation:()=>e.stopPropagation?.(),"
                                   "preventDefault:()=>e.preventDefault?.()}})", detail);
    struct slice_slice_pair_list hooks = LIST_OF(struct slice_slice_pair_list,
        {TEXT("checked"), TEXT("")},
        {TEXT("bounds"), TEXT("")},
        {TEXT("retire"), changes ? TEXT("function controlOffer(n,p){n._offer=p;}"
                                      "function controlRetire(n){if(n._offer){n._ended=n._edit;controlOffer(n,null);}}")
                                 : TEXT("")},
        {TEXT("argument"), TEXT(",run,snapshot")},
        {TEXT("door"), format("if(n._retired||!n.isConnected||!r.contains(n))return 'Dropped';"
                               "if(n.matches(':disabled')||{})return controlRepair(n),'Dropped';", blocked)},
        {TEXT("input"), changes ? TEXT("const input=e.type==='input'||e.type==='compositionend';") : TEXT("")},
        {TEXT("payload"), changes ? TEXT("const change=e.type==='change';"
                                         "if(change&&n._ended!==undefined&&n._ended===n._edit){controlRepair(n);return 'Dropped'}"
                                         "const p=snapshot?" "?(n._offer&&change?n._offer:controlRead(n));")
                                  : TEXT("const p=snapshot??controlRead(n);")},
        {TEXT("compose"), changes ? TEXT("if(input&&n.composing){if(n._heard===p.value)return;n._heard=p.value;}")
                                  : TEXT("if(n.composing){if(n._heard===p.value)return;n._heard=p.value;}")},
        {TEXT("edit"), changes ? TEXT("if(input)n._edit=(n._edit||0)+1;") : TEXT("")},
        {TEXT("lone"), changes ? TEXT("if(input&&!n._input&&n._change&&document.activeElement!==n){"
                                      "controlOffer(n,null);const edit=n._edit,out=controlRun(n,{type:'change'},n._change,p);"
                                      "n._ended=edit;queueMicrotask(()=>{if(n._ended===edit)n._ended=undefined;});return out;}")
                               : TEXT("")},
        {TEXT("offer"), changes ? SOURCE(offer) : TEXT("")},
        {TEXT("click-start"), TEXT("")},
        {TEXT("reading"), TEXT("p.value")},
        {TEXT("deliver"), delivery},
        {TEXT("click-end"), TEXT("")},
        {TEXT("finally-repair"), changes ? TEXT("if(!n._retired&&!(n._offer&&!run))") : TEXT("if(!n._retired)")});
    return parts(out, SOURCE(events), hooks, error);
}

#define LOST_END "if(n._starts)n._composition?.end({data:'',stopPropagation(){}});else n._composition=null;"

static struct slice settled(uint32_t flags) {
    return flags & FIELD_END
        ? TEXT("if(n._composition){if(e.type==='input'){const c=n._composition;"
               "setTimeout(()=>{if(n._composition===c){" LOST_END "finish({})}});return}"
               "if(e.type==='compositionend'&&e.target)n._composition.end(e);}")
        : TEXT("");
}

static bool single_line(uint32_t flags, bool routed, struct slice blocked, struct builder *out, struct slice *error) {
    static const char text[] = {
#embed "../../../web/src/control/text.js"
    };
    static const char paste[] = {
#embed "../../../web/src/control/paste.js"
    };
    static const char adopt[] = {
#embed "../../../web/src/control/text-adopt.js"
    };
    struct slice_slice_pair_list hooks = LIST_OF(struct slice_slice_pair_list,
        {TEXT("gone"), TEXT("if(!run||n._retired||!r.contains(n))return 'Dropped';")},
        {TEXT("blocked"), format("if(n.matches(':disabled')||{})return controlRepair(n),'Dropped';", blocked)},
        {TEXT("live"), TEXT("if(!n._retired)")},
        {TEXT("retired"), TEXT("||n._retired")},
        {TEXT("replay"), TEXT("")},
        {TEXT("repaint"), routed ? TEXT("delete n._restored;") : TEXT("")},
        {TEXT("write"), flags & FIELD_WRITER ? TEXT("writeTextarea(n,n.model);") : TEXT("n.value=n.model;")},
        {TEXT("guard"), TEXT("n.model!==undefined&&")},
        {TEXT("typing"), flags & FIELD_KEYS ? TEXT("&&!controlTyping(n)") : TEXT("")},
        {TEXT("outside"), flags & FIELD_KEYS ? TEXT("if(n._reading===undefined)n._keys=false;") : TEXT("")},
        {TEXT("reading"), flags & FIELD_KEYS ? TEXT("n._reading=true;") : TEXT("")},
        {TEXT("read"), flags & FIELD_KEYS ? TEXT("n._reading=undefined;") : TEXT("")},
        {TEXT("keys"), flags & FIELD_KEYS ? TEXT("controlKeys(n);") : TEXT("")},
        {TEXT("hold"), TEXT("&&!n._hold")},
        {TEXT("work"), TEXT("")},
        {TEXT("plain"), TEXT("")},
        {TEXT("detail"), flags & FIELD_DETAIL ? TEXT("raw:e,field:n,") : TEXT("")},
        {TEXT("resume"), TEXT("if(n._hold&&e){if(document.hidden)return 'Dropped';"
                              "n._hold=false;if(e.isComposing)n.composing=true;}")},
        {TEXT("heard"), TEXT("if(n.composing)n._heard=p.value;")},
        {TEXT("settled"), settled(flags)},
        {TEXT("start"), TEXT("n._hold=false;")},
        {TEXT("observed"), TEXT("")},
        {TEXT("initial"), routed ? TEXT("n.value") : TEXT("undefined")},
        {TEXT("end"), TEXT("if(n._hold?.value!==n.value)n._hold=false;")},
        {TEXT("ime"), TEXT("")},
        {TEXT("paste"), SOURCE(paste)},
        {TEXT("release"), TEXT("function textHold(n,p){n._hold=p;const release=()=>{if(n._hold&&!document.hidden){"
                               "n._hold=false;controlRepair(n);}};n.addEventListener('keyup',e=>{if(!e.isComposing)"
                               "release();});n.addEventListener('blur',release);}")});
    TRY(parts(out, SOURCE(text), hooks, error));
    hooks = LIST_OF(struct slice_slice_pair_list,
        {TEXT("accepted"), TEXT("n.model===p.value")},
        {TEXT("start"), flags & FIELD_START ? TEXT("n._begin?.();") : TEXT("")},
        {TEXT("live"), TEXT("if(!n._retired)")});
    return parts(out, SOURCE(adopt), hooks, error);
}

static bool editor(uint32_t flags, struct builder *out, struct slice *error) {
    static const char editor[] = {
#embed "../../../web/src/control/editor.js"
    };
    static const char paste[] = {
#embed "../../../web/src/control/paste.js"
    };
    if (flags & FIELD_AREA) {
        static const char caret[] = {
#embed "../../../web/src/control/caret.js"
        };
        put(out, compact(SOURCE(caret)));
    }
    bool changes = flags & FIELD_CHANGE;
    bool text = flags & FIELD_TEXT;
    bool owed = debt(flags);
    struct slice commit = !text ? TEXT("") : changes
        ? TEXT("const value=n.value;if(n._input&&n._heard!==value||n._change&&!n._input&&value!==n._before"
               "&&n._offer?.value!==value)controlRun(n,e,n._input,{value});"
               "if(n._change&&!n._input&&value===n._before&&!n._retired&&r.contains(n))controlOffer(n,n._prior);"
               "n._prior=null;")
        : TEXT("if(n._input)controlRun(n,e,n._input);");
    struct slice_slice_pair_list hooks = LIST_OF(struct slice_slice_pair_list,
        {TEXT("ime"), TEXT("")},
        {TEXT("keys"), flags & FIELD_KEYS ? TEXT("controlKeys(n);") : TEXT("")},
        {TEXT("caret"), flags & FIELD_AREA ? TEXT("if(n.localName==='textarea')watchCaret(n);") : TEXT("")},
        {TEXT("paste"), SOURCE(paste)},
        {TEXT("editor-input"), text ? TEXT("n.oninput=e=>{if(!n._input&&!n._change)return;"
                                           "if(n.composing&&!e.isComposing)return finish(e);"
                                           "if(typeof n._ending==='string'){const end=n._ending;n._ending=false;"
                                           "if(n.value===end)return}return controlRun(n,e,n._input);};")
                                    : TEXT("")},
        {TEXT("start-live"), TEXT("if(n._retired||!r.contains(n))return;")},
        {TEXT("hold-start"), TEXT("n._hold=false;")},
        {TEXT("prior"), changes ? TEXT("n._ending=false;n._heard=undefined;n._before=n.value;n._prior=n._offer;")
                                : TEXT("n._ending=false;n._heard=undefined;")},
        {TEXT("end-live"), TEXT("if(n._retired||!r.contains(n)){n.composing=false;return;}")},
        {TEXT("hold-end"), TEXT("n._hold=false;")},
        {TEXT("commit"), commit},
        {TEXT("settled"), settled(flags)},
        {TEXT("debt"), !owed ? TEXT("") : changes && text
            ? TEXT("if(n._owed){n._owed=false;if(value!==n.model)controlRetire(n);controlRepair(n);}else ")
            : TEXT("if(n._owed){n._owed=false;controlRepair(n);}else ")},
        {TEXT("settle"), changes ? TEXT("if(n._input||n._change&&!n._offer)controlRepair(n);")
                                 : TEXT("if(n._input)controlRepair(n);")},
        {TEXT("end-mark"), text ? TEXT("n._ending=n.value;n.onbeforeinput?" "?=()=>{n._ending=false;};")
                                : TEXT("")},
        {TEXT("blur"), changes ? TEXT("n.addEventListener('focus',()=>{n._ended=undefined;});"
                                      "n.addEventListener('blur',()=>{if(n._retired||!r.contains(n))return;"
                                      "if(n._offer){controlRetire(n);controlRepair(n);}});") : TEXT("")});
    return parts(out, SOURCE(editor), hooks, error);
}

static void composition(uint32_t flags, struct builder *out) {
    if (flags & FIELD_START) {
        static const char start[] = {
#embed "../../../web/src/composition-start.js"
        };
        put(out, compact(slice_replace(SOURCE(start), TEXT("if(row.event[0]==='compositionstart'){"),
                                       TEXT("function compositionStart(n,run){"))));
    }
    if (flags & FIELD_END) {
        put(out, TEXT("function compositionEnd(n,run){const end=e=>{if(!n._composition)return;"
                      "n._composition=null;if(!n._retired&&r.contains(n)&&(n._starts||!n.matches(':disabled')))"
                      "run({target:{value:n.value},data:e.data,stopPropagation:()=>e.stopPropagation()});};"));
        if (flags & FIELD_START)
            put(out, TEXT("if(n._began)n._composition={end};"));
        put(out, TEXT("n.addEventListener('compositionstart',()=>{n._composition={end}});"
                      "n.addEventListener('focusout',()=>{if(!document.hidden){" LOST_END "}});"
                      "n.addEventListener('compositionend',end)}"));
    }
}

static void row_edits(struct builder *out) {
    put(out, TEXT("let edits=new Map;"
                  "for(const n of r.querySelectorAll('[data-exact-field]')){"
                  "const active=n===document.activeElement;"
                  "if(active||n.value!==n.defaultValue)edits.set(n.dataset.exactField,"
                  "{type:n.type,value:n.value,changed:n.value!==n.defaultValue,active,"
                  "start:n.selectionStart,end:n.selectionEnd,direction:n.selectionDirection,fields:[]})}"
                  "function row(n,key){edits?.get(JSON.stringify(key))?.fields.push(n)}"
                  "function restoreRows(){const saved=edits;edits=null;"
                  "for(const edit of saved.values()){const n=edit.fields.find(n=>r.contains(n));"
                  "if(!n||n.type!==edit.type||n.matches(':disabled')||n.closest('[inert]'))continue;"
                  "if(edit.changed){n.value=edit.value;n._hold=true;early.push([n,controlRead(n),true])}"
                  "if(edit.active){n.focus({preventScroll:true});"
                  "if(edit.start!=null)n.setSelectionRange(edit.start,edit.end,edit.direction)}}}"));
}

bool web_field_offers(const struct web_page *page) {
    return page->fields & FIELD_CHANGE;
}

bool web_field_readers(const struct web_page *page) {
    return page->fields & (FIELD_INPUT | FIELD_CHANGE);
}

// Snapshot every value before dispatch. The first edit can repaint a sibling.
static bool history_fields(uint32_t flags, struct slice targets, struct builder *out, struct slice *error) {
    static const char snapshot[] = {
#embed "../../../web/src/control-snapshot.js"
    };
    struct slice deliver = format("pending.sort(([a],[b])=>(a===active)-(b===active));"
                                  "for(const [n,p] of pending){{{}{}}}",
        flags & FIELD_INPUT ? TEXT("if(n._input)controlRun(n,{type:'input'},n._input,p);") : TEXT(""),
        flags & FIELD_CHANGE ? TEXT("if(n._change)controlRun(n,{type:'change'},n._change,p);") : TEXT(""));
    struct slice_slice_pair_list hooks = LIST_OF(struct slice_slice_pair_list,
        {TEXT("snapshot-open"), TEXT("function controlSnapshot(e){")},
        {TEXT("snapshot-guard"), TEXT("if(early||e.type==='pageshow'&&(e.persisted||"
                                      "performance.getEntriesByType('navigation')[0]?.type!=='back_forward'))return;")},
        {TEXT("snapshot-start"), TEXT("const pending=[],active=document.activeElement;")},
        {TEXT("snapshot-targets"), format("r.querySelectorAll('{}')", targets)},
        {TEXT("snapshot-read"), TEXT("if(n._retired||n.model===undefined||n._keys||n._hold||n._replay)continue;"
                                     "const p=controlRead(n);if(p.value!==n.model&&p.value!==n._offer?.value)"
                                     "pending.push([n,p]);")},
        {TEXT("snapshot-repair"), TEXT("")},
        {TEXT("snapshot-deliver"), deliver},
        {TEXT("snapshot-close"), TEXT("}addEventListener('pageshow',controlSnapshot);"
                                      "addEventListener('pagehide',controlSnapshot,true);")});
    return parts(out, SOURCE(snapshot), hooks, error);
}

bool web_field_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    web_cold_prepare(context);
    struct web_early_controls *cold = context->page.cold;
    if ((context->page.fields & FIELD_COLD_READER) && !(cold ? cold->admitted : web_field_admitted(context)))
        context->page.fields &= ~FIELD_COLD_READER;
    if (cold && cold->active) {
        cold->text = (context->page.fields & FIELD_COLD_READER) && (context->page.fields & FIELD_TEXT);
        if (cold->text || cold->choices.count)
            put(out, TEXT("document.body._log?.sample?.();"));
    }
    uint32_t flags = context->page.fields;
    if (!(flags & ~(FIELD_MIXED | FIELD_GENERAL)))
        return true;
    context->page.fields |= FIELD_ACTIVE;
    bool reads = web_field_readers(&context->page);
    put(out, TEXT("const $field=(r=>{"));
    if (flags & FIELD_COLD_READER)
        put(out, TEXT("if(r._ime){r._ime.abort();delete r._ime;r.oninput=null;}"));
    bool single = (flags & FIELD_COLD_READER) && (flags & FIELD_TEXT)
                  && !(flags & (FIELD_MIXED | FIELD_AREA | FIELD_CALENDAR | FIELD_CHANGE | FIELD_EDITABLE));
    TRY(text_support(flags, out, error));
    struct slice blocked = web_inert_blocks(context, TEXT("n"));
    if (single)
        TRY(single_line(flags, context->plan->router.some, blocked, out, error));
    else {
        if (flags & FIELD_MODEL)
            writer(flags, out);
        else if (reads)
            put(out, TEXT("function controlRepair(){}"));
        if (reads)
            TRY(readers(flags, blocked, out, error));
        if (flags & (FIELD_TEXT | FIELD_EDITABLE))
            TRY(editor(flags, out, error));
    }
    if (reads) {
        if (flags & FIELD_ROW)
            row_edits(out);
        put(out, TEXT("let early=[];function bind(n){if(n._editor)return;n._control=2;"));
        if (flags & FIELD_CALENDAR) {
            if (flags & FIELD_TEXT)
                put(out, TEXT("if(/^(date|time)/.test(n.type))"));
            put(out, TEXT("{n._editor=true;"));
            if (flags & FIELD_KEYS)
                put(out, TEXT("controlKeys(n);"));
            put(out, TEXT("n.oninput=e=>controlRun(n,e,n._input);}"));
            if (flags & FIELD_TEXT)
                put(out, TEXT("else "));
        }
        if (flags & FIELD_TEXT)
            put(out, TEXT("controlEditor(n);"));
        put(out, TEXT("if(early&&n.isConnected&&(n.composing||n.value!==n.defaultValue)){"
                      "n._hold=true;early.push([n,controlRead(n)]);}}"
                      "function activate(){"));
        if (flags & FIELD_ROW)
            put(out, TEXT("restoreRows();"));
        put(out, TEXT("const pending=early,active=document.activeElement;early=null;"
                      "pending.sort(([a],[b])=>(a===active)-(b===active));"));
        if (cold && cold->text)
            web_cold_drain(&context->page, single, out);
        put(out, flags & FIELD_ROW ? TEXT("for(const [n,p,fromRow]of pending){")
                                   : TEXT("for(const [n,p]of pending){"));
        put(out, TEXT("if(n._retired||!r.contains(n))continue;"));
        if (cold && cold->text)
            put(out, TEXT("if(n._delivered){delete n._delivered;continue;}"));
        put(out, TEXT("n._hold=false;if(n.matches(':disabled')||"));
        put(out, blocked);
        put(out, TEXT("||p.value===n.model||"));
        if (flags & FIELD_ROW)
            put(out, TEXT("!fromRow&&"));
        put(out, TEXT("p.value===n.defaultValue){if(n.composing)n._heard=p.value;controlRepair(n);continue;}"));
        if (single)
            put(out, TEXT("if(n===active)textHold(n,p);textEarly(n,p,n._input);"));
        else {
            if (flags & FIELD_START)
                put(out, TEXT("n._begin?.();"));
            if (flags & FIELD_INPUT)
                put(out, TEXT("if(n._input)controlRun(n,{type:'input'},n._input,p);"));
            if (flags & FIELD_CHANGE)
                put(out, TEXT("if(n._change){if(n!==active)controlRun(n,{type:'change'},n._change,p);"
                              "else if(!n._input){p.edit=n._edit=(n._edit||0)+1;controlOffer(n,p);}}"));
        }
        put(out, TEXT("}}"));
    }
    composition(flags, out);
    struct slice targets = TEXT("input,select,textarea");
    if (reads && context->plan->router.some) {
        EACH (node, context->plan->nodes) {
            if (web_editor_site(context->plan, node)) {
                targets = TEXT("input,select,textarea,[data-exact-editor]");
                break;
            }
        }
    }
    if (reads && (flags & FIELD_MODEL) && context->route_history && !web_embedded_routes(context))
        TRY(history_fields(flags, targets, out, error));
    put(out, TEXT("return{"));
    if (web_field_offers(&context->page) && context->plan->router.some)
        put_format(out, "cover(node){{function end(n){{if(n._offer){{controlRetire(n);controlRepair(n)}}}}"
                        "end(node);for(const n of node.querySelectorAll('{}'))end(n)}},", targets);
    if (flags & FIELD_ROW)
        put(out, TEXT("row,"));
    if (flags & FIELD_MODEL)
        put(out, TEXT("publish:controlPublish,"));
    if (flags & FIELD_EDITABLE)
        put(out, TEXT("edit(n){n._control=2;n.model=n.defaultValue;controlEditor(n)},"));
    if (flags & FIELD_INPUT)
        put(out, TEXT("input(n,run){n._input=run;bind(n)},"));
    if (flags & FIELD_CHANGE)
        put(out, TEXT("change(n,run){n._change=run;bind(n);n.addEventListener('change',e=>controlRun(n,e,run))},"));
    if (reads)
        put(out, TEXT("activate,"));
    if (flags & FIELD_START)
        put(out, TEXT("start:compositionStart,"));
    if (flags & FIELD_END)
        put(out, TEXT("end:compositionEnd,"));
    put(out, TEXT("}})(document.body);"));
    return true;
}

void web_field_activate(const struct web_page *page, struct builder *out) {
    if (page->fields & (FIELD_INPUT | FIELD_CHANGE))
        put(out, TEXT("$field.activate();"));
    if (page->cold && page->cold->active && !page->cold->text)
        web_cold_drain(page, false, out);
}
