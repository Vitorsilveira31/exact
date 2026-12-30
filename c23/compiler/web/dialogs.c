// web/src/styles.rs, commands.rs, idref.rs and events.rs
#include "dialogs.h"
#include "choices.h"
#include "emit-expr.h"
#include "keyframes.h"
#include "list-window.h"

void web_dialog_node(struct web_projection *context, uint32_t site, struct slice tag, struct slice role) {
    if (!slice_is(tag, "dialog"))
        return;
    struct web_dialogs *dialogs = &context->page.dialogs;
    struct builder *css = &context->page.look_css;
    if (!dialogs->alert && slice_is(role, "alertdialog")) {
        static const char alert[] = {
#embed "../../../web/src/alert.css"
        };
        struct slice sheet = {alert, sizeof alert}, comment, rules;
        if (slice_split_once(sheet, TEXT("*/"), &comment, &rules))
            sheet = rules;
        put(css, slice_replace(sheet, TEXT("\n"), TEXT("")));
        dialogs->alert = true;
    }
    if (dialogs->hidden)
        return;
    const struct nodes_row *node = &context->plan->nodes.at[site];
    EACH (binding, sites_node_bindings(context->plan, node)) {
        if (binding->written
            && (bindings_row_is_style(*binding, GENERATED_STYLE_ID_DISPLAY)
                || bindings_row_is_style(*binding, GENERATED_STYLE_ID_LINE_CLAMP))) {
            put(css, TEXT("dialog:not([open],:popover-open){display:none!important}"));
            dialogs->hidden = true;
            break;
        }
    }
}

static struct slice command_name(const struct plan *plan, struct bytecode_instruction op) {
    return plan_str(plan, (struct str_id){(uint32_t)op.args.at[0]});
}

bool web_dialog_command(struct web_projection *context, struct bytecode_instruction command) {
    return slice_in(command_name(context->plan, command), "showModal", "close", "preventDefault",
                    "stopPropagation");
}

// The same action can run under several events. A command inert on close can cancel a press.
static bool accepts(enum event_kind event, bool prevent) {
    switch (event) {
    case EVENT_KIND_KEY:
    case EVENT_KIND_KEYUP:
    case EVENT_KIND_KEYCAPTURE:
    case EVENT_KIND_CONTEXTMENU:
    case EVENT_KIND_PRESS:
    case EVENT_KIND_POINTERDOWN:
    case EVENT_KIND_POINTERUP:
    case EVENT_KIND_POINTERCANCEL:
    case EVENT_KIND_POINTERMOVE:
    case EVENT_KIND_HOVER:
    case EVENT_KIND_FOCUS:
    case EVENT_KIND_BLUR:
    case EVENT_KIND_FOCUSIN:
    case EVENT_KIND_FOCUSOUT:
    case EVENT_KIND_SCROLL:
    case EVENT_KIND_CLOSE:
    case EVENT_KIND_TOGGLE:
    case EVENT_KIND_COPY:
    case EVENT_KIND_PASTE:
        return true;
    case EVENT_KIND_WHEEL:
    case EVENT_KIND_CANCEL:
    case EVENT_KIND_BEFOREUNLOAD:
    case EVENT_KIND_BEFOREINPUT:
        return prevent;
    default:
        return false;
    }
}

bool web_dialog_listener(struct web_projection *context, const struct handlers_row *handler, uint32_t node,
                         struct builder *out, bool *handled, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!accepts(handler->event, false)) {
        struct plan_code body = plan_action(plan, handler->action)->body;
        EACH (step, bytecode_instructions(plan_code(plan, body))) {
            if (!step->ok || step->value.op != OPCODE_COMMAND)
                continue;
            struct slice name = command_name(plan, step->value);
            if (slice_in(name, "preventDefault", "stopPropagation")
                && !accepts(handler->event, slice_is(name, "preventDefault"))) {
                *error = format("browser Command {} needs its declared web lowering; use a supported "
                                "browser command",
                                name);
                return false;
            }
        }
    }
    *handled = queries_closes_bound_dialog(plan, handler);
    if (*handled) {
        context->page.dialogs.bound = true;
        put_format(out, "boundClose(n{},e=>{{", node);
    }
    return true;
}

