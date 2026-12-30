// web/src/sources.rs, sources_requests.rs and resource.rs
#include "resources.h"
#include "live-reads.h"
#include "streams.h"
#include "development.h"
#include "route-requests.h"
#include "account.h"
#include "app-esm.h"
#include "emit-expr.h"
#include "instances.h"
#include "viewport-pointer.h"
#include "host-sources.h"
#include "module-events.h"
#include "modules.h"
#include "world.h"
#include "../core-data/core-data.h"

bool web_resource_placeholder(const struct plan *plan, const struct resources_row *row, uint32_t ty,
                              struct plan_value *out) {
    if (row->reader || row->initial.len || row->placeholder.some)
        return false;
    if (row->placeholder_value.len) {
        struct plan_error error = {};
        return plan_value_from_bytes(plan_bytes(plan, row->placeholder_value), out, &error);
    }
    struct plan_value_option zero = core_data_zero(plan, ty);
    if (zero.some)
        *out = zero.value;
    return zero.some;
}

bool web_resource_initial(const struct plan *plan, uint32_t id, struct plan_value *out) {
    if (id >= plan->resources.count)
        return false;
    const struct resources_row *row = plan_resource(plan, id);
    if (web_host_source(plan_str(plan, row->source))) {
        struct web_watches watches = {};
        struct builder sample = {};
        struct slice error = {};
        return web_host_answer(plan, row, out, &sample, &watches, &error);
    }
    if (row->each.len || plan_pagination(plan, id)) {
        *out = plan_value_list((struct plan_value_list){});
        return true;
    }
    return web_resource_placeholder(plan, row, row->ty, out);
}

struct slice web_resource_current(const struct plan *plan, uint32_t id) {
    const struct resources_row *row = plan_resource(plan, id);
    struct slice source = plan_str(plan, row->source);
    if (plan_pagination(plan, id))
        return format("resources[{}].current", id);
    if (web_host_source(source))
        return format("(resources[{}].key!=null)", id);
    if (web_world_source(source))
        return TEXT("true");
    struct slice own = row->context ? format(".slice(0,-{})", row->context) : TEXT("");
    if (row->each.len)
        return format("(f=>f.entries(s).every(([k,p])=>f.members.get(k)?.answered==="
                      "JSON.stringify(f.args(s,p){})))(resources[{}])", own, id);
    return format("(r=>r.answered===JSON.stringify(r.args(s){}))(resources[{}])", own, id);
}

static bool refuse(struct slice *error, struct slice text) {
    *error = text;
    return false;
}

static void quote(struct builder *out, struct slice text) {
    struct slice error;
    web_emit_value(plan_value_str(text), out, &error);
}

static bool decode(const struct plan *plan, uint32_t ty, uint32_t depth, struct builder *out,
                   struct slice *error) {
    if (depth > 64)
        return refuse(error, TEXT("A shape nests deeper than 64"));
    const struct types_row *type = plan_type(plan, ty);
    switch (type->kind) {
    case TYPE_KIND_NUMBER:
        put(out, TEXT("$scalar(v,'number')"));
        break;
    case TYPE_KIND_BOOL:
        put(out, TEXT("$scalar(v,'boolean')"));
        break;
    case TYPE_KIND_STRING:
        if (!type->fields.len) {
            put(out, TEXT("$scalar(v,'string')"));
            break;
        }
        put(out, TEXT("$choice(v,["));
        for (uint32_t i = 0; i < type->fields.len; i++) {
            if (i)
                put_byte(out, ',');
            quote(out, plan_str(plan, plan_field(plan, type->fields.start + i)->name));
        }
        put(out, TEXT("])"));
        break;
    case TYPE_KIND_OPTION:
        if (!type->elem.some || plan_type(plan, type->elem.value)->kind == TYPE_KIND_OPTION)
            return refuse(error, TEXT("Wrap the inner option in a record"));
        put(out, TEXT("(v==null?null:"));
        TRY(decode(plan, type->elem.value, depth + 1, out, error));
        put_byte(out, ')');
        break;
    case TYPE_KIND_LIST: {
        struct u32_option limit = plan_list_maximum(plan, ty);
        put(out, TEXT("$array(v"));
        if (limit.some)
            put_format(out, ",{}", limit.value);
        put(out, TEXT(").map(v=>"));
        TRY(decode(plan, type->elem.value, depth + 1, out, error));
        put_byte(out, ')');
        break;
    }
    case TYPE_KIND_RECORD:
        put(out, TEXT("$record(v,["));
        for (uint32_t i = 0; i < type->fields.len; i++) {
            uint32_t index = type->fields.start + i;
            const struct fields_row *field = plan_field(plan, index);
            if (i)
                put_byte(out, ',');
            put_byte(out, '[');
            quote(out, plan_str(plan, field->name));
            put(out, TEXT(",v=>"));
            TRY(decode(plan, field->ty, depth + 1, out, error));
            const struct field_defaults_row *fallback = plan_default_for(plan, index);
            if (fallback) {
                struct plan_value_option value = plan_default_value(plan, fallback);
                if (!value.some)
                    return refuse(error, TEXT("Invalid field default"));
                put_byte(out, ',');
                TRY(web_emit_value(value.value, out, error));
            } else if (plan_type(plan, field->ty)->kind == TYPE_KIND_OPTION) {
                put(out, TEXT(",null"));
            }
            put_byte(out, ']');
        }
        put(out, TEXT("])"));
        break;
    case TYPE_KIND_UNIT:
        return refuse(error, TEXT("Declare a JSON response shape for this source"));
    }
    return true;
}

bool web_decoder(const struct plan *plan, const struct fetches_row *fetch, uint32_t ty,
                 struct builder *out, struct slice *error) {
    struct slice pointer = fetch ? plan_str(plan, fetch->pointer) : (struct slice){};
    put(out, TEXT("v=>"));
    if (!fetch && plan_type(plan, ty)->kind == TYPE_KIND_UNIT) {
        put(out, TEXT("null"));
        return true;
    }
    if (pointer.length)
        put(out, TEXT("(v=>"));
    TRY(decode(plan, ty, 0, out, error));
    if (pointer.length) {
        put(out, TEXT(")($pointer(v,"));
        quote(out, pointer);
        put(out, TEXT("))"));
    }
    return true;
}

static bool interpolate(struct slice text, struct slice_slice_pair_list params, bool url,
                        struct builder *out, struct slice *error) {
    struct slice before, after, key;
    while (slice_split_once(text, TEXT("{"), &before, &after)) {
        if (!slice_split_once(after, TEXT("}"), &key, &text))
            return refuse(error, TEXT("Missing source template closing brace"));
        if (slice_starts(key, TEXT("secret:")))
            return refuse(error, TEXT("Web refuses a source secret header. Send the request to a "
                                      "same-origin backend that adds the header"));
        uint32_t index = 0;
        while (index < params.count && !slice_equal(params.at[index].first, key))
            ++index;
        if (index == params.count)
            return refuse(error, format("Declare source template parameter {}", key));
        quote(out, before);
        put_format(out, "+{}(args[{}])+", url ? TEXT("$encode") : TEXT("String"), index);
    }
    quote(out, text);
    return true;
}

struct wire_field {
    struct slice name;
    uint32_t index, ty;
};
LIST(wire_fields, struct wire_field);

static int by_name(const void *a, const void *b) {
    return slice_order(&((const struct wire_field *)a)->name, &((const struct wire_field *)b)->name);
}

static bool encode(const struct plan *plan, uint32_t ty, struct slice value, uint32_t depth,
                   struct builder *out, struct slice *error);

// Serialize by name even for integer-like keys, preserving each argument's original position.
static bool encode_object(const struct plan *plan, struct wire_fields fields, struct slice value,
                          uint32_t depth, struct builder *out, struct slice *error) {
    SORT(&fields, by_name);
    put(out, TEXT("'{'"));
    EACH (field, fields) {
        struct builder name = {};
        if (field != fields.at)
            put_byte(&name, ',');
        value_quote_json(field->name, &name);
        put_byte(&name, ':');
        put_byte(out, '+');
        quote(out, built(&name));
        put_byte(out, '+');
        struct slice item = format("{}[{}]", value, field->index);
        TRY(encode(plan, field->ty, item, depth, out, error));
    }
    put(out, TEXT("+'}'"));
    return true;
}

