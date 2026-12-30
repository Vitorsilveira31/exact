// web/src/modules.rs, dataset.rs and events.rs
#include "module-views.h"
#include "actions.h"
#include "emit-expr.h"
#include "local-modules.h"
#include "modules.h"

struct slice_option web_native_view_tag(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_NATIVE_VIEW)
        return (struct slice_option){};
    EACH (binding, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME))
            continue;
        auto code = bytecode_instructions_of(plan_code_at(plan, binding->expr));
        if (code.count == 2 && code.at[0].ok && code.at[1].ok && code.at[0].value.op == OPCODE_STR
            && code.at[1].value.op == OPCODE_RETURN) {
            uint64_t id = code.at[0].value.args.at[0];
            if (id < plan->strings.count)
                return (struct slice_option){true, plan->strings.at[id]};
        }
    }
    return (struct slice_option){};
}

struct slice_option web_view_tag(const struct web_projection *context, const struct nodes_row *node) {
    if (!web_modules_enabled(context))
        return (struct slice_option){};
    struct slice_option tag = web_native_view_tag(context->plan, node);
    if (tag.some && web_module_view(context, tag.value))
        return tag;
    return (struct slice_option){};
}

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool quote(struct builder *out, struct slice value, struct slice *error) {
    return web_emit_value(plan_value_str(value), out, error);
}

// A typed key carries the shape of its value. Restore the field names of positional records
// before the provider receives the JSON, including records inside options and lists.
static bool native_json(const struct json *schema, struct slice value, uint32_t depth, struct builder *out,
                        struct slice *error) {
    if (depth > 64 || !schema)
        return refuse(error, TEXT("invalid native prop schema"));
    if (schema->kind == JSON_UNSIGNED && !schema->whole) {
        put(out, value);
        return true;
    }
    const struct json *inner = json_get(schema, TEXT("o"));
    if (inner) {
        put_format(out, "({}==null?undefined:", value);
        TRY(native_json(inner, value, depth + 1, out, error));
        put_byte(out, ')');
        return true;
    }
    const struct json *item = json_get(schema, TEXT("l"));
    if (item) {
        put_format(out, "{}.map(x=>(", value);
        TRY(native_json(item, TEXT("x"), depth + 1, out, error));
        put(out, TEXT("))"));
        return true;
    }
    const struct json *fields = json_get(schema, TEXT("r"));
    if (!fields || fields->kind != JSON_ARRAY)
        return refuse(error, TEXT("invalid native prop schema"));
    put_byte(out, '{');
    EACH (field, fields->array) {
        const struct json *name = json_at(field, 0);
        if (!name || name->kind != JSON_STRING)
            return refuse(error, TEXT("missing native prop field"));
        uint32_t index = (uint32_t)(field - fields->array.at);
        if (index)
            put_byte(out, ',');
        put_byte(out, '[');
        TRY(quote(out, name->string, error));
        put(out, TEXT("]:"));
        TRY(native_json(json_at(field, 1), format("{}[{}]", value, index), depth + 1, out, error));
    }
    put_byte(out, '}');
    return true;
}

static bool typed_prop(struct builder *out, const struct json *key, struct slice js, struct slice *error) {
    if (key->array.count != 2)
        return refuse(error, TEXT("invalid native prop key"));
    const struct json *name = json_at(key, 0);
    const struct json *shape = json_at(key, 1);
    if (name->kind != JSON_STRING)
        return refuse(error, TEXT("missing native prop name"));
    if (shape->kind != JSON_STRING)
        return refuse(error, TEXT("missing native prop schema"));
    struct json schema;
    TRY(json_parse(shape->string, &schema, error));
    put(out, TEXT("...(v=>v==null?{}:{["));
    TRY(quote(out, name->string, error));
    put(out, TEXT("]:JSON.stringify("));
    TRY(native_json(&schema, TEXT("v"), 0, out, error));
    put_format(out, ")}})({})", js);
    return true;
}

bool web_module_view_props(struct slice_list pairs, struct slice *out, struct slice *error) {
    if (pairs.count % 2)
        return refuse(error, TEXT("dataset word and value arguments"));
    struct builder props = {};
    put(&props, TEXT("({"));
    for (uint32_t i = 0; i < pairs.count; i += 2) {
        struct slice key = pairs.at[i], value = pairs.at[i + 1];
        struct json parsed;
        // The emitter quotes a literal key as JSON. A typed key is a pair of JSON strings.
        if (!json_parse(key, &parsed, error) || (parsed.kind != JSON_STRING && parsed.kind != JSON_ARRAY))
            return refuse(error, TEXT("native view prop needs a literal name"));
        if (i)
            put_byte(&props, ',');
        if (parsed.kind == JSON_ARRAY) {
            TRY(typed_prop(&props, &parsed, value, error));
        } else {
            put_format(&props, "...((v)=>v===null?{{}}:{{[{}]:v}})($dataValue({},{}))", key, key, value);
        }
    }
    put(&props, TEXT("})"));
    *out = built(&props);
    return true;
}

static bool view_spec(struct web_projection *context, const struct nodes_row *node, struct slice tag,
                      struct builder *out, struct slice *error) {
    put_byte(out, '[');
    TRY(quote(out, tag, error));
    put_byte(out, ',');
    EACH (binding, sites_node_bindings(context->plan, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_NATIVE_VIEW_PROPS)) {
            TRY(web_emit_native_props(context, binding->expr, out, error));
            put_byte(out, ']');
            return true;
        }
    }
    put(out, TEXT("{}]"));
    return true;
}