// Resolve text before emitting JavaScript. A prop belongs to the caller of its component,
// so its argument must be read one frame out even when a row surrounds the handler.
static bool constant_text(const struct plan *plan, const struct web_scope *scope, struct plan_code code,
                          const struct handlers_row *handler, struct builder *text, uint32_t depth) {
    if (depth > MAX_CALL_DEPTH)
        return false;
    uint32_t count = 0;
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            return false;
        uint32_t id = (uint32_t)step->value.args.at[0];
        switch (step->value.op) {
        case OPCODE_STR:
            put(text, plan_str(plan, (struct str_id){id}));
            count++;
            break;
        case OPCODE_LOAD_DERIVE: {
            struct u32_u32_pair_option prop = plan_component_prop(plan, id);
            if (!prop.some) {
                TRY(constant_text(plan, scope, plan_derive(plan, id)->body, nullptr, text, depth + 1));
                count++;
                break;
            }
            const struct web_scope *frame = scope;
            while (
                frame
                && (frame->region.some || plan_component_use(plan, frame->use_id)->def != prop.value.first))
                frame = frame->caller;
            if (!frame)
                return false;
            const struct component_uses_row *use = plan_component_use(plan, frame->use_id);
            if (prop.value.second >= use->args.len)
                return false;
            struct plan_code arg = plan_arg(plan, use->args.start + prop.value.second)->expr;
            TRY(constant_text(plan, frame->caller, arg, nullptr, text, depth + 1));
            count++;
            break;
        }
        case OPCODE_LOAD_PARAM: {
            // Inlined components bind their props as the handler's leading arguments.
            if (!handler || id >= handler->args.len)
                return false;
            struct plan_code arg = plan_arg(plan, handler->args.start + id)->expr;
            TRY(constant_text(plan, scope, arg, nullptr, text, depth + 1));
            count++;
            break;
        }
        case OPCODE_CALL:
            if (!count || id != STDLIB_TO_STRING)
                return false;
            break;
        case OPCODE_CONCAT:
            if (count < 2)
                return false;
            count--;
            break;
        case OPCODE_RETURN:
            return count == 1;
        default:
            return false;
        }
    }
    return count == 1;
}

static bool constant_id(const struct plan *plan, const struct web_scope *scope, struct plan_code code,
                        struct builder *text) {
    return constant_text(plan, scope, code, nullptr, text, 0);
}

static const struct bindings_row *property(const struct plan *plan, const struct nodes_row *node,
                                           enum generated_prop_id id) {
    for (uint32_t i = node->bindings.len; i-- > 0;) {
        const struct bindings_row *binding = &plan->bindings.at[node->bindings.start + i];
        if (bindings_row_is_prop(*binding, id))
            return binding;
    }
    return nullptr;
}

static struct slice alert_id(const struct web_projection *context, uint32_t site) {
    struct builder id = {};
    put_format(&id, "_exact_alert_{}", site);
    // The first row keeps the fragment id. Include outer rows for nested repetitions.
    uint32_t depth = 0;
    for (const struct web_scope *scope = context->scope; scope; scope = scope->caller) {
        if (!scope->region.some || plan_region(context->plan, scope->region.value)->kind != REGION_KIND_EACH)
            continue;
        if (scope->index)
            put_format(&id, "@{}-{}", depth, scope->index);
        depth++;
    }
    return built(&id);
}