static bool encode(const struct plan *plan, uint32_t ty, struct slice value, uint32_t depth,
                   struct builder *out, struct slice *error) {
    if (depth > 64)
        return refuse(error, TEXT("Source argument shape nests deeper than 64"));
    const struct types_row *type = plan_type(plan, ty);
    switch (type->kind) {
    case TYPE_KIND_NUMBER:
        put_format(out, "$jsonNumber({})", value);
        break;
    case TYPE_KIND_BOOL:
        put_format(out, "String({})", value);
        break;
    case TYPE_KIND_STRING:
        put_format(out, "JSON.stringify({})", value);
        break;
    case TYPE_KIND_OPTION:
        if (!type->elem.some || plan_type(plan, type->elem.value)->kind == TYPE_KIND_OPTION)
            return refuse(error, TEXT("Wrap the inner option in a record"));
        put_format(out, "({}==null?'null':", value);
        TRY(encode(plan, type->elem.value, value, depth + 1, out, error));
        put_byte(out, ')');
        break;
    case TYPE_KIND_LIST:
        put_format(out, "'['+{}.map(v=>", value);
        TRY(encode(plan, type->elem.value, TEXT("v"), depth + 1, out, error));
        put(out, TEXT(").join(',')+']'"));
        break;
    case TYPE_KIND_RECORD: {
        struct wire_fields fields = {};
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            PUSH(&fields, {plan_str(plan, field->name), i, field->ty});
        }
        TRY(encode_object(plan, fields, value, depth + 1, out, error));
        break;
    }
    case TYPE_KIND_UNIT:
        return refuse(error, TEXT("Use JSON values for source arguments"));
    }
    return true;
}

// A module receives named fields and owns the lists it may sort or splice.
static bool module_argument(const struct plan *plan, uint32_t ty, struct slice value, uint32_t depth,
                            struct builder *out, struct slice *error) {
    if (depth > 32)
        return refuse(error, TEXT("JavaScript argument type nests deeper than 32"));
    const struct types_row *type = plan_type(plan, ty);
    switch (type->kind) {
    case TYPE_KIND_NUMBER:
    case TYPE_KIND_BOOL:
    case TYPE_KIND_STRING:
    case TYPE_KIND_UNIT:
        put(out, value);
        break;
    case TYPE_KIND_OPTION:
        put(out, TEXT("(v=>v==null?null:"));
        TRY(module_argument(plan, type->elem.value, TEXT("v"), depth + 1, out, error));
        put_format(out, ")({})", value);
        break;
    case TYPE_KIND_LIST:
        put_format(out, "{}.map(v=>", value);
        TRY(module_argument(plan, type->elem.value, TEXT("v"), depth + 1, out, error));
        put_byte(out, ')');
        break;
    case TYPE_KIND_RECORD:
        put(out, TEXT("(v=>({"));
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            if (i)
                put_byte(out, ',');
            put_byte(out, '[');
            quote(out, plan_str(plan, field->name));
            put(out, TEXT("]:"));
            TRY(module_argument(plan, field->ty, format("v[{}]", i), depth + 1, out, error));
        }
        put_format(out, "}}))({})", value);
        break;
    }
    return true;
}

bool web_named_value(const struct plan *plan, uint32_t ty, struct slice value,
                     struct builder *out, struct slice *error) {
    return module_argument(plan, ty, value, 0, out, error);
}

static bool module_arguments(const struct plan *plan, const struct sources_row *source,
                             struct builder *args, struct slice *error) {
    put_byte(args, '[');
    for (uint32_t i = 0; i < source->params.len; i++) {
        if (i)
            put_byte(args, ',');
        uint32_t ty = plan->source_params.at[source->params.start + i].ty;
        TRY(web_named_value(plan, ty, format("args[{}]", i), args, error));
    }
    put_byte(args, ']');
    return true;
}

bool web_app_source(const struct web_projection *page, struct slice name) {
    if (sources_host_owned_source(name))
        return false;
    return web_app_sources(page) || (page->esm && slice_set_has(page->esm->sources, name));
}

bool web_app_request(struct web_projection *page, struct slice name, struct builder *out,
                     struct slice *error) {
    const struct plan *plan = page->plan;
    EACH (source, plan->sources) {
        if (!slice_equal(plan_str(plan, source->name), name))
            continue;
        bool account = web_account_declared(plan);
        bool esm = page->esm && slice_set_has(page->esm->sources, name);
        bool hooks = web_test_hooks(page);
        put(out, TEXT("args=>({app:true,"));
        if (account)
            put(out, TEXT("gen:$account.gen(),module(signal){$account.still(this.gen);return "));
        else
            put(out, TEXT("module(signal){return "));
        if (hooks) {
            put(out, TEXT("$testCall("));
            quote(out, name);
            put_byte(out, ',');
            TRY(module_arguments(plan, source, out, error));
            put(out, TEXT(",()=>"));
        }
        if (account)
            put(out, TEXT("$account.app(()=>"));
        if (esm) {
            put(out, TEXT("import("));
            quote(out, format("{}{}", plan->routes.count ? TEXT("/") : TEXT("./"), page->esm->entry));
            put_byte(out, ')');
            if (account && !page->esm->local)
                put(out, TEXT(".then(m=>m.create({}))"));
        } else {
            put(out, TEXT("$modReady.then(h=>h.dataSources())"));
        }
        if (account)
            put_byte(out, ')');
        put(out, TEXT(".then(m=>{signal.throwIfAborted();"));
        if (account)
            put(out, TEXT("$account.still(this.gen);"));
        if (esm && page->esm->local) {
            put(out, TEXT("m=m.bind((pkg,op,input)=>$modReady.then(h=>{signal.throwIfAborted();"));
            if (account)
                put(out, TEXT("$account.still(this.gen);"));
            if (hooks)
                put(out, TEXT("return $testOperation(pkg,op,[input],()=>h.call(pkg,op,[input],signal),"
                              "{imported:true})}));"));
            else
                put(out, TEXT("return h.call(pkg,op,[input],signal)}));"));
        }
        if (esm) {
            put(out, TEXT("const fn=m["));
            quote(out, name);
            put(out, TEXT("];return fn(..."));
        } else {
            put(out, TEXT("return $sourceCall(m["));
            quote(out, name);
            put(out, TEXT("],"));
        }
        TRY(module_arguments(plan, source, out, error));
        put(out, TEXT(")})"));
        if (hooks)
            put(out, TEXT(",$testEntries.get(signal))"));
        put(out, TEXT("}})"));
        return true;
    }
    return refuse(error, format("Missing declaration of app source {}", name));
}

bool web_module_request(struct web_projection *page, const struct modules_row *module,
                        struct builder *out, struct slice *error) {
    const struct plan *plan = page->plan;
    struct builder args = {};
    TRY(module_arguments(plan, plan_source(plan, module->source), &args, error));
    put(out, web_test_hooks(page) ? TEXT("args=>({module:async (signal,sample)=>")
                                  : TEXT("args=>({module:(signal,sample)=>"));
    struct slice sample = module->live ? TEXT("sample") : (struct slice){};
    if (web_test_hooks(page)) {
        put(out, TEXT("$testCall("));
        quote(out, plan_str(plan, plan_source(plan, module->source)->name));
        put_format(out, ",{},()=>", built(&args));
    }
    TRY(web_module_call(page, module, built(&args), TEXT("signal"), sample, out, error));
    if (web_test_hooks(page))
        put(out, TEXT(",$testEntries.get(signal))"));
    put(out, TEXT("})"));
    return true;
}

