// web/src/auth.rs (LLP 1172.009 E5, E15)
#include "account.h"
#include "emit-expr.h"
#include "resources.h"
#include "modules.h"
#include "publish.h"

static bool refuse(struct slice *error, struct slice why) {
    *error = why;
    return false;
}

bool web_account_declared(const struct plan *plan) {
    return plan_fetch_named(plan, TEXT("exactAccount")) || plan_fetch_named(plan, TEXT("exactSignIn"))
           || plan_fetch_named(plan, TEXT("exactSignOut"));
}

static struct str_id intern(struct plan *plan, struct slice value) {
    EACH (s, plan->strings)
        if (slice_equal(*s, value))
            return (struct str_id){(uint32_t)(s - plan->strings.at)};
    PUSH(&plan->strings, value);
    return (struct str_id){plan->strings.count - 1};
}

static void account_lower(struct plan *plan, struct slice name, struct slice path, struct slice origin, bool post) {
    if (plan_fetch_named(plan, name))
        return;
    EACH (row, plan->sources) {
        if (!slice_equal(plan_str(plan, row->name), name))
            continue;
        uint32_t start = plan->fetch_parts.count;
        if (post) {
            struct str_id header = intern(plan, TEXT("X-Exact-Account"));
            PUSH(&plan->fetch_parts, {header, row->name});
        }
        struct str_id method = intern(plan, post ? TEXT("POST") : TEXT("GET"));
        struct str_id url = intern(plan, path);
        struct str_id host = intern(plan, origin.length ? origin : PLAN_SERVING_ORIGIN);
        struct str_id empty = intern(plan, TEXT(""));
        struct fetches_row request = {.source = (uint32_t)(row - plan->sources.at),
                                      .method = method, .url = url, .origin = host,
                                      .params = {start, 0}, .headers = {start, post ? 1 : 0},
                                      .body = empty, .document = empty, .pointer = empty};
        PUSH(&plan->fetches, request);
        return;
    }
}

bool web_account_prepare(struct web_projection *page, struct slice *error) {
    struct web_auth_option auth = {};
    TRY(auth_web_auth(&page->manifest->json, &auth, error));
    if (!auth.some) {
        if (web_account_declared(page->plan) || plan_account_call(page->plan).some)
            return refuse(error, TEXT("account sign-in on the web needs auth.web"));
        return true;
    }
    struct plan *plan = BOX(*page->plan);
    plan->strings = slice_list_clone(plan->strings);
    plan->fetches = fetches_row_list_clone(plan->fetches);
    plan->fetch_parts = fetch_parts_row_list_clone(plan->fetch_parts);
    account_lower(plan, TEXT("exactAccount"), auth.value.session, auth.value.origin, false);
    account_lower(plan, TEXT("exactSignIn"), auth.value.sign_in, auth.value.origin, true);
    account_lower(plan, TEXT("exactSignOut"), auth.value.sign_out, auth.value.origin, true);
    if (!web_account_declared(plan))
        return true;
    if (page->recording && (page->recording->has_fragment || page->recording->embed))
        return refuse(error, TEXT("account sign-in requires a whole document. Build without a fragment or embedding"));
    EACH (request, plan->fetches)
        EACH (header, plan_fetch_parts(plan, request->headers))
            if (slice_is_ignore_case(header->first, "Exact-Login"))
                return refuse(error, TEXT("Remove the reserved Exact-Login header from the source. "
                                          "auth.web supplies it on requests to the account origin"));
    const struct json *streams = json_get(&page->manifest->json, TEXT("event_streams"));
    if (streams && streams->kind == JSON_OBJECT && streams->object.count)
        return refuse(error, TEXT("event_streams cannot confirm Exact-Login. Use a declared HTTP source"));
    EACH (resource, plan->resources)
        if (resource->keep)
            return refuse(error, TEXT("account sign-in cannot keep answers across launches. Remove keep"));
    if (plan->router.some) {
        EACH (slot, plan->slots)
            if (slot->persist && !slot->owner.some)
                return refuse(error, TEXT("routed account sign-in cannot share state between logins. Remove persist"));
    }
    page->plan = plan;
    return true;
}

static struct slice quoted(struct slice value) {
    struct builder out = {};
    struct slice error = {};
    if (!web_emit_value(plan_value_str(value), &out, &error))
        panic(error);
    return built(&out);
}

static struct slice public_client(const struct web_auth *web) {
    static const char source[] = {
#embed "../../../web/src/auth-public.js"
    };
    const struct auth_manifest *provider = &web->pkce.value;
    struct json_list clients = {};
    EACH (client, web->additional_clients) {
        struct json entry = OBJECT({TEXT("clientId"), json_text(client->client_id)},
                                   {TEXT("resource"), json_text(client->resource)},
                                   {TEXT("origin"), json_text(client->origin)});
        PUSH(&clients, entry);
    }
    struct json config = OBJECT({TEXT("clientId"), json_text(provider->client_id)},
                                {TEXT("additionalClients"), json_array(clients)},
                                {TEXT("scope"), json_text(slice_join(provider->scopes, TEXT(" ")))},
                                {TEXT("issuer"), json_text(provider->issuer)},
                                {TEXT("authorization"), json_text(provider->authorization_endpoint)},
                                {TEXT("token"), json_text(provider->token_endpoint)},
                                {TEXT("userInfo"), json_text(provider->user_info_endpoint.value)},
                                {TEXT("origin"), json_text(web->origin)});
    return slice_replace_first((struct slice){source, sizeof source}, TEXT("/*public.client*/{}"),
                               format("JSON.parse({})", quoted(json_print(config))));
}