bool web_dialog_check(struct web_projection *context, uint32_t site, struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    if (!context->page.hidden)
        context->page.dialogs.view++;
    struct builder *markup = &context->page.markup;
    const struct bindings_row *id = property(plan, node, GENERATED_PROP_ID_ID);
    if (id) {
        struct builder text = {};
        struct slice_option literal = bindings_row_direct_text(*id, plan);
        if (!literal.some)
            constant_id(plan, context->scope, id->expr, &text);
        if (slice_starts(literal.some ? literal.value : built(&text), TEXT("_exact_alert_"))) {
            *error = TEXT("An id beginning with `_exact_alert_` is reserved for alert titles and messages");
            return false;
        }
    }
    const struct bindings_row *marker = property(plan, node, GENERATED_PROP_ID_ALERT_PART);
    if (marker) {
        struct slice_option part = bindings_row_direct_text(*marker, plan);
        if (!part.some) {
            *error = TEXT("alertPart needs a compiler literal");
            return false;
        }
        if (!id && !slice_is(part.value, "actions"))
            web_attribute(markup, TEXT("id"), alert_id(context, site));
    }
    const struct bindings_row *role_binding = property(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    if (!role_binding)
        return true;
    struct slice_option role = bindings_row_direct_text(*role_binding, plan);
    if (!role.some || !slice_is(role.value, "alertdialog"))
        return true;
    struct schedule_group children = {.kind = SCHEDULE_GROUP_NODE, .node = site};
    struct u32_option title = {}, message = {};
    EACH (entry, topology_children(context->tree, children)) {
        struct schedule_site child = packed_site_unpack(*entry);
        if (child.kind != SCHEDULE_SITE_NODE)
            continue;
        const struct nodes_row *row = &plan->nodes.at[child.node];
        struct slice_option part = sites_literal_text(plan, row, GENERATED_PROP_ID_ALERT_PART);
        if (!part.some || !slice_in(part.value, "title", "message"))
            continue;
        bool heading = slice_is(part.value, "title");
        struct u32_option *seen = heading ? &title : &message;
        if (seen->some) {
            *error = format("alert {} has duplicate {} sites [{}, {}]; keep one marked part", site,
                            part.value, seen->value, child.node);
            return false;
        }
        *seen = (struct u32_option){true, child.node};
        const struct bindings_row *label = property(plan, row, GENERATED_PROP_ID_ID);
        struct builder text = {};
        if (label && !constant_id(plan, context->scope, label->expr, &text)) {
            *error = TEXT("alert title id is not constant; give the title a constant id");
            return false;
        }
        web_attribute(markup, heading ? TEXT("aria-labelledby") : TEXT("aria-describedby"),
                      label ? built(&text) : alert_id(context, child.node));
    }
    return true;
}

static bool names_target(struct web_projection *context, const struct nodes_row *node, struct slice id) {
    const struct plan *plan = context->plan;
    const struct bindings_row *binding = property(plan, node, GENERATED_PROP_ID_ID);
    if (!binding)
        return false;
    struct slice_option direct = bindings_row_direct_text(*binding, plan);
    if (direct.some)
        return slice_equal(direct.value, id);
    struct builder text = {};
    if (constant_id(plan, context->scope, binding->expr, &text))
        return slice_equal(built(&text), id);
    struct plan_value_list choices = {};
    if (!web_finite_choices(plan, binding->expr, &choices))
        return false;
    EACH (value, choices)
        if (value->kind == PLAN_VALUE_STR && slice_equal(value->str, id))
            return true;
    return false;
}

static bool repeated(const struct web_projection *context) {
    if (!context->scope)
        return false;
    const struct json *mounted =
        context->manifest ? json_get(&context->manifest->json, TEXT("web_mounted_references")) : nullptr;
    if (mounted && mounted->kind == JSON_BOOL && mounted->boolean)
        return false;
    for (const struct web_scope *f = context->scope; f; f = f->caller)
        if (f->region.some && plan_region(context->plan, f->region.value)->kind == REGION_KIND_EACH)
            return true;
    return false;
}

static struct u32_option owner(struct web_projection *context, uint32_t site, bool reference,
                               struct slice id) {
    const struct plan *plan = context->plan;
    const struct nodes_row *row = plan->nodes.at + site;
    if (reference)
        while (row->parent.some && !sites_dialog_block(plan, row))
            row = plan->nodes.at + row->parent.value;
    if (!sites_dialog_block(plan, row))
        return (struct u32_option){};
    const struct bindings_row *binding = property(plan, row, GENERATED_PROP_ID_ID);
    struct builder name = {};
    if (!binding || !constant_id(plan, context->scope, binding->expr, &name)
        || !slice_equal(built(&name), id))
        return (struct u32_option){};
    return (struct u32_option){true, (uint32_t)(row - plan->nodes.at)};
}

// The initial document precedes the keyed row factories. Its buttons must already
// refer to the dialog in their own row, including when the script never runs.
bool web_dialog_attribute(struct web_projection *context, uint32_t site, enum generated_prop_id prop,
                          struct slice name) {
    if (!repeated(context))
        return false;
    bool reference = prop == GENERATED_PROP_ID_COMMANDFOR;
    struct u32_option target = owner(context, site, reference, name);
    if (!target.some)
        return false;
    struct web_dialogs *dialogs = &context->page.dialogs;
    if (context->page.hidden)
        return false;
    if (!dialogs->cold_ids)
        dialogs->cold_ids = NEW(struct u32_u32_map);
    if (!reference)
        u32_u32_map_put(dialogs->cold_ids, target.value, dialogs->view);
    const uint32_t *view = u32_u32_map_get(*dialogs->cold_ids, target.value);
    if (!view)
        return false;
    web_attribute(&context->page.markup, reference ? TEXT("commandfor") : TEXT("id"),
                  format("{}@{}", name, *view));
    return true;
}

static bool instance_id(struct web_projection *context, uint32_t site, struct slice id, struct builder *out,
                        struct slice *error) {
    TRY(web_emit_value(plan_value_str(format("{}@{}:", id, site)), out, error));
    put(out, TEXT("+encodeURIComponent(JSON.stringify(["));
    struct slice_list keys = {};
    const struct web_scope *saved = context->scope;
    for (const struct web_scope *f = saved; f; f = f->caller) {
        if (!f->region.some)
            continue;
        const struct regions_row *region = plan_region(context->plan, f->region.value);
        if (region->kind != REGION_KIND_EACH)
            continue;
        if (f->item_js.length && !web_window_region(context->plan, region).active) {
            context->page.row_keys = true;
            PUSH(&keys, format("$rowKey{}", f->item_js));
            continue;
        }
        struct builder key = {};
        context->scope = f;
        bool ok = web_emit_expr(context, region->key, &key, error);
        context->scope = saved;
        if (!ok)
            return false;
        struct slice ordinal = f->index_js.length ? f->index_js : format("{}", f->index);
        PUSH(&keys, format("JSON.stringify({})+':'+{}", built(&key), ordinal));
    }
    for (size_t i = keys.count; i-- > 0;)
        put_format(out, "{},", keys.at[i]);
    put(out, TEXT("]))"));
    return true;
}

bool web_dialog_binding(struct web_projection *context, uint32_t site, uint32_t node,
                        const struct bindings_row *binding, struct slice guard, struct builder *values,
                        struct builder *updates, bool *handled, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!repeated(context))
        return true;
    bool reference = binding->id == GENERATED_PROP_ID_COMMANDFOR;
    struct builder name = {};
    if (!constant_id(plan, context->scope, binding->expr, &name))
        return true;
    struct u32_option target = owner(context, site, reference, built(&name));
    if (!target.some)
        return true;
    put_format(values, "const dialogId{}=", node);
    if (guard.length)
        put_format(values, "{}?", guard);
    TRY(instance_id(context, target.value, built(&name), values, error));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    if (guard.length)
        put_format(updates, "if({})", guard);
    put_format(updates, "n{}.setAttribute('{}',dialogId{});", node,
               reference ? TEXT("commandfor") : TEXT("id"), node);
    *handled = true;
    return true;
}