bool web_request(const struct plan *plan, const struct fetches_row *fetch, struct builder *out,
                 struct slice *error) {
    struct slice_slice_pair_list params = plan_fetch_parts(plan, fetch->params);
    const struct sources_row *source = plan_source(plan, fetch->source);
    struct slice body = plan_str(plan, fetch->body);
    bool graphql = slice_is(body, "graphql");
    if (params.count != source->params.len || !(graphql || !body.length || slice_is(body, "json")))
        return refuse(error, TEXT("Check the source argument count and JSON body declaration"));
    struct slice name = plan_str(plan, source->name);
    bool account = web_account_declared(plan);
    bool check = account && slice_is(name, "exactAccount");
    if (account && !check)
        put(out, TEXT("args=>$account.send({method:"));
    else
        put(out, check ? TEXT("args=>({check:true,method:") : TEXT("args=>({method:"));
    quote(out, plan_str(plan, fetch->method));
    struct u32_option timeout = plan_request_timeout(plan, fetch->source);
    if (timeout.some)
        put_format(out, ",timeout:{}", timeout.value);
    put(out, TEXT(",url:"));
    bool serving = slice_equal(plan_str(plan, fetch->origin), PLAN_SERVING_ORIGIN);
    if (serving)
        put(out, TEXT("$served("));
    TRY(interpolate(plan_str(plan, fetch->url), params, true, out, error));
    if (serving)
        put_byte(out, ')');
    put(out, TEXT(",body:"));
    if (!body.length) {
        put(out, TEXT("''"));
    } else {
        struct wire_fields fields = {};
        for (uint32_t i = 0; i < params.count; i++) {
            struct slice name = params.at[i].first;
            if (plan_fetch_body_carries(plan, fetch, name))
                PUSH(&fields, {name, i, plan->source_params.at[source->params.start + i].ty});
        }
        if (graphql) {
            struct builder head = {};
            put(&head, TEXT("{\"query\":"));
            value_quote_json(plan_str(plan, fetch->document), &head);
            put(&head, TEXT(",\"variables\":"));
            quote(out, built(&head));
            put_byte(out, '+');
        }
        TRY(encode_object(plan, fields, TEXT("args"), 0, out, error));
        if (graphql)
            put(out, TEXT("+'}'"));
    }
    put(out, TEXT(",headers:$headers(["));
    bool accept = false, content = false;
    EACH (pair, plan_fetch_parts(plan, fetch->headers)) {
        accept |= slice_is_ignore_case(pair->first, "Accept");
        content |= slice_is_ignore_case(pair->first, "Content-Type");
        put_byte(out, '[');
        quote(out, pair->first);
        put_byte(out, ',');
        TRY(interpolate(pair->second, params, false, out, error));
        put(out, TEXT("],"));
    }
    if (!accept)
        put(out, TEXT("['Accept','application/json'],"));
    if (body.length && !content)
        put(out, TEXT("['Content-Type','application/json']"));
    put(out, TEXT("])}"));
    if (account && slice_in(name, "exactSignIn", "exactSignOut"))
        put_format(out, ",'{}'", name);
    put_byte(out, ')');
    return true;
}

// web/src/control/alternatives.rs
bool web_alternative(struct slice *text, struct slice key, bool selected, struct slice *error) {
    struct slice start = format("/*{}{{*/", key);
    struct slice finish = format("/*}}{}*/", key);
    struct slice rest = *text, left, right, yes, no;
    struct builder result = {};
    while (slice_split_once(rest, start, &left, &right)) {
        if (!slice_split_once(right, TEXT("/*}else{*/"), &yes, &right)
            || !slice_split_once(right, finish, &no, &rest))
            return refuse(error, format("Missing request template branch {}", key));
        put(&result, left);
        put(&result, selected ? yes : no);
    }
    put(&result, rest);
    *text = built(&result);
    return true;
}

bool web_request_response(const struct plan *plan, struct slice *response, struct slice *error) {
    static const char transport[] = {
#embed "../../../web/src/request-transport.js"
    };
    *response = (struct slice){transport, sizeof transport};
    const struct slice_u32_pair markers[] = {
        {TEXT("/*reply{*/"), 4}, {TEXT("/*}reply*/"), 4},
        {TEXT("/*keep-headers{*/"), 1}, {TEXT("/*}keep-headers*/"), 1},
        {TEXT("/*}else{*/"), 5}
    };
    for (size_t i = 0; i < sizeof markers / sizeof markers[0]; i++)
        if (slice_count(*response, markers[i].first) != markers[i].second)
            return refuse(error, format("Restore the transport reply alternatives: {}", markers[i].first));
    TRY(web_alternative(response, TEXT("keep-headers"), false, error));
    if (web_live_reads(plan))
        *response = slice_replace(*response, TEXT("{status:response.status,"),
                                  TEXT("{status:response.status,etag:response.headers.get('etag')?.replace(/^W\\//,''),"));
    return web_alternative(response, TEXT("reply"), false, error);
}

void web_request_formatters(const struct plan *plan, struct builder *out) {
    bool serving = false;
    EACH (fetch, plan->fetches)
        serving |= slice_equal(plan_str(plan, fetch->origin), PLAN_SERVING_ORIGIN);
    if (serving) {
        put(out, TEXT("function $served(path){const o=globalThis.origin;"
                      "if(!o?.startsWith('https://')&&!o?.startsWith('http://'))throw Error("));
        quote(out, PLAN_MISSING_SERVING_ORIGIN);
        put(out, TEXT(",{cause:'refused'});return new URL(o+path).href}"));
    }
    put(out, TEXT("function $encode(v){return encodeURIComponent(String(v)).replace(/[!'()*]/g,"
                  "c=>'%'+c.charCodeAt(0).toString(16).toUpperCase())}"
                  "function $jsonNumber(n){if(!Number.isFinite(n))"
                  "throw Error('source argument is not finite');return String(n)}"
                  "function $headers(h){for(const [n,v]of h)if(/[\\r\\n\\0]/.test(v))"
                  "throw Error('the header `'+n+'` would have a line break',{cause:'error'});return h}"));
}

static void decode_http(struct builder *out, bool account) {
    put(out, TEXT(";if(reply.kind)return {failure:[({Network:'offline',Timeout:'timeout',"
                  "Refused:'refused'})[reply.kind]||'error',reply.message||'','']};"
                  "if(reply.status<200||reply.status>=300)return {failure:httpFailure(reply.body,"
                  "source+': HTTP '+reply.status+' from '+new URL(url).origin,source)};"
                  "let data;try{data=JSON.parse(reply.body)}catch{return {failure:['error','','']}}"
                  "try{return {value:decode(data)"));
    if (account)
        put(out, TEXT(",raw:data"));
    put(out, TEXT("}}catch(e){return {failure:['shape',source+': '+e.message,'']}}"));
}