static struct slice indices(const struct web_projection *page, bool account) {
    const struct plan *plan = page->plan;
    struct builder list = {};
    put_byte(&list, '[');
    EACH (row, plan->resources) {
        struct slice source = plan_str(plan, row->source);
        if (slice_is(source, "exactAccount") != account
            || (!plan_fetch_named(plan, source) && (plan_module_named(plan, source) || !web_app_source(page, source))))
            continue;
        if (list.length > 1)
            put_byte(&list, ',');
        put_format(&list, "{}", (uint32_t)(row - plan->resources.at));
    }
    put_byte(&list, ']');
    return built(&list);
}

bool web_account_publish(struct web_projection *page, struct slice *error) {
    if (!web_account_declared(page->plan))
        return true;
    struct web_auth_option auth = {};
    TRY(auth_web_auth(&page->manifest->json, &auth, error));
    if (!auth.some || !auth.value.pkce.some)
        return true;
    static const char worker[] = {
#embed "../../../web/src/async-oauth.js"
    };
    struct slice_slice_map *files = &page->assets.files;
    struct slice callback = TEXT("exact-oauth.html"), script = TEXT("exact-oauth-worker.js");
    if (slice_slice_map_has(*files, callback) || slice_slice_map_has(*files, script))
        return refuse(error, TEXT("Browser sign-in reserves /exact-oauth.html and /exact-oauth-worker.js"));
    struct slice *table = slice_slice_map_get(*files, TEXT("routes.json"));
    if (table) {
        struct json rows;
        TRY(json_parse(*table, &rows, error));
        if (rows.kind != JSON_ARRAY)
            return refuse(error, TEXT("Expected a route table"));
        EACH (row, rows.array) {
            EACH (field, TEXTS(TEXT("url"), TEXT("pattern"))) {
                struct json value = json_member(row, *field);
                if (value.kind == JSON_STRING && slice_in(value.string, "/exact-oauth.html", "/exact-oauth-worker.js"))
                    return refuse(error, format("Browser sign-in reserves {}", value.string));
            }
        }
        struct json route = OBJECT({TEXT("url"), json_text(TEXT("/exact-oauth.html"))},
                                   {TEXT("document"), json_text(callback)}, {TEXT("head_path"), json_bool(true)});
        PUSH(&rows.array, route);
        *table = json_print(rows);
    }
    slice_slice_map_put(files, callback, TEXT("<!doctype html><meta name=\"referrer\" content=\"no-referrer\">"
                                              "<link rel=\"icon\" href=\"data:,\"><title>Completing sign-in</title>"));
    slice_slice_map_put(files, script, (struct slice){worker, sizeof worker});
    return true;
}

