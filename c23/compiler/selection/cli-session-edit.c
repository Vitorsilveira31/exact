// session/src/cli.rs set_token, set_style and undo handlers
#include "cli-session-internal.h"
#include "../base/file.h"

static struct json no_app_diag(void) {
    struct json diagnostic =
        cli_session_explained(&SESSION_NO_APP, TEXT("no app.contract in the current directory"));
    json_set(&diagnostic, TEXT("expected"), json_text(TEXT("an app directory")));
    return diagnostic;
}

static const struct json *arg(const struct cli_session_params *params, struct slice name) {
    const struct json *value = json_get(&params->args, name);
    return value && value->kind != JSON_NULL ? value : nullptr;
}

static struct slice arg_text(const struct cli_session_params *params, struct slice name) {
    const struct json *value = arg(params, name);
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool connect_for(const struct cli_session_params *params, struct session_client *client,
                        struct json *diagnostic) {
    if (!path_is_file(path_join(params->cwd, TEXT("app.contract")))) {
        *diagnostic = no_app_diag();
        return false;
    }
    if (!cli_session_connect_at(params->cwd, params->op->verb, client)) {
        *diagnostic = cli_session_not_running_diag();
        return false;
    }
    return true;
}

static struct cli_outcome host_edit_outcome(struct session_client *client, struct json answer,
                                            bool token, bool undo, struct json *diagnostic) {
    const struct json *edited = json_get(&answer, TEXT("edited"));
    if (!edited || edited->kind != JSON_OBJECT) {
        const struct json *host_value = json_get(&answer, TEXT("host"));
        if (host_value) {
            struct json answered = {}, host_diag = {};
            if (!cli_session_host_answer(host_value, &answered, &host_diag)) {
                *diagnostic = host_diag;
                return (struct cli_outcome){};
            }
            *diagnostic = cli_session_internal_diag(
                format("the host answered another kind: {}", json_print(answered)));
            return (struct cli_outcome){};
        }
        *diagnostic = cli_session_internal_diag(
            format("an answer of another kind: {}", json_print(answer)));
        return (struct cli_outcome){};
    }
    const struct json *host_answer = json_get(edited, TEXT("host"));
    const struct json *diff = json_get(edited, TEXT("diff"));
    const struct json *edit = json_get(edited, TEXT("edit"));
    const struct json *design = json_get(edited, TEXT("design"));
    const struct json *place = json_get(edited, TEXT("place"));
    const struct json *undid = json_get(edited, TEXT("undid"));
    struct json answered = {}, host_diag = {};
    if (!host_answer || !cli_session_host_answer(host_answer, &answered, &host_diag)) {
        *diagnostic = host_diag.kind ? host_diag
                                     : cli_session_internal_diag(TEXT("the host answered another kind"));
        return (struct cli_outcome){};
    }
    const struct json *applied_value = nullptr;
    if (answered.kind == JSON_OBJECT) {
        applied_value = json_get(&answered, TEXT("token_set"));
        if (!applied_value)
            applied_value = json_get(&answered, TEXT("style_set"));
    }
    if (!applied_value || applied_value->kind != JSON_STRING) {
        *diagnostic = cli_session_internal_diag(
            format("the host answered another kind: {}", json_print(answered)));
        return (struct cli_outcome){};
    }
    struct json result = json_object();
    json_set(&result, TEXT("checkpoint"), json_text(client->checkpoint));
    if (undo) {
        if (!place || !undid) {
            *diagnostic = cli_session_internal_diag(TEXT("the host did not return a place or undid"));
            return (struct cli_outcome){};
        }
        json_set(&result, TEXT("applied"), *applied_value);
        json_set(&result, TEXT("place"), *place);
        json_set(&result, TEXT("undid"), *undid);
    } else if (token) {
        json_set(&result, TEXT("applied"), *applied_value);
        if (design)
            json_set(&result, TEXT("design"), *design);
    } else {
        if (!place) {
            *diagnostic = cli_session_internal_diag(TEXT("the host did not return a place"));
            return (struct cli_outcome){};
        }
        json_set(&result, TEXT("applied"), *applied_value);
        json_set(&result, TEXT("place"), *place);
    }
    json_set(&result, TEXT("diff"), diff ? *diff : json_array((struct json_list){}));
    json_set(&result, TEXT("edit"), edit ? *edit : json_text(TEXT("")));
    struct builder text = {};
    if (diff && diff->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < diff->array.count; i++) {
            if (i)
                put_byte(&text, '\n');
            if (diff->array.at[i].kind == JSON_STRING)
                put(&text, diff->array.at[i].string);
        }
    put_byte(&text, '\n');
    return cli_outcome_new(result, built(&text));
}

struct cli_outcome cli_session_set_token_verb(const struct cli_session_params *params) {
    struct slice name = params->has_target ? params->target : (struct slice){};
    struct slice value = arg_text(params, TEXT("value"));
    struct slice range_bounds = arg_text(params, TEXT("in"));
    struct slice step = arg_text(params, TEXT("step"));
    if (!range_bounds.length && step.length)
        return cli_session_refused_one(
            cli_session_explained(&SESSION_REFUSED,
                                  format("`{}`: supply --in low..high with --step", name)));
    if (range_bounds.length && !(params->has_host && slice_is(params->host, "web")))
        return cli_session_refused_one(
            cli_session_explained(&SESSION_REFUSED,
                                  format("`{}`: use set-token web to supply a dial range", name)));
    struct session_client client = {};
    struct json diagnostic = {};
    if (!connect_for(params, &client, &diagnostic))
        return cli_session_refused_one(diagnostic);
    if (!params->has_host) {
        return cli_session_refused_one(
            cli_session_explained(&SESSION_REFUSED, TEXT("engine token edits are not ported yet")));
    }
    struct json fields = json_object();
    json_set(&fields, TEXT("host"), json_text(params->host));
    json_set(&fields, TEXT("name"), json_text(name));
    json_set(&fields, TEXT("value"), json_text(value));
    if (range_bounds.length) {
        struct json dial_range = json_object();
        json_set(&dial_range, TEXT("bounds"), json_text(range_bounds));
        json_set(&dial_range, TEXT("step"), step.length ? json_text(step) : json_null());
        json_set(&fields, TEXT("range"), dial_range);
    } else {
        json_set(&fields, TEXT("range"), json_null());
    }
    struct json op = OBJECT({TEXT("edit_host_token"), fields});
    struct json answer = {};
    bool ok = cli_session_call_answer(&client, op, &answer, &diagnostic);
    if (!ok) {
        if (slice_is(cli_session_member_text(&diagnostic, TEXT("id")), "cli.host-unsupported"))
            json_set(&diagnostic, TEXT("host_fact"),
                     OBJECT({TEXT("host"), json_text(params->host)},
                            {TEXT("fact"), json_text(TEXT("the session holds no host by this name"))}));
        return cli_session_outcome_or_refused(&client, false, (struct cli_outcome){}, diagnostic);
    }
    struct cli_outcome outcome = host_edit_outcome(&client, answer, true, false, &diagnostic);
    return cli_session_outcome_or_refused(&client, diagnostic.kind == JSON_NULL || !diagnostic.kind,
                                         outcome, diagnostic);
}

struct cli_outcome cli_session_undo_verb(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!connect_for(params, &client, &diagnostic))
        return cli_session_refused_one(diagnostic);
    struct slice host = params->has_host ? params->host : TEXT("web");
    struct json fields = json_object();
    json_set(&fields, TEXT("host"), json_text(host));
    struct slice expect = arg_text(params, TEXT("expect"));
    json_set(&fields, TEXT("expect"), expect.length ? json_text(expect) : json_null());
    struct json op = OBJECT({TEXT("undo_host"), fields});
    struct json answer = {};
    bool ok = cli_session_call_answer(&client, op, &answer, &diagnostic);
    if (!ok) {
        if (slice_is(cli_session_member_text(&diagnostic, TEXT("id")), "cli.host-unsupported"))
            json_set(&diagnostic, TEXT("host_fact"),
                     OBJECT({TEXT("host"), json_text(params->host)},
                            {TEXT("fact"), json_text(TEXT("the session holds no host by this name"))}));
        return cli_session_outcome_or_refused(&client, false, (struct cli_outcome){}, diagnostic);
    }
    struct cli_outcome outcome = host_edit_outcome(&client, answer, false, true, &diagnostic);
    return cli_session_outcome_or_refused(&client, !diagnostic.kind, outcome, diagnostic);
}