static bool helpers(struct web_projection *page, bool modules, struct builder *out, struct slice *error) {
    const struct plan *plan = page->plan;
    static const char failure[] = {
#embed "../../../web/src/http-failure.js"
    };
    struct slice fail = {failure, sizeof failure};
    bool paths = false, pointer = false;
    EACH (fetch, plan->fetches)
        pointer |= plan_str(plan, fetch->pointer).length != 0;
    if (plan->refusals.count) {
        put(out, TEXT("const refusalFields={__proto__:null"));
        EACH (row, plan->refusals) {
            struct slice field = plan_str(plan, row->field);
            paths |= slice_starts(field, TEXT("/"));
            put(out, TEXT(",["));
            quote(out, plan_str(plan, plan_source(plan, row->source)->name));
            put(out, TEXT("]:"));
            quote(out, field);
        }
        put(out, TEXT("};"));
    }
    TRY(web_alternative(&fail, TEXT("refusal-path"), paths, error));
    TRY(web_alternative(&fail, TEXT("refusal"), plan->refusals.count != 0, error));
    if (paths || pointer)
        put(out, TEXT("function $pointer(v,p){for(const t of p.slice(1).split('/')){"
                      "const k=t.replaceAll('~1','/').replaceAll('~0','~');"
                      "if(v===null||typeof v!=='object'||!Object.hasOwn(v,k)||"
                      "(Array.isArray(v)&&! /^(0|[1-9][0-9]*)$/.test(k)))"
                      "throw Error('the reply has nothing at `'+p+'`');v=v[k]}return v}"));
    if (!web_launched(page))
        web_request_formatters(plan, out);
    put(out, TEXT("function $scalar(v,t){if(typeof v!==t||t==='number'&&!Number.isFinite(v))"
                  "throw Error('expected '+t);return v}"
                  "function $choice(v,a){if(!a.includes(v))throw Error('expected an enum member');return v}"
                  "function $array(v,n){if(!Array.isArray(v))throw Error('expected an array');"
                  "if(v.length>n)throw Error('list length '+v.length+' exceeds the declared maximum '+n);"
                  "return v}"
                  "function $record(v,fields){if(!v||typeof v!=='object'||Array.isArray(v))"
                  "throw Error('expected an object');return fields.map(field=>{const [n,f]=field;"
                  "if(!Object.hasOwn(v,n)){if(field.length===3)return field[2];"
                  "throw Error('field `'+n+'` is missing')}try{return f(v[n])}"
                  "catch(e){throw Error('field `'+n+'`: '+e.message)}})}"));
    put(out, fail);
    if (modules)
        put(out, TEXT("function $appCode(e){try{for(let o=e,n=0;o&&(typeof o==='object'||"
                      "typeof o==='function')&&n<32;n++,o=Object.getPrototypeOf(o)){"
                      "const d=Object.getOwnPropertyDescriptor(o,'code');if(d)return 'value'in d&&"
                      "typeof d.value==='string'&&/^[\\x21-\\x7e]{1,64}$/.test(d.value)?d.value:'error'"
                      "}}catch{}return 'error'}"
                      "function $appMessage(e){try{return String(e?.message??e)}catch{return 'module failure'}}"));
    bool live = web_live_reads(plan);
    bool account = web_account_declared(plan);
    if (web_sent_answers(page) || web_development(page) || live) {
        put(out, TEXT("function $httpReply(reply,decode,source,url){"));
        decode_http(out, account);
        put_byte(out, '}');
    }
    put(out, TEXT("async function webFetch(req,decode,source,controller,forced=false"));
    if (modules) {
        put(out, TEXT(",sample){if(req.module){let data;"
                      "try{data=await req.module(controller.signal,sample)}"
                      "catch(e){return {failure:req.app?[$appCode(e),source+': '+$appMessage(e),'']:["));
        if (web_module_command_answers(page))
            put(out, TEXT("e?.cause==='targetGone'?e.cause:"));
        put(out, TEXT("'refused',$appMessage(e),'']}}"
                      "try{return {value:decode(data??null)}}"
                      "catch(e){return {failure:['shape',source+': '+e.message,'']}}}"));
    } else
        put(out, TEXT("){"));
    bool limits = plan_has_timeouts(plan) && !web_launched(page);
    put(out, TEXT("const {method,url,headers,body}=req;"));
    if (web_launched(page)) {
        put(out, TEXT("try{const reply=await (req.early||$fetchRequest(req,controller,forced,req.referrer))"));
    } else {
        if (limits) {
            // A suspended process may already have the response waiting in the event queue.
            put(out, TEXT("let timer;if(req.timeout){const at=Date.now()+req.timeout,"
                          "end=()=>controller.abort(new DOMException('the request took too long','TimeoutError')),"
                          "after="));
            put(out, web_development(page) ? TEXT("(globalThis.exactDeadline??setTimeout)") : TEXT("setTimeout"));
            put(out, TEXT(";timer=after(()=>{if(Date.now()-at>100)timer=after(end,1000);else end()},req.timeout)}"));
        }
        put(out, TEXT("try{const reply=await "));
        put(out, account ? TEXT("$account.fetch(req,{cache:'no-store',credentials:'same-origin',")
                         : TEXT("fetch(url,{cache:forced?'reload':'default',credentials:'omit',"));
        if (web_startup(page))
            put(out, TEXT("referrer:req.referrer,"));
        put(out, TEXT("method,headers,body:body||undefined,signal:controller.signal,redirect:'error'})"));
    }
    if (!web_launched(page) || !page->early->startup) {
        struct slice request = {};
        TRY(web_request_response(plan, &request, error));
        put(out, request);
    }
    if (web_launched(page))
        put(out, TEXT(";const why=controller.signal.reason;"
                      "if(reply.kind==='Refused'&&why?.name==='TimeoutError')"
                      "Object.assign(reply,{kind:'Timeout',message:why.message})"));
    if (web_development(page))
        put(out, TEXT(";if(reply.kind){const trace=$testEntries.get(controller.signal);if(trace)trace.kind=reply.kind}"));
    if (live)
        put(out, TEXT(";if(controller.feed)return reply"));
    if (web_sent_answers(page) || live)
        put(out, TEXT(";return $httpReply(reply,decode,source,url)"));
    else
        decode_http(out, account);
    put(out, TEXT("}catch(e){"));
    if (live)
        put(out, TEXT("if(controller.feed)return {kind:'Refused',message:e.message};"));
    put(out, TEXT("return {failure:['refused',e.message,'']}}"));
    if (limits)
        put(out, TEXT("finally{if(timer)clearTimeout(timer)}"));
    put_byte(out, '}');
    return true;
}

static bool carrier(struct web_projection *page, const struct fetches_row *fetch,
                    const struct modules_row *module, struct slice name,
                    struct builder *out, struct slice *error) {
    if (module)
        return web_module_request(page, module, out, error);
    if (fetch && web_launched(page)) {
        uint32_t index = (uint32_t)(fetch - page->plan->fetches.at);
        if (u32_set_has(page->early->formatters, index)) {
            put_format(out, "$formatters[{}]", index);
            return true;
        }
    }
    if (fetch)
        return web_request(page->plan, fetch, out, error);
    return web_app_request(page, name, out, error);
}

static bool pages_row(struct web_projection *page, const struct resource_pages_row *pages,
                      const struct fetches_row *fetch, const struct modules_row *module,
                      struct builder *out, bool (*depends)(struct web_projection *, struct plan_code, bool),
                      struct slice *error) {
    const struct plan *plan = page->plan;
    const struct resources_row *row = plan_resource(plan, pages->resource);
    struct slice name = plan_str(plan, row->source);
    struct u32_option elem = plan_type(plan, row->ty)->elem;
    if (!elem.some || row->each.len || (module && module->live))
        return refuse(error, format("Use a list of one-shot replies for {}", name));
    put_format(out, "pages({{pageLimit:{},source:", pages->max_pages);
    quote(out, name);
    struct slice_set checks = {};
    EACH (derive, plan->derives) {
        struct page_projection_option view = bytecode_page_derive(plan, (size_t)(derive - plan->derives.at));
        if (!view.some || view.value.resource != pages->resource)
            continue;
        struct slice call = format("pageView(row,{})", view.value.field);
        struct u32_option limit = plan_list_maximum(plan, derive->ty);
        slice_set_add(&checks, limit.some
                                   ? format("if({}.length>{})throw Error('ValueTooLarge');", call, limit.value)
                                   : format("{};", call));
    }
    if (checks.count) {
        put(out, TEXT(",check(row){"));
        EACH (check, checks)
            put(out, *check);
        put_byte(out, '}');
    }
    put(out, TEXT(",gate:(s=state)=>"));
    if (row->gate.len) {
        struct plan_code gate = plan_arg(plan, row->gate.start)->expr;
        depends(page, gate, true);
        TRY(web_emit_expr(page, gate, out, error));
    } else {
        put(out, TEXT("true"));
    }
    put(out, TEXT(",query:(s=state)=>"));
    depends(page, pages->query_key_expr, true);
    TRY(web_emit_expr(page, pages->query_key_expr, out, error));
    put(out, TEXT(",request:(cursor,s=state,p=[cursor])=>pageRequest("));
    TRY(carrier(page, fetch, module, name, out, error));
    put(out, TEXT(",["));
    for (uint32_t i = 0; i < row->args.len; i++) {
        if (i)
            put_byte(out, ',');
        struct plan_code code = plan_arg(plan, row->args.start + i)->expr;
        depends(page, code, true);
        TRY(web_emit_expr(page, code, out, error));
    }
    put(out, TEXT("]),next:(v,cursor,s=state,p=[v,cursor])=>"));
    TRY(web_emit_expr(page, pages->next_expr, out, error));
    put(out, TEXT(",decode:"));
    TRY(web_decoder(plan, fetch, elem.value, out, error));
    put(out, TEXT("}),"));
    return true;
}

static bool shared_module(const struct plan *plan, const struct modules_row *module) {
    if (!module || !queries_shares_stream(plan, module))
        return false;
    struct slice source = plan_str(plan, plan_source(plan, module->source)->name);
    bool seen = false;
    EACH (row, plan->resources) {
        if (!slice_equal(plan_str(plan, row->source), source))
            continue;
        if (seen)
            return true;
        seen = true;
    }
    return false;
}