static const struct nodes_row *handler_site(const struct plan *plan, uint32_t key) {
    EACH (node, plan->nodes)
        if (key > node->handlers.start && key - node->handlers.start <= node->handlers.len)
            return node;
    return nullptr;
}

static bool same_copy(const struct web_projection *context, const struct nodes_row *source,
                      const struct nodes_row *target) {
    if (!source || !context->sites || context->sites->nodes.count != context->plan->nodes.count)
        return true;
    const struct node_site *sites = context->sites->nodes.at;
    return sites[source - context->plan->nodes.at].instance
           == sites[target - context->plan->nodes.at].instance;
}

// A scoped opening must survive the writes in the very turn that requests it.
static bool removes_dialog(const struct plan *plan, const struct handlers_row *handler,
                           struct u32_option arm) {
    struct u32_set writes = {};
    EACH (step, bytecode_instructions(plan_code(plan, plan_action(plan, handler->action)->body)))
        if (step->ok && step->value.op == OPCODE_STORE_SLOT)
            u32_set_add(&writes, (uint32_t)step->value.args.at[0]);
    while (writes.count && arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        struct plan_code inputs[] = {region->subject, region->key};
        for (size_t i = 0; i < 2; ++i)
            EACH (step, bytecode_input_instructions(plan, plan_code(plan, inputs[i])))
                if (step->ok && step->value.op == OPCODE_LOAD_SLOT
                    && u32_set_has(writes, (uint32_t)step->value.args.at[0]))
                    return true;
        arm = region->arm;
    }
    return false;
}