bool web_module_view_node(struct web_projection *context, uint32_t site, uint32_t node,
                          struct builder *listeners, struct builder *values, struct builder *updates,
                          struct slice guard, bool *needed, struct slice *error) {
    const struct nodes_row *row = &context->plan->nodes.at[site];
    if (row->node_type != GENERATED_NODE_TYPE_NATIVE_VIEW)
        return true;
    struct slice_option tag = web_view_tag(context, row);
    if (!tag.some)
        return refuse(error, TEXT("a native module needs its own web implementation"));
    *needed = true;
    put_format(listeners, "n{}._modEvents={{}};", node);
    put_format(values, "const mv{}=", node);
    if (guard.length)
        put_format(values, "{}?", guard);
    TRY(view_spec(context, row, tag.value, values, error));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    if (guard.length)
        put_format(updates, "if(!mv{})$modUnmountView(n{});else ", node, node);
    put_format(updates, "$modMountView(n{},mv{});", node, node);
    return true;
}

static bool view_arguments(const struct plan *plan, const struct handlers_row *handler, uint32_t count,
                           struct builder *out, struct slice *error) {
    if (handler->event != EVENT_KIND_MESSAGE && handler->event != EVENT_KIND_HOVER)
        return web_carried(plan, handler, out, error);
    if (handler->args.len)
        put_byte(out, ',');
    if (handler->event == EVENT_KIND_MESSAGE && count == 1) {
        put(out, TEXT("e.data==null?'':String(e.data)"));
        return true;
    }
    if (handler->event == EVENT_KIND_HOVER && count <= 2) {
        put(out, TEXT("e.type==='pointerenter'"));
        if (count == 2) {
            static const char hover[] = {
#embed "../../../web/src/hover-box.js"
            };
            put(out, TEXT(",("));
            put(out, (struct slice){hover, sizeof hover});
            put(out, TEXT(")(e)"));
        }
        return true;
    }
    return refuse(error, TEXT("invalid native view event arguments"));
}

bool web_module_view_listener(struct web_projection *context, uint32_t node,
                              const struct handlers_row *handler, struct slice action, struct builder *out,
                              struct slice *error) {
    const struct plan *plan = context->plan;
    struct slice_args_range_pair_option event = plan_view_event(plan, handler);
    struct args_range bound = event.some ? event.value.second : handler->args;
    struct slice name =
        event.some ? format("exact:event:{}", event.value.first) : event_kind_name(handler->event);
    if (!event.some
        && !slice_in(name, "press", "change", "hover", "focus", "blur", "key", "submit", "load", "message"))
        return refuse(error, format("Unsupported native view event {}", name));
    struct builder press = {};
    put_format(&press, "e=>turn(s=>{}(s,[", action);
    for (uint32_t i = 0; i < bound.len; i++) {
        if (i)
            put_byte(&press, ',');
        TRY(web_emit_expr(context, plan_arg(plan, bound.start + i)->expr, &press, error));
    }
    uint32_t params = plan_action(plan, handler->action)->params.len;
    if (params < bound.len)
        return refuse(error, TEXT("excess handler arguments"));
    if (params > bound.len && event.some) {
        if (bound.len)
            put_byte(&press, ',');
        put(&press, TEXT("...e.args"));
    } else if (params > bound.len)
        TRY(view_arguments(plan, handler, params - bound.len, &press, error));
    put(&press, TEXT("],e))"));
    struct slice handler_js;
    TRY(web_local_handler(plan, handler, built(&press), &handler_js, error));
    put_format(out, "n{}._modEvents[", node);
    TRY(quote(out, name, error));
    put_format(out, "]={};", handler_js);
    return true;
}

struct slice web_module_view_helpers(void) {
    static const char data[] = {
#embed "../../../web/src/dataset.js"
    };
    struct slice data_value, rest;
    if (!slice_split_once((struct slice){data, sizeof data}, TEXT("\n"), &data_value, &rest))
        UNREACHABLE("missing dataset value helper");
    struct builder js = {};
    put(&js, data_value);
    put(&js,
        TEXT("function $modDispatch(node,name,payload){const h=node._modEvents?.[name];if(h){"
             "const args=h.moduleArgs?$modHost.decode(payload,h.moduleArgs,name):null;"
             "if(h.moduleArgs&&!args)return;h({args,target:node,key:payload,data:payload,value:payload,"
             "payload,"
             "type:name==='hover'?(payload?'pointerenter':'pointerleave'):name,"
             "preventDefault(){},stopPropagation(){}});}}"
             "function $modMountView(node,spec){if(!spec)return;const [tag,props]=spec;node._modSpec=spec;"
             "const emit=(n,p)=>$modDispatch(node,n,p);if($modHost){$modHost.mountView(node,tag,props,emit);}"
             "else{$modReady.then(h=>{if(!$modHidden&&node.isConnected&&node._modSpec)"
             "h.mountView(node,node._modSpec[0],node._modSpec[1],emit);},()=>{});}}"
             "function $modUnmountView(node){if(node._modSpec)delete node._modSpec;"
             "$modHost?.unmountView(node);if(node.children)for(const c of "
             "node.children)$modUnmountView(c);}"));
    // A keyed reorder removes and reinserts the same DOM element during one paint.
    put(&js, TEXT("new MutationObserver(rows=>{for(const row of rows)for(const n of row.removedNodes)"
                  "if(n.nodeType===1&&!n.isConnected)$modUnmountView(n)})"
                  ".observe(document,{childList:true,subtree:true});"));
    return built(&js);
}