static bool emit_row(struct web_projection *page, uint32_t id, struct builder *out, bool *shared,
                     struct web_watches *watches,
                     bool (*depends)(struct web_projection *, struct plan_code, bool),
                     struct slice *error) {
    const struct plan *plan = page->plan;
    const struct resources_row *row = plan_resource(plan, id);
    struct slice name = plan_str(plan, row->source);
    if (web_world_source(name))
        return web_world_row(page, row, out, error);
    const struct fetches_row *fetch = plan_fetch_named(plan, name);
    bool host = web_host_source(name);
    const struct modules_row *module = !host && !fetch ? web_module_operation(plan, name) : NULL;
    bool app = !host && !fetch && !module && web_app_source(page, name);
    if (!host && !fetch && !module && !app)
        return refuse(error, format("Resource {} needs a declared source", name));
    if (row->gate.len > 2 || (fetch && fetch->params.len != row->args.len)
        || (module && plan_source(plan, module->source)->params.len != row->args.len))
        return refuse(error, format("Check the arguments and gate for {}", name));
    const struct resource_pages_row *pages = plan_pagination(plan, id);
    if (pages)
        return pages_row(page, pages, fetch, module, out, depends, error);
    struct plan_value initial = {};
    struct builder sample = {};
    struct plan_code_plan_code_pair_option each = plan_resource_each(plan, row);
    uint32_t ty = row->ty;
    if (each.some) {
        const struct types_row *type = plan_type(plan, ty);
        if (type->kind != TYPE_KIND_LIST || !type->elem.some)
            return refuse(error, TEXT("Declare a list type for a resource family"));
        ty = type->elem.value;
    }
    if (host) {
        TRY(web_host_answer(plan, row, &initial, &sample, watches, error));
        if (row->gate.len && slice_is(name, "exactViewport")) {
            struct plan_value gate;
            TRY(web_evaluate(page, plan_arg(plan, row->gate.start)->expr, &gate, error));
            if (gate.kind == PLAN_VALUE_BOOL && !gate.bool_
                && !web_resource_placeholder(plan, row, ty, &initial))
                return refuse(error, TEXT("Cannot initialize a gated viewport"));
        }
        watches->any = true;
    } else if (!web_resource_placeholder(plan, row, ty, &initial)) {
        return refuse(error, format("Use a constant placeholder for the one-shot source {}", name));
    }
    put(out, TEXT("{source:"));
    quote(out, name);
    if (row->context)
        put_format(out, ",context:{}", row->context);
    if (fetch && plan_is_live(plan, fetch->source)) {
        put(out, TEXT(",live:true,origin:"));
        quote(out, plan_str(plan, fetch->origin));
    }
    if (shared_module(plan, module)) {
        *shared = true;
        put(out, TEXT(",shared:["));
        quote(out, plan_str(plan, module->extension));
        put_byte(out, ',');
        quote(out, plan_str(plan, module->declared));
        put_byte(out, ']');
    }
    if (each.some) {
        depends(page, each.value.first, true);
        depends(page, each.value.second, true);
        put(out, TEXT(",entries:s=>("));
        TRY(web_emit_expr(page, each.value.first, out, error));
        put(out, TEXT(").map(item=>{const p=[item];return ["));
        TRY(web_emit_expr(page, each.value.second, out, error));
        put(out, TEXT(",p]}),members:new Map(),order:[],value:[],initial:()=>"));
    } else {
        put(out, TEXT(",value:"));
    }
    TRY(web_emit_value(initial, out, error));
    put(out, TEXT(",pending:false,failed:false,failure:null,gate(s,p){"));
    if (row->gate.len == 2) {
        struct plan_code mounted = plan_arg(plan, row->gate.start + 1)->expr;
        depends(page, mounted, true);
        put(out, TEXT("if(!("));
        TRY(web_emit_expr(page, mounted, out, error));
        put(out, host ? TEXT(")){this.value=") : TEXT(")){$rememberRead(this);this.value="));
        TRY(web_emit_value(initial, out, error));
        put(out, TEXT(";}"));
    }
    put(out, TEXT("return "));
    if (row->gate.len) {
        struct plan_code gate = plan_arg(plan, row->gate.start)->expr;
        depends(page, gate, true);
        TRY(web_emit_expr(page, gate, out, error));
    } else {
        put(out, TEXT("true"));
    }
    if (host) {
        put(out, TEXT("},sample:()=>"));
        struct slice expression = built(&sample);
        if (web_test_hooks(page) && slice_is(name, "exactTime"))
            expression = slice_replace(expression, TEXT("Intl.DateTimeFormat().resolvedOptions().timeZone"),
                TEXT("(globalThis.exactClock?.timeZone??Intl.DateTimeFormat().resolvedOptions().timeZone)"));
        put(out, expression);
        put(out, TEXT("},"));
        return true;
    }
    put(out, TEXT("},args:(s,p)=>["));
    for (uint32_t i = 0; i < row->args.len; i++) {
        if (i)
            put_byte(out, ',');
        struct plan_code code = plan_arg(plan, row->args.start + i)->expr;
        depends(page, code, true);
        TRY(web_emit_expr(page, code, out, error));
    }
    put(out, TEXT("],request:"));
    TRY(carrier(page, fetch, module, name, out, error));
    put(out, TEXT(",decode:"));
    TRY(web_decoder(plan, fetch, ty, out, error));
    put(out, TEXT("},"));
    return true;
}

// Equal keys share a request. The projection still has one slot per input, in authored order.
static void families(struct builder *js, bool live) {
    put(js, TEXT("function $collect(f){$rememberRead(f);const rows=f.order;f.value=rows.map(row=>row.value);"
                 "f.pending=rows.some(row=>row.pending);f.failed=rows.some(row=>row.failed);"
                 "f.failure=rows.find(row=>row.failed)?.failure||null}"
                 "function $members(f,i,schedule,jobs,s){const left=f.members,next=new Map(),old=f.order;"
                 "const order=f.entries(s).map(([key,p])=>{"
                 "if(typeof key!=='string'&&typeof key!=='boolean'&&!Number.isFinite(key))"
                 "throw Error('expected a string, finite number or boolean key');"
                 "if(next.has(key))return next.get(key);"
                 "const row=left.get(key)||{family:f,value:f.initial(),source:f.source,gate:f.gate,"
                 "args:f.args,request:f.request,decode:f.decode"));
    if (live)
        put(js, TEXT(",live:f.live,origin:f.origin"));
    put(js, TEXT("};"
                 "next.set(key,row);schedule(row,i,p);return row});"
                 "for(const [k,row]of left)if(!next.has(k)){"
                 "$rememberRead(row);$cancelRead(row.active);row.active=null;jobs.set(row,null)}"
                 "const changed=order.length!==old.length||order.some((row,k)=>row!==old[k]);"
                 "if(changed){$rememberRead(f);f.members=next;f.order=order}"
                 "if(changed||order.some(row=>jobs.has(row)))$collect(f);return changed}"));
}

static bool page_runtime(struct builder *out, bool wakes, bool development, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/sources-pages.js"
    };
    struct slice script;
    if (!slice_split_once((struct slice){source, sizeof source}, TEXT("function pageDecoder("),
                          &script, nullptr))
        return refuse(error, TEXT("Invalid page runtime"));
    put_format(out, "const pageSteps={},maxNodes={};", MAX_LIST_STEPS, BYTECODE_MAX_VALUE_NODES);
    put_format(out, "function pageSize(value,prefix){{const maxDepth={},maxBytes={};",
               BYTECODE_MAX_VALUE_DEPTH, BYTECODE_MAX_VALUE_BYTES);
    put(out, TEXT("let bytes=prefix?.bytes??0,nodes=prefix?.nodes??1;"
                  "function measure(v,d){if(d>maxDepth)throw Error('ValueTooDeep');"
                  "if(++nodes>maxNodes)throw Error('ValueTooLarge');"
                  "if(Array.isArray(v)){for(const x of v)measure(x,d+1)}"
                  "else if(typeof v==='string'){bytes+=new TextEncoder().encode(v).length;"
                  "if(bytes>maxBytes)throw Error('ValueTooLarge')}}"
                  "measure(value,1);return {bytes,nodes}}"
                  "function pageFinite(v){return Array.isArray(v)?v.every(pageFinite):"
                  "typeof v!=='number'||Number.isFinite(v)}"
                  "function pageArgument(v){if(!pageFinite(v))throw Error('source argument is not finite');return v}"
                  "function $pageEqual(a,b){return JSON.stringify(a)===JSON.stringify(b)}"
                  "const $forcedPages=new Set();"));
    script = slice_replace(script, TEXT("cacheEqual("), TEXT("$pageEqual("));
    script = slice_replace(script, TEXT("equal("), TEXT("$pageEqual("));
    script = slice_replace(script, TEXT("forced.delete("), TEXT("$forcedPages.delete("));
    script = slice_replace(script, TEXT("requestFor(source,args)"), TEXT("source(args)"));
    put(out, script);
    put(out, TEXT("function pageMore(id,retry){$rememberRead(resources[id]);pageDemand(id,retry?'retry':'more');"
                  "if($gates())paint(state)}"
                  "function $pageStart(row){const e=row.active;if(!e||e.controller)return;"
                  "e.controller=new AbortController();"));
    if (development)
        put(out, TEXT("hostRequest(e.controller,row,e.request,null,e.forced);"));
    if (wakes)
        put(out, TEXT("$readWake(row,e,e.controller);"));
    put(out, TEXT("webFetch(e.request,row.decode,row.source,e.controller,e.forced).then(reply=>"));
    if (wakes)
        put(out, TEXT("$settleWake(e,()=>"));
    put_byte(out, '{');
    if (development)
        put(out, TEXT("hostDone(e.controller);"));
    put(out, TEXT("if(row.active!==e||!$owner.isConnected)return;"
                  "if(turn(s=>{$rememberRead(row);pageAnswer(row,e,reply);paint(s)})==='CommitRefused')"
                  "return failedTurn(f=>pageAnswer(row,e,{failure:f}))}"));
    put(out, wakes ? TEXT("))}") : TEXT(")}"));
    return true;
}