static bool target(struct web_projection *context, struct slice name, struct plan_code arg,
                   struct builder *js, struct slice *error) {
    const struct plan *plan = context->plan;
    struct builder text = {};
    uint32_t key = context->page.dialogs.handler;
    const struct handlers_row *handler = key ? plan_handler(plan, key - 1) : nullptr;
    if (!constant_text(plan, context->scope, arg, handler, &text, 0)) {
        *error = format("browser Command {} needs a constant target id. Pass a literal id or a "
                        "component prop that expands to one.",
                        name);
        return false;
    }
    struct slice id = built(&text);
    TRY(web_emit_value(plan_value_str(id), js, error));
    struct slice argument = built(js);
    const struct nodes_row *source = key ? handler_site(plan, key) : nullptr;
    const struct nodes_row *found = nullptr;
    bool foreign = false, other_tag = false;
    EACH (node, plan->nodes) {
        if (!names_target(context, node, id))
            continue;
        if (!sites_dialog_block(plan, node)) {
            other_tag = true;
            continue;
        }
        if (!same_copy(context, source, node)) {
            foreign = true;
            continue;
        }
        if (found) {
            if (!context->sites && found->arm.some && node->arm.some && node->arm.value != found->arm.value) {
                *error = format("browser Command {} target {} is shared by more than one dialog copy. "
                                "Give each copy a distinct id.",
                                name, argument);
                return false;
            }
            *error = format("browser Command {} target {} is declared by more than one dialog in this "
                            "copy. For alternate layouts, put the conditional inside one dialog. If the "
                            "dialogs can appear together, give each a distinct id.",
                            name, argument);
            return false;
        }
        found = node;
    }
    if ((!found && foreign)
        || (found && found->arm.some
            && (!source || !source->arm.some || source->arm.value != found->arm.value))) {
        *error = format("browser Command {} target {} is outside the handler's dialog copy. "
                        "Put the button in the dialog's component, row and conditional arm. "
                        "You can pass the action down to the wrapper as a prop. "
                        "To resolve references app-wide after the turn commits, "
                        "set \"web_mounted_references\": true in app.json.",
                        name, argument);
        return false;
    }
    if (!found && !other_tag) {
        *error = format("browser Command {} target {} needs a matching dialog. Declare a dialog "
                        "with that constant id.",
                        name, argument);
        return false;
    }
    if (!found) {
        *error = format("browser Command {} target {} must name a dialog. Give that id to a dialog.", name,
                        argument);
        return false;
    }
    bool rows = found->arm.some && repeated(context);
    if (foreign && !rows) {
        *error = format("browser Command {} target {} is shared by more than one dialog copy. "
                        "Give each copy a distinct id.",
                        name, argument);
        return false;
    }
    if (other_tag && !rows) {
        *error =
            format("id reference {} constant id is declared more than once; give every target a distinct id",
                   argument);
        return false;
    }
    if (found->arm.some) {
        if (!slice_is(name, "close") && removes_dialog(plan, handler, found->arm)) {
            *error = format("browser Command {} target {} may be removed by this handler. "
                            "Keep its arm and row unchanged while opening it.",
                            name, argument);
            return false;
        }
        context->page.dialogs.ordered = true;
        if (rows) {
            *js = (struct builder){};
            TRY(instance_id(context, (uint32_t)(found - plan->nodes.at), id, js, error));
        }
    }
    return true;
}