bool web_account_runtime(struct web_projection *page, struct builder *out, struct slice *error) {
    const struct plan *plan = page->plan;
    if (!web_account_declared(plan))
        return true;
    struct web_auth_option web = {};
    TRY(auth_web_auth(&page->manifest->json, &web, error));
    if (!web.some)
        return refuse(error, TEXT("account sign-in on the web needs auth.web"));
    static const char source[] = {
#embed "../../../web/src/auth.js"
    };
    struct slice script = {source, sizeof source};
    bool settings = false, instances = false;
    bool app = page->esm || web_app_sources(page);
    EACH (slot, plan->slots)
        settings |= slot->persist && !slot->owner.some;
    EACH (mutation, plan->mutations)
        instances |= plan_slot(plan, mutation->slot)->owner.some;
    TRY(web_alternative(&script, TEXT("public"), web.value.pkce.some, error));
    TRY(web_alternative(&script, TEXT("settings"), settings, error));
    TRY(web_alternative(&script, TEXT("source-host"), app, error));
    TRY(web_alternative(&script, TEXT("partition"), settings || app, error));
    TRY(web_alternative(&script, TEXT("esm"), app, error));
    TRY(web_alternative(&script, TEXT("handlers"), true, error));
    TRY(web_alternative(&script, TEXT("current"), true, error));
    TRY(web_alternative(&script, TEXT("instances"), instances, error));
    TRY(web_alternative(&script, TEXT("observers"), instances, error));
    TRY(web_alternative(&script, TEXT("answers"), web_drops_answers(page), error));
    EACH (option, TEXTS(TEXT("development"), TEXT("routed")))
        TRY(web_alternative(&script, *option, false, error));

    // The browser carrier uses an AbortController for each active read and a
    // Map for keyed members. Retire both before the next account is visible.
    script = slice_replace(script, TEXT("gate.call(this,item)"), TEXT("gate.apply(this,arguments)"));
    script = slice_replace(script, TEXT("const state={value:row.decode(raw),"),
                           TEXT("row.active?.abort();const state={answered:row.key,value:row.decode(raw),"));
    if (plan->resource_pages.count)
        script = slice_replace(script, TEXT("resources.map(row=>row.value)"),
                               TEXT("resources.map(row=>row.pageLimit?null:row.value)"));
    script = slice_replace(script, TEXT("    Object.assign(row,blank);"),
                           TEXT("    row.active?.abort?.();"
                                "if(row.pageLimit){row.active?.controller?.abort();pageGate(row,i,false);continue}"
                                "if(row.members){for(const member of row.members.values())member.active?.abort();"
                                "row.members.clear();row.order=[];row.value=[];row.enabled=false;continue}"
                                "Object.assign(row,blank,{enabled:false,key:null});"));
    script = slice_replace(script, TEXT("m.value=accountUnsent["),
                           TEXT("for(const e of m.active)e.controller?.abort();m.pending=false;"
                                "m.value=accountUnsent["));
    // webFetch already decodes the original body. The mutation's apply callback
    // owns the turn and the controller marks a request that has left the page.
    script = slice_replace(script, TEXT("decodeReply(entry,reply)"), TEXT("reply"));
    script = slice_replace(script, TEXT("turn(apply(answer))"), TEXT("apply(answer)"));
    script = slice_replace(script, TEXT("entry.capability"), TEXT("entry.controller"));
    script = slice_replace(script, TEXT("entry.source===accountSign"), TEXT("entry.source.name===accountSign"));
    script = slice_replace_first(script, TEXT("/*account.sign-in*/-1"), TEXT("'exactSignIn'"));
    script = slice_replace_first(script, TEXT("/*account.sign-out*/-1"), TEXT("'exactSignOut'"));
    script = slice_replace_first(script, TEXT("/*account.rows*/[]"), indices(page, true));
    script = slice_replace_first(script, TEXT("/*account.scoped*/[]"), indices(page, false));
    script = slice_replace_first(script, TEXT("/*account.session*/''"), quoted(web.value.session));
    script = slice_replace_first(script, TEXT("/*account.issuer*/''"), quoted(web.value.issuer));
    script = slice_replace_first(script, TEXT("/*account.app*/''"), quoted(plan->app_id));
    put(out, TEXT("const $account=((commit,resources,mutations)=>{const r=document.body,forced=new Set();"
                  "function copy(s){const w=s.slice();if('mode'in s)w.mode=s.mode;return w}"
                  "function read(){return copy(state)}"
                  "function restore(s){const clean=copy(s);"));
    // The URL still names the same visit when another tab changes the account.
    if (plan->router.some)
        put_format(out, "clean[{}]=state[{}];", plan->router.value, plan->router.value);
    if (plan->visit_inputs.count)
        put(out, TEXT("$visitValues=new Map;"));
    put(out, TEXT("state=clean;if(typeof $frames!=='undefined'){"
                  "for(const f of $frames.values())for(const t of f.tasks)t.epoch++;$frames.clear();$free=[]}}"
                  "function release(){for(const row of resources)row.active?.abort?.()}"
                  "function land(){if(typeof writeLand==='function')writeLand()}"
                  "function turn(run){return commit(s=>{state=copy(s);run();"
                  "if(forced.size){const ids=[...forced];forced.clear();refresh(ids)}paint(state)})}"));
    if (settings)
        put(out, TEXT("function persistOpen(key){if(typeof $persistence!=='undefined')"
                      "$persistence.persistOpen(key)}"));
    if (app)
        put(out, TEXT("let $appMod,$appModP;function loadApp(load){const gen=accountGen;"
                      "if(accountHold)throw Error('login changed');"
                      "return $appModP?" "?=Promise.resolve().then(()=>{accountStill(gen);"
                      "if(accountSeenNow)throw Error('login pending');return load()})"
                      ".then(m=>{accountStill(gen);return $appMod=m})"
                      ".catch(e=>{if(gen===accountGen)$appModP=null;throw e})}"));
    put(out, script);
    if (web.value.pkce.some)
        put(out, public_client(&web.value));
    put(out, TEXT("return{gen:()=>accountGen,still:accountStill,confirmed:()=>!accountSeenNow&&!accountHold,"));
    if (app)
        put(out, TEXT("app:loadApp,source:accountSource,"));
    put(out, TEXT("send:accountSend,fetch:accountFetch,confirm:accountConfirm,receive:accountReceive,"
                  "leaving:()=>accountLeaving(true),held:()=>accountHold}})(turn,"));
    put(out, plan->resources.count || plan->mutations.count ? TEXT("resources,") : TEXT("[],"));
    put(out, plan->mutations.count ? TEXT("mutations);") : TEXT("[]);"));
    return true;
}