// Family members can be reordered or removed. Use the row itself as the reader key.
static bool app_streams(struct builder *out, bool reads, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/source-stream.js"
    };
    struct slice script = {source, sizeof source};
    if (!reads) {
        struct slice call;
        if (!slice_split_once(script, TEXT("// Readers belong"), &call, nullptr))
            return refuse(error, TEXT("Invalid app source runtime"));
        put(out, call);
        return true;
    }
    script = slice_replace(script, TEXT("resources[i]?.seq!==seq"), TEXT("i.active!==seq||seq.signal.aborted"));
    script = slice_replace(script, TEXT("resources[i]?.pending"), TEXT("i.pending"));
    script = slice_replace(script, TEXT("hidden"), TEXT("$retired"));
    script = slice_replace(script, TEXT("r.addEventListener("), TEXT("$owner.addEventListener("));
    put(out, TEXT("let $retired=false;"));
    put(out, script);
    put(out, TEXT("async function $appRead(row,entry,req){"
                  "function settle(ok,v){if(row.active!==entry||entry.signal.aborted||$retired)return;"
                  "let reply;if(!ok)reply={failure:[$appCode(v),row.source+': '+$appMessage(v),'']};"
                  "else try{reply={value:row.decode(v)}}catch(e){"
                  "reply={failure:['shape',row.source+': '+$appMessage(e),'']}}"
                  "$answer(row,entry,reply,true)}"
                  "try{const value=await req.module(entry.signal);"
                  "await $sourceResult(row,entry,value,settle)}"
                  "catch(e){settle(false,e)}finally{if(row.active===entry)row.active=null}}"));
    return true;
}

// The resource object identifies a reader even when its family changes order.
// Decode and commit a sample for all current readers before computing any gates.
static bool shared_streams(struct builder *out, bool keyed, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/shared-streams.js"
    };
    struct slice share;
    if (!slice_split_once((struct slice){source, sizeof source}, TEXT("function moduleShare("),
                          nullptr, &share))
        return refuse(error, TEXT("Invalid shared stream runtime"));
    put(out, TEXT("const moduleStreams=new Map();"
                  "const moduleReads=e=>e.resource.active===e.controller&&!e.controller.signal.aborted"
                  "&&$owner.isConnected;"
                  "function moduleRefuse(e,error){$answer(e.resource,e.controller,"
                  "{failure:['refused',$appMessage(error),'']})}"
                  "function moduleComplete(e,v){let reply;try{reply={value:e.resource.decode(v??null)}}"
                  "catch(error){reply={failure:['shape',e.resource.source+': '+$appMessage(error),'']}}"
                  "$answer(e.resource,e.controller,reply)}"
                  "function moduleTake(readers,v){"
                  "const take=group=>turn(s=>{for(const {resource:r}of group){"
                  "$rememberRead(r);r.value=r.decode(v);r.answered=r.key;"
                  "r.pending=false;r.failed=false;r.failure=null;"));
    if (keyed)
        put(out, TEXT("if(r.family)$collect(r.family);"));
    put(out, TEXT("}paint(s)})==='Accepted';"
                  "if(readers.length>1&&take(readers))return [];"
                  "return readers.flatMap(e=>moduleReads(e)&&!take([e])?[[e,turn.error]]:[])}"
                  "function moduleShare("));
    share = slice_replace(share, TEXT("moduleRefreshed.has(resources[entry.resource].family??entry.resource)"),
                          TEXT("entry.refreshed"));
    share = slice_replace(share, TEXT("complete(reader.capability,{status:200,body:JSON.stringify(v??null)})"),
                          TEXT("moduleComplete(reader,v)"));
    put(out, share);
    return true;
}

// web/src/sources.rs, answer_peers. Events belong to the connection that delivered them.
static bool answer_peers(const struct web_projection *page, struct builder *table) {
    const struct plan *plan = page->plan;
    const struct json *streams = web_has_streams(page) ? json_get(&page->manifest->json, TEXT("event_streams")) : nullptr;
    bool any = false;
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        if (streams && json_get(streams, plan_str(plan, plan_resource(plan, i)->name)))
            continue;
        struct size_list peers = plan_answer_peers(plan, i);
        bool first = true;
        EACH (id, peers) {
            if (streams && json_get(streams, plan_str(plan, plan_resource(plan, (uint32_t)*id)->name)))
                continue;
            if (!table)
                return true;
            if (first)
                put_format(table, "{}:[", i);
            else
                put_byte(table, ',');
            first = false;
            put_format(table, "{}", *id);
        }
        if (!first) {
            put(table, TEXT("],"));
            any = true;
        }
    }
    return any;
}

static bool drops(const struct plan *plan) {
    if (web_account_declared(plan) || plan->route_guards.count)
        return true;
    if (plan->router.some)
        EACH (action, plan->actions)
            EACH (op, bytecode_instructions(plan_code(plan, action->body)))
                if (op->ok && op->value.op == OPCODE_CALL && op->value.args.at[0] == STDLIB_RESET)
                    return true;
    return false;
}

bool web_drops_answers(const struct web_projection *context) {
    return drops(context->plan) && answer_peers(context, nullptr);
}

// web/src/shared-answers.js. Save the previous turn's answers before a family
// retires its old members. The new request still runs after the view commits.
static void share_answers(struct builder *js, struct slice peers, bool keyed, bool drop) {
    put(js, TEXT("const $peers={"));
    put(js, peers);
    put(js, TEXT("};function $answerRows(i){const r=resources[i];return "));
    put(js, keyed ? TEXT("r.order||[r]") : TEXT("[r]"));
    put(js, TEXT("}function $holdAnswers(){const answers={};for(const i in $peers){"
                 "const held=answers[i]=new Map;for(const r of $answerRows(i))"
                 "if(r.enabled&&!r.failed&&r.answered!=null&&!held.has(r.answered)"));
    if (drop)
        put(js, TEXT("&&r.dropped!==r.value"));
    put(js, TEXT(")held.set(r.answered,r.value)}return answers}"
                 "function $takeAnswer(row,i,answers){if(row.answered===row.key)return;"
                 "for(const peer of $peers[i])if(answers[peer]?.has(row.key)){"
                 "row.value=answers[peer].get(row.key);row.answered=row.key;return}}"));
    if (drop)
        put(js, TEXT("function $dropAnswers(){if($reads)$reads.answers={};"
                     "for(const i in $peers)for(const row of $answerRows(i)){"
                     "$rememberRead(row);row.dropped=row.value}}"));
}