bool web_emit_dialog_command(struct web_projection *context, struct plan_code code, uint32_t start,
                             uint32_t end, uint32_t locals, struct bytecode_instruction command,
                             struct builder *out, struct slice *error) {
    struct web_dialogs *dialogs = &context->page.dialogs;
    struct slice name = command_name(context->plan, command);
    if (slice_in(name, "preventDefault", "stopPropagation")) {
        if (command.args.at[1] || start != end) {
            *error = format("browser Command {} takes no arguments", name);
            return false;
        }
        dialogs->ordered = true;
        dialogs->pending_prevent |= slice_is(name, "preventDefault");
        dialogs->pending_stop |= slice_is(name, "stopPropagation");
        put_format(out, "w.{}=true;", name);
        return true;
    }
    if (command.args.at[1] != 1 || start == end) {
        *error = format("browser Command {} needs one target id", name);
        return false;
    }
    const struct json *mounted = json_get(&context->manifest->json, TEXT("web_mounted_references"));
    dialogs->mounted = mounted && mounted->kind == JSON_BOOL && mounted->boolean;
    struct builder argument = {};
    if (dialogs->mounted)
        TRY(web_emit_range_locals(context, code, start, end, locals, &argument, error));
    else
        TRY(target(context, name, (struct plan_code){code.offset + start, end - start}, &argument, error));
    bool close = slice_is(name, "close");
    dialogs->commands = true;
    dialogs->closing |= close;
    dialogs->ordered |= close || dialogs->mounted;
    dialogs->pending = true;
    put_format(out,
               "(w.dialogs?"
               "?=[]).push([{},{}]);",
               built(&argument), close ? 0 : 1);
    return true;
}

void web_dialog_commit(struct web_projection *context, struct builder *out) {
    if (context->page.dialogs.pending)
        put(out, TEXT("withDialogs(w.dialogs,()=>{"));
}

void web_dialog_finish(struct web_projection *context, struct builder *out) {
    struct web_dialogs *dialogs = &context->page.dialogs;
    if (dialogs->pending)
        put(out, TEXT("});"));
    if (dialogs->pending_prevent)
        put(out, TEXT("if(w.preventDefault)e?.preventDefault();"));
    if (dialogs->pending_stop)
        put(out, TEXT("if(w.stopPropagation)e?.stopPropagation();"));
    dialogs->pending = dialogs->pending_prevent = dialogs->pending_stop = false;
}

void web_dialog_enter(struct web_projection *context, struct builder *out) {
    const struct web_dialogs *dialogs = &context->page.dialogs;
    if (dialogs->commands && !dialogs->ordered)
        put(out, TEXT("if(dialogBusy){dialogBusy.push(run);return}"));
}

static bool has_popovers(const struct plan *plan) {
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_POPOVER))
            return true;
    return false;
}

// A failed showModal turn must restore the order and invokers of auto and hint popovers.
static void popover_stack(struct builder *out) {
    put(out, TEXT("const pStack=new Map();document.addEventListener('beforetoggle',e=>{"
                  "const t=e.target;if(!t?.popover||t.popover==='manual')return;pStack.delete(t);"
                  "if(e.newState==='open'){pStack.set(t,e.source??null);queueMicrotask(()=>{"
                  "if(!t.isConnected||!t.matches(':popover-open'))pStack.delete(t)})}},true);"
                  "function savePopovers(){const p=new Map(pStack);"
                  "for(const q of document.querySelectorAll('[popover]:popover-open'))"
                  "if(q.popover!=='manual'&&!p.has(q))p.set(q,undefined);"
                  "return [...p].filter(([q])=>q.isConnected&&q.matches(':popover-open'))"
                  ".sort(([a],[b])=>(a.popover==='hint')-(b.popover==='hint'))}"
                  "function restorePopovers(p){let prev;for(const [q,s]of p)try{"
                  "if(q.isConnected&&!q.matches(':popover-open')){"
                  "const source=s===null?null:s?.isConnected?s:prev;"
                  "if(source?.isConnected)q.showPopover({source});else q.showPopover()}"
                  "if(q.isConnected&&q.matches(':popover-open')&&q.popover!=='hint')prev=q}catch{}}"));
}