struct cli_outcome cli_session_set_style_verb(const struct cli_session_params *params) {
    const struct json *value_json = arg(params, TEXT("value"));
    bool remove = cli_session_argv_flag(params, TEXT("remove"));
    if ((value_json != nullptr) == remove)
        return cli_session_refused_one(
            cli_session_explained(&SESSION_REFUSED,
                                  TEXT("Use exactly one of --value and --remove.")));
    struct session_client client = {};
    struct json diagnostic = {};
    if (!connect_for(params, &client, &diagnostic))
        return cli_session_refused_one(diagnostic);
    if (!params->has_host) {
        return cli_session_refused_one(
            cli_session_explained(&SESSION_REFUSED, TEXT("engine style edits are not ported yet")));
    }
    struct slice property = arg_text(params, TEXT("property"));
    struct json fields = json_object();
    json_set(&fields, TEXT("host"), json_text(params->host));
    json_set(&fields, TEXT("test_id"),
             params->has_target ? json_text(params->target) : json_null());
    json_set(&fields, TEXT("property"), json_text(property));
    if (remove) {
        json_set(&fields, TEXT("value"), json_null());
        json_set(&fields, TEXT("remove"), json_bool(true));
    } else {
        struct slice value = value_json && value_json->kind == JSON_STRING
                                 ? value_json->string : (struct slice){};
        json_set(&fields, TEXT("value"), json_text(value));
        json_set(&fields, TEXT("remove"), json_bool(false));
    }
    struct slice expect = arg_text(params, TEXT("expect"));
    json_set(&fields, TEXT("expect"), expect.length ? json_text(expect) : json_null());
    struct json op = OBJECT({TEXT("edit_style"), fields});
    struct json answer = {};
    bool ok = cli_session_call_answer(&client, op, &answer, &diagnostic);
    if (!ok) {
        if (slice_is(cli_session_member_text(&diagnostic, TEXT("id")), "cli.host-unsupported"))
            json_set(&diagnostic, TEXT("host_fact"),
                     OBJECT({TEXT("host"), json_text(params->host)},
                            {TEXT("fact"), json_text(TEXT("the session holds no host by this name"))}));
        return cli_session_outcome_or_refused(&client, false, (struct cli_outcome){}, diagnostic);
    }
    struct cli_outcome outcome = host_edit_outcome(&client, answer, false, false, &diagnostic);
    return cli_session_outcome_or_refused(&client, !diagnostic.kind, outcome, diagnostic);
}