// A refused view must leave existing requests running. Remember each touched
// row once and release requests only after the enclosing turn succeeds.
static void read_turns(struct builder *js, bool pages, bool owned, bool live, bool sharing) {
    put(js, TEXT("let $reads;"
                 "function $beginReads(){return $reads={parent:$reads,"));
    if (sharing)
        put(js, TEXT("answers:$holdAnswers(),"));
    put(js, TEXT("saved:new Map,jobs:new Map,abort:new Set}}"
                 "function $rememberRead(row){if($reads&&!$reads.saved.has(row))$reads.saved.set(row,{...row})}"
                 "function $cancelRead(c){if(c){if($reads)$reads.abort.add(c);else c.abort()}}"
                 "function $finishReads(batch,ok){$reads=batch.parent;"
                 "if(!ok){for(const [row,old]of batch.saved){"
                 "for(const key of Object.keys(row))if(!Object.hasOwn(old,key))delete row[key];"
                 "Object.assign(row,old);"));
    if (pages)
        put(js, TEXT("if(row.pageLimit)pageRestore(row);"));
    put(js, TEXT("}return}"
                 "if($reads){for(const [row,old]of batch.saved)if(!$reads.saved.has(row))$reads.saved.set(row,old);"
                 "for(const c of batch.abort)$reads.abort.add(c)}"
                 "else for(const c of batch.abort)c.abort();$runReads(batch.jobs)}"
                 "function $runReads(jobs){if($reads){for(const [row,job]of jobs)$reads.jobs.set(row,job);return}"
                 "for(const [row,job]of jobs)if(job)$ask(row,...job);"));
    if (pages)
        put(js, TEXT("for(const row of resources)if(row.pageLimit)$pageStart(row);"));
    if (owned)
        put(js, TEXT("$retireSources();"));
    if (live)
        put(js, TEXT("$releaseFeeds();"));
    put_byte(js, '}');
}

// web/src/sources.rs, extended and spent. A routed page using the extended decoder
// without request helpers can repaint a refusal without opening any request gates.
static bool rich_reply(const struct plan *plan, uint32_t ty, uint32_t depth) {
    if (depth > 64)
        return false;
    const struct types_row *type = plan_type(plan, ty);
    if (type->kind == TYPE_KIND_LIST)
        return type->elem.some && rich_reply(plan, type->elem.value, depth + 1);
    if (type->kind == TYPE_KIND_RECORD) {
        for (uint32_t i = 0; i < type->fields.len; ++i)
            if (rich_reply(plan, plan_field(plan, type->fields.start + i)->ty, depth + 1))
                return true;
    }
    return type->kind == TYPE_KIND_OPTION || type->kind == TYPE_KIND_BOOL;
}

static bool view_only_recovery(const struct plan *plan) {
    if (!plan->router.some || !plan->mutations.count || !plan->fetches.count
        || plan->resource_pages.count || plan->mutation_failures.count || plan->route_guards.count)
        return false;
    EACH (fetch, plan->fetches) {
        struct slice body = plan_str(plan, fetch->body);
        if (slice_equal(plan_str(plan, fetch->origin), PLAN_SERVING_ORIGIN)
            || fetch->headers.len || plan_str(plan, fetch->pointer).length)
            return false;
        if (!body.length)
            continue;
        if (!slice_is(body, "json"))
            return false;
        struct slice_slice_pair_list names = plan_fetch_parts(plan, fetch->params);
        const struct sources_row *source = plan_source(plan, fetch->source);
        for (uint32_t i = 0; i < names.count; ++i)
            if (i && slice_compare(names.at[i - 1].first, names.at[i].first) > 0)
                return false;
        for (uint32_t i = 0; i < source->params.len; ++i) {
            uint32_t ty = plan_source_param(plan, source->params.start + i)->ty;
            enum type_kind kind = plan_type(plan, ty)->kind;
            if (kind != TYPE_KIND_STRING && kind != TYPE_KIND_BOOL)
                return false;
        }
    }
    bool rich = false;
    EACH (row, plan->mutations) {
        if (row->mode == GENERATED_MUTATION_MODE_QUEUE || plan_slot(plan, row->slot)->owner.some)
            return false;
        rich |= rich_reply(plan, row->ty, 0);
    }
    EACH (row, plan->resources)
        rich |= rich_reply(plan, row->ty, 0);
    return rich;
}