// Opening a modal moves focus. Handlers reached by that move run after the accepted view.
static void transaction(const struct plan *plan, bool exits, struct builder *out) {
    bool popovers = has_popovers(plan);
    if (popovers)
        popover_stack(out);
    put(out, TEXT("let dialogBusy=0;function withDialogs(queue,paintView){"
                  "if(!queue)return paintView();const nodes=prepareDialogs(queue),opened=[],"
                  "focused=document.activeElement;"));
    if (popovers)
        put(out, TEXT("const popovers=savePopovers();"));
    put(out, TEXT("dialogBusy=[];try{"));
    if (exits)
        put(out, TEXT("for(const [n]of nodes)n.dispatchEvent(new Event('exact-open'));"));
    put(out, TEXT("for(const [n]of nodes)if(!n.matches(':modal')){"
                  "if(!n.open)opened.push(n);n.showModal()}paintView();"
                  "const top=opened.findLast(n=>n.open);if(top)try{reconcileDialog(top)}catch{}"
                  "for(const run of dialogBusy)queueMicrotask(()=>turn(run))"
                  "}catch(error){for(const n of opened.reverse())if(n.open)try{n.close()}catch{}"));
    if (popovers)
        put(out, TEXT("restorePopovers(popovers);"));
    put(out, TEXT("if(focused?.isConnected&&document.activeElement!==focused)"
                  "try{focused.focus({preventScroll:true})}catch{}throw error}finally{dialogBusy=0}}"
                  "function reconcileDialog(n){const focus=c=>{if(document.activeElement!==c)"
                  "try{c.focus({preventScroll:true})}catch{}return document.activeElement===c};"
                  "if(n.hasAttribute('autofocus')&&focus(n))return;"
                  "const seq=[...n.querySelectorAll(':is(input:not([type=hidden]),button,select,textarea,"
                  "a[href],area[href],iframe,audio[controls],video[controls],summary,"
                  "[contenteditable]:not([contenteditable=\"false\"]),[tabindex]):not(:disabled)')]"
                  ".filter(c=>!(parseInt(c.getAttribute('tabindex'),10)<0));"
                  "for(const c of [...n.querySelectorAll('[autofocus]:not(:disabled)'),...seq])"
                  "if(!n.contains(c.closest('[inert]'))&&focus(c))return;focus(n)}"));
}

void web_dialog_runtime(struct web_projection *context, struct builder *out) {
    const struct web_dialogs *dialogs = &context->page.dialogs;
    if (dialogs->bound) {
        static const char close_listener[] = {
#embed "../../../web/src/dialog-close.js"
        };
        put(out, TEXT("function boundClose(n,run){"));
        put(out, (struct slice){close_listener, sizeof close_listener});
        put_byte(out, '}');
    }
    if (!dialogs->commands)
        return;
    put(out, TEXT("function prepareDialogs(queue=[]){return queue.map(([id,open])=>{"
                  "const n=document.getElementById(id);"));
    if (dialogs->mounted)
        put(out, TEXT("if(!(n instanceof HTMLDialogElement)||n.matches(':popover-open')"
                      "||[...document.querySelectorAll('[id]')].some(x=>x!==n&&x.id===id))return [];"));
    else
        put(out, TEXT("if(!(n instanceof HTMLDialogElement)||n.matches(':popover-open'))"
                      "throw Error((open?'showModal':'close')+' target '+id+' needs a live dialog');"));
    put(out, TEXT("return [n,open]})}"));
    bool exits = web_closes_dialogs(context);
    if (!dialogs->ordered) {
        transaction(context->plan, exits, out);
        return;
    }
    put(out, TEXT("function withDialogs(queue,paintView){"));
    if (dialogs->mounted)
        put(out, TEXT("paintView();const targets=prepareDialogs(queue);"));
    else
        put(out, TEXT("const targets=prepareDialogs(queue);paintView();"));
    put(out, TEXT("for(const [n,open] of targets){if(!n?.isConnected)continue;"));
    if (exits)
        put(out, TEXT("if(open)n.dispatchEvent(new Event('exact-open'));"));
    put(out, TEXT("if(open&&!n.open)n.showModal();"));
    if (dialogs->closing)
        put(out, exits ? TEXT("else if(!open&&n.open&&n.dispatchEvent(new Event('exact-close',"
                              "{cancelable:true})))n.close();")
                       : TEXT("else if(!open&&n.open)n.close();"));
    put(out, TEXT("}}"));
}