bool web_resources_prepare(struct web_projection *page, struct web_resources *out,
                           bool (*depends)(struct web_projection *, struct plan_code, bool),
                           struct slice *error) {
    const struct plan *plan = page->plan;
    if (!plan->resources.count && !plan->mutations.count)
        return true;
    struct builder *js = &out->script;
    struct web_watches watches = {};
    web_host_select(plan, &watches);
    bool http = false, keyed = false, shared = false, contextual = false;
    bool stream_arguments = false;
    const struct json *streams = web_has_streams(page) ? json_get(&page->manifest->json, TEXT("event_streams")) : nullptr;
    EACH (row, plan->resources) {
        struct slice name = plan_str(plan, row->source);
        http |= !web_host_source(name) && !web_world_source(name);
        keyed |= row->each.len != 0;
        contextual |= row->context != 0;
        if (streams && json_get(streams, plan_str(plan, row->name))) {
            for (uint32_t i = 0; i < row->args.len; i++)
                stream_arguments |= depends(page, plan_arg(plan, row->args.start + i)->expr, false);
        }
    }
    bool owned = web_app_sources(page);
    bool wakes = web_module_wakes(plan);
    if (http || plan->mutations.count) {
        TRY(helpers(page, page->esm || web_modules_enabled(page), js, error));
        // The consumed reply stays spent even when the failure view also refuses.
        put(js, TEXT("function failedTurn(mark,recover=paint){const error=turn.error;"
                     "mark(['error',error?.message||String(error),'']);"));
        if (http && !keyed && !contextual && !page->esm && !owned && view_only_recovery(plan))
            put(js, TEXT("const mounted=$mounted;$mounted=false;try{"
                         "if(turn(paint)==='CommitRefused')console.error(turn.error);"
                         "return 'CommitRefused'}finally{$mounted=mounted}}"));
        else
            put(js, TEXT("const result=turn(recover);"
                         "if(result==='CommitRefused')console.error(turn.error);return result}"));
    }
    if (plan->resource_pages.count)
        TRY(page_runtime(js, wakes, web_development(page), error));
    put(js, TEXT("const resources=["));
    for (uint32_t id = 0; id < plan->resources.count; id++) {
        if (web_pointer_unused(page, id)) {
            // Keep the compiled indices of other sources without installing a viewport observer.
            put(js, TEXT("{sample:()=>null,gate:()=>false},"));
            continue;
        }
        struct web_visit_context visit = {};
        const struct web_scope *saved = page->scope;
        TRY(web_visit_request(page, id, &visit, error));
        bool ok = emit_row(page, id, js, &shared, &watches, depends, error);
        page->scope = saved;
        if (!ok)
            return false;
    }
    put(js, TEXT("];"));
    if (!plan->resources.count) {
        if (owned)
            TRY(app_streams(js, false, error));
        return true;
    }
    put(js, TEXT("const $owner=$sessionRoot;let $mounted=false;"));
    if (owned)
        TRY(app_streams(js, http, error));
    if (watches.any) {
        web_host_observe(&watches, js);
        put(&out->start, TEXT("$sample();"));
        put(&out->release, TEXT("if($mounted&&$sample())paint(state);"));
    }
    if (!http) {
        put(js, watches.any ? TEXT("function refresh(){if($sample())paint(state)}")
                            : TEXT("function refresh(){}"));
        put(&out->start, TEXT("$mounted=true;paint(state);"));
        return true;
    }
    out->transactional = true;
    bool live = web_live_reads(plan);
    struct builder peers = {};
    bool sharing = answer_peers(page, &peers);
    if (sharing)
        share_answers(js, built(&peers), keyed, drops(plan));
    read_turns(js, plan->resource_pages.count != 0, owned, live, sharing);
    if (live)
        TRY(web_live_runtime(page, js, error));
    if (keyed)
        families(js, live);
    if (shared)
        TRY(shared_streams(js, keyed, error));
    if (web_sent_answers(page))
        web_request_answers(page, keyed, js);
    if (wakes)
        put(js, TEXT("function $answer(row,entry,reply,more){"
                     "$settleWake(entry,()=>$readAnswer(row,entry,reply,more))}"
                     "function $readAnswer(row,entry,reply,more){"));
    else
        put(js, TEXT("function $answer(row,entry,reply,more){"));
    if (web_development(page))
        put(js, TEXT("if(!more)hostDone(entry);"));
    put(js, TEXT("if(row.active!==entry||!$owner.isConnected)return;"
                 "const apply=(answer,last)=>{$rememberRead(row);if(last)row.active=null;"
                 "row.pending=false;row.failure=answer.failure||null;row.failed=!!row.failure;"
                 "if(!row.failed){row.value=answer.value;row.answered=row.key}"));
    if (contextual)
        put(js, TEXT("if(row.reread){row.pending=true;row.failed=false;row.failure=null}"));
    if (keyed)
        put(js, TEXT("if(row.family)$collect(row.family);"));
    put(js, TEXT("};const result=turn(s=>{if(row.active!==entry||!$owner.isConnected)return;"
                 "apply(reply,!more);paint(s)});"
                 "if(result==='CommitRefused'){if(more)entry.abort();"));
    if (live)
        put(js, TEXT("if(entry.feed)feedRefused(entry);"));
    put(js, TEXT("return failedTurn(f=>apply({failure:f},true))}return result}"
                 "function $ask(row,args,forced"));
    put(js, shared ? TEXT(",refreshed){") : TEXT("){"));
    put(js, web_launched(page) ? TEXT("let ") : TEXT("const "));
    put(js, TEXT("entry=new AbortController();row.active=entry;let req;try{req=row.request(args);"));
    if (contextual)
        put(js, TEXT("if((row.family??row).context&&req.url)row.sent=JSON.stringify(req);"));
    web_launch_take(page, js);
    if (web_development(page))
        put(js, TEXT("hostRequest(entry,row,req,null,forced);"));
    if (live)
        put(js, TEXT("if(row.live){entry.resource=row;entry.feed=true;entry.request=req}"));
    put(js, TEXT("}catch(e){queueMicrotask(()=>$answer(row,entry,{failure:['refused',e.message,'']}));return}"));
    if (wakes)
        put(js, TEXT("finally{$readWake(row,entry)}"));
    if (web_has_streams(page))
        put(js, TEXT("if(row.stream){$startStream(row,entry,req);return}"));
    if (owned)
        put(js, wakes ? TEXT("if(req.app){$appRead(row,entry,req).finally($checkWakes);return}")
                      : TEXT("if(req.app){$appRead(row,entry,req);return}"));
    if (web_startup(page))
        put(js, TEXT("if($cold){req.referrer=location.href;$cold.then(()=>{"
                     "if(row.active===entry&&row.enabled&&$owner.isConnected)send();else entry.abort()});"
                     "return}send();function send(){"));
    if (shared) {
        put(js, TEXT("const module=(row.family??row).shared;"
                     "if(module)return moduleShare({resource:row,controller:entry,request:{module,args},"
                     "refreshed},(signal,take)=>{"));
        if (web_test_hooks(page))
            put(js, TEXT("$testEntries.set(signal,{...$testEntries.get(entry.signal),live:()=>!signal.aborted});"));
        put(js, TEXT("return req.module(signal,take)});"));
    }
    put(js, TEXT("webFetch(req,row.decode,row.source,entry,forced"));
    if (plan->modules.count)
        put(js, TEXT(",v=>{if(row.active!==entry||entry.signal.aborted)throw Error('module-cancelled');"
                     "$answer(row,entry,{value:row.decode(v)},true)}"));
    put(js, TEXT(").then(reply=>"));
    if (live)
        put(js, TEXT("entry.feed?$feedResult(entry,reply,false):"));
    if (web_account_declared(plan))
        put(js, TEXT("req.check?(row.active===entry&&$owner.isConnected&&"
                     "$account.confirm(req,reply.raw,reply.failure?.[1])):"));
    put(js, TEXT("$answer(row,entry,reply))}"));
    if (web_startup(page))
        put_byte(js, '}');
    // Keep the previous subject across a closed gate. Context arguments can renew
    // the connection without changing the value that belongs to the subject.
    if (stream_arguments)
        put(js, TEXT("function streamsMoved(row){if(!row.stream||!row.enabled)return;"
                     "if(row.streamSubject===undefined)row.streamInitial=row.value;"
                     "else if(row.key!==row.streamSubject){row.value=row.streamInitial;row.answered=null}"
                     "row.streamSubject=row.key}"));
    bool late = plan->visit_inputs.count || plan->resource_pages.count;
    put(js, TEXT("function $gates(forced,s=state"));
    if (sharing && late)
        put(js, TEXT(",peersOnly=false"));
    put(js, TEXT("){let changed=false,again,passes=0;const jobs=new Map();"));
    if (sharing)
        put(js, TEXT("const answers=$reads?.answers?" "?$holdAnswers();"));
    put(js, TEXT(
                 "function schedule(row,i,p){const enabled=row.gate(s,p),args=enabled?row.args(s,p):null;"
                 "const key=enabled?JSON.stringify(args):null;"));
    if (contextual)
        put(js, TEXT("const force=forced?.has(i)||(row.reread&&!row.active);"
                     "if(row.enabled===enabled&&row.requestKey===key&&!(enabled&&force))return;"
                     "$rememberRead(row);const reload=row.enabled===false||!!force;row.reread=false;"));
    else
        put(js, TEXT("if(row.enabled===enabled&&row.key===key&&!(enabled&&forced?.has(i)))return;"
                     "$rememberRead(row);const reload=row.enabled===false||!!forced?.has(i);"));
    put(js, TEXT(
                 "row.enabled=enabled;row.key=key;row.pending=enabled;row.failed=false;row.failure=null;"
                 "if(!enabled)row.answered=null;"));
    // A new context starts a request without changing the identity of the displayed answer.
    if (contextual) {
        put(js, TEXT("row.requestKey=key;const context=(row.family??row).context;"
                     "if(enabled&&context){row.key=JSON.stringify(args.slice(0,-context));"
                     "if(!reload&&row.active&&row.sent"));
        if (stream_arguments)
            put(js, TEXT("&&!row.stream"));
        put(js, TEXT("){let same=false;"
                     "try{same=JSON.stringify(row.request(args))===row.sent}catch{}"
                     "if(same){row.reread=true;changed=again=true;return}}}"));
    }
    if (stream_arguments)
        put(js, TEXT("streamsMoved(row);"));
    if (sharing)
        put(js, TEXT("if(enabled&&$peers[i])$takeAnswer(row,i,answers);"));
    put(js, TEXT(
                 "if(row.active){$cancelRead(row.active);row.active=null}"
                 "jobs.set(row,enabled?[args,reload"));
    if (shared)
        put(js, TEXT(",!!forced?.has(i)"));
    put(js, TEXT("]:null);changed=again=true}"
                 "do{again=false;resources.forEach((row,i)=>{if(row.sample)return;"));
    if (sharing && late)
        put(js, TEXT("if(peersOnly&&!$peers[i])return;"));
    if (page->worlds)
        put(js, TEXT("if(row.world!==undefined||row.worldSize!==undefined)return;"));
    if (keyed)
        put(js, TEXT("if(row.entries){if($members(row,i,schedule,jobs,s))changed=again=true;return}"));
    if (plan->resource_pages.count)
        put(js, TEXT("if(row.pageLimit){$rememberRead(row);const old=row.active;"
                     "if(forced?.has(i))$forcedPages.add(i);"
                     "try{if(pageGate(row,i))changed=again=true}finally{$forcedPages.delete(i)}"
                     "if(row.active!==old)$cancelRead(old?.controller);return}"));
    put(js, TEXT("schedule(row,i)});forced=null;"
                 "if(again&&++passes>resources.length+1)throw Error('resource gate cycle')"
                 "}while(again);"));
    if (web_sent_answers(page))
        put(js, TEXT("if($arriving)$pendingAnswers(jobs);else "));
    put(js, TEXT("$runReads(jobs);return changed}"
                 "function refresh(ids){if($gates(new Set(ids)))paint(state)}"));
    if (web_sent_answers(page) && plan->route_guards.count)
        put(&out->start, TEXT("readAnswers();"));
    if (late) {
        if (sharing)
            put(&out->prepare, TEXT("if($mounted)$gates(undefined,s,true);"));
        put(&out->start, TEXT("$mounted=true;$gates();paint(state);"));
        put(&out->release, TEXT("if($mounted&&$gates())paint(state);"));
    } else {
        // Closing a gate clears its old failure before the view can read it.
        put(&out->start, TEXT("$mounted=true;paint(state);"));
        put(&out->prepare, TEXT("if($mounted)$gates(undefined,s);"));
    }
    return true;
}
