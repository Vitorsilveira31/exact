// engine/core-fetch/src/lib.rs
#include "shared.h"

LIST(core_fetch_var_list, struct slice_json_pair);

struct push_arg_context {
    const struct plan *plan;
    const struct fetches_row *row;
    struct plan_value_list args;
    struct slice_option seal;
};

struct core_fetch_page_context {
    const struct plan *plan;
    uint32_t ty;
    struct u64_size_pair_bound_limit_result *left;
    struct u8_list body;
};

static void core_fetch_encode_entries(struct slice_json_ref_pair_list entries, struct u8_list *out,
                                      struct builder *num);
static void core_fetch_encode_json(const struct json *json, struct u8_list *out, struct builder *num);
static void core_fetch_put_json(struct u8_list *out, struct json value);
static int core_fetch_by_key(const void *a, const void *b);

static struct slice core_fetch_source(const struct plan *plan, const struct fetches_row *row) {
    return plan_str(plan, plan->sources.at[row->source].name);
}

// lib.rs:270-273
static struct core_data_failure core_fetch_shape_failure(const struct plan *plan,
                                                         const struct fetches_row *row, struct slice why) {
    return core_data_failure_new(
        TEXT("shape"), format("{}: the answer does not fit its type: {}", core_fetch_source(plan, row), why),
        (struct slice){});
}

static struct plan_value_core_data_failure_result core_fetch_answer_ok(struct plan_value value) {
    return (struct plan_value_core_data_failure_result){.ok = true, .value = value};
}

static struct plan_value_core_data_failure_result core_fetch_answer_err(struct core_data_failure error) {
    return (struct plan_value_core_data_failure_result){.ok = false, .error = error};
}

// lib.rs:111-118
static void core_fetch_default_header(struct slice_slice_pair_list *headers, struct slice key) {
    for (uint32_t i = 0; i < headers->count; i++) {
        if (slice_equal_ignore_case(headers->at[i].first, key))
            return;
    }
    PUSH(headers, ((struct slice_slice_pair){key, TEXT("application/json")}));
}

// lib.rs:102-108
static bool core_fetch_has_line_break(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (c == '\r' || c == '\n' || c == '\0')
            return true;
    }
    return false;
}

// lib.rs:62-80
static bool core_fetch_push_arg(const struct push_arg_context *c, struct slice name, bool url_encode,
                                struct builder *out) {
    struct slice_slice_pair_list parts = plan_fetch_parts(c->plan, c->row->params);
    uint32_t pos = NONE;
    for (uint32_t i = 0; i < parts.count; i++) {
        if (slice_equal(parts.at[i].first, name)) {
            pos = i;
            break;
        }
    }
    if (pos == NONE || pos >= c->args.count)
        return false;
    const struct plan_value *value = &c->args.at[pos];
    if (value->kind == PLAN_VALUE_NUMBER) {
        struct builder number = {};
        js_push_js(value->number, &number);
        struct slice text = built(&number);
        if (url_encode && slice_find(text, TEXT("+"), 0) != NONE)
            core_fetch_encode_into(text, out);
        else
            put(out, text);
    } else if (value->kind == PLAN_VALUE_BOOL) {
        put(out, value->bool_ ? TEXT("true") : TEXT("false"));
    } else {
        struct slice_option text = plan_value_as_str(value);
        if (!text.some)
            return false;
        if (url_encode)
            core_fetch_encode_into(text.value, out);
        else
            put(out, text.value);
    }
    return true;
}

static bool core_fetch_fill_url(void *context, struct slice name, struct builder *out) {
    return core_fetch_push_arg(context, name, true, out);
}

// lib.rs:91-100
static bool core_fetch_fill_header(void *context, struct slice part, struct builder *out) {
    const struct push_arg_context *c = context;
    struct slice secret = {};
    if (slice_strip_prefix(part, TEXT("secret:"), &secret)) {
        if (!c->seal.some)
            return false;
        put_byte(out, '\1');
        put(out, c->seal.value);
        put(out, secret);
        put_byte(out, '\1');
        return true;
    }
    return core_fetch_push_arg(c, part, false, out);
}

// lib.rs:37-46
struct core_data_failure core_fetch_failure(const struct plan *plan, const struct fetches_row *row,
                                            uint32_t ty, struct u8_list body) {
    struct plan_value value = {};
    struct js_value_declared_error error = {};
    if (declared_project(plan, row, ty, body, &value, &error))
        return core_data_failure_unspecified();
    switch (error.kind) {
    case JS_VALUE_DECLARED_ERROR_SHAPE:
        return core_data_failure_new(TEXT("shape"), error.shape, (struct slice){});
    case JS_VALUE_DECLARED_ERROR_DATA:
        return core_data_failure_new(TEXT("error"), error.data.first, error.data.second);
    case JS_VALUE_DECLARED_ERROR_UNAVAILABLE:
        return core_data_failure_new(TEXT("error"), error.unavailable, (struct slice){});
    }
    UNREACHABLE("a declared error has one of three kinds");
}

static struct plan_value_option_bool_pair core_fetch_reply_select(void *context,
                                                                  const struct select_selection *selection) {
    return select_listed(*(struct u8_list *)context, selection);
}

// lib.rs:310-318
static struct plan_value_option core_fetch_reply(const struct plan *plan, const struct fetches_row *row,
                                                 uint32_t ty, struct u8_list body,
                                                 const struct plan_value *held) {
    struct plan_value_option_bool_pair selected =
        core_fetch_with_selection_plan_value_bool(plan, row, ty, held, core_fetch_reply_select, &body);
    if (!selected.first.some || !listed_conforming(plan, ty, &selected.first.value, held, nullptr).some)
        return (struct plan_value_option){};
    return selected.first;
}

// lib.rs:16-21
const struct fetch_link CORE_FETCH_FETCHES = {
    .request = core_fetch_request,
    .page = nullptr,
    .reply = core_fetch_reply,
    .failure = nullptr,
};

// lib.rs:29-35
const struct fetch_failures REFUSAL_FAILURES = {
    .decode = core_fetch_failure,
    .http_reason = declared_http_refusal,
};
const struct fetch_link REFUSAL_FIELDS = {
    .request = core_fetch_request,
    .page = nullptr,
    .reply = core_fetch_reply,
    .failure = &REFUSAL_FAILURES,
};

// lib.rs:48-169
bool core_fetch_request(const struct plan *plan, const struct fetches_row *row, struct plan_value_list args,
                        struct slice_option seal, struct http_request *out, struct core_data_failure *error) {
    struct slice source = core_fetch_source(plan, row);
    if (slice_equal(plan_str(plan, row->origin), PLAN_SERVING_ORIGIN)) {
        *error = core_data_failure_new(TEXT("refused"), format("{}: {}", source, PLAN_MISSING_SERVING_ORIGIN),
                                       (struct slice){});
        return false;
    }
    struct push_arg_context context = {plan, row, args, seal};
    struct slice_option url = core_fetch_expand(plan_str(plan, row->url), core_fetch_fill_url, &context);
    if (!url.some) {
        *error = core_data_failure_new(
            TEXT("error"), format("{}: an argument its URL names is not text", source), (struct slice){});
        return false;
    }
    struct slice_slice_pair_list headers = {};
    struct slice_slice_pair_list parts = plan_fetch_parts(plan, row->headers);
    for (uint32_t i = 0; i < parts.count; i++) {
        struct slice name = parts.at[i].first;
        struct slice_option value = core_fetch_expand(parts.at[i].second, core_fetch_fill_header, &context);
        if (!value.some) {
            *error = core_data_failure_new(TEXT("refused"),
                                           format("{}: the kept secret `` its header `{}` names is absent or "
                                                  "not granted, so nothing was sent",
                                                  source, name),
                                           (struct slice){});
            return false;
        }
        if (core_fetch_has_line_break(value.value)) {
            *error = core_data_failure_new(
                TEXT("error"), format("{}: the header `{}` would have a line break", source, name),
                (struct slice){});
            return false;
        }
        PUSH(&headers, ((struct slice_slice_pair){name, value.value}));
    }
    core_fetch_default_header(&headers, TEXT("Accept"));
    struct u8_list body = {};
    struct slice encoding = plan_str(plan, row->body);
    if (encoding.length) {
        const struct sources_row *signature = &plan->sources.at[row->source];
        struct plan_shapes shapes = plan_shapes_new(plan);
        struct core_fetch_var_list vars = {};
        struct slice_slice_pair_list fields = plan_fetch_parts(plan, row->params);
        struct u32_list params = source_params_range_iter(signature->params);
        uint32_t count = fields.count;
        if (args.count < count)
            count = args.count;
        if (params.count < count)
            count = params.count;
        for (uint32_t i = 0; i < count; i++) {
            struct slice name = fields.at[i].first;
            if (!plan_fetch_body_carries(plan, row, name))
                continue;
            struct js_value_shape shape = {};
            struct slice why = {};
            if (!plan_shapes_shape(&shapes, plan_source_param(plan, params.at[i])->ty, &shape, &why)) {
                *error = core_data_failure_new(TEXT("error"), why, (struct slice){});
                return false;
            }
            struct json val = {};
            if (!js_value_to_json(&args.at[i], &shape, &val, &why)) {
                *error = core_data_failure_new(TEXT("error"), format("{}: `{}`: {}", source, name, why),
                                               (struct slice){});
                return false;
            }
            PUSH(&vars, ((struct slice_json_pair){name, val}));
        }
        // Keys out of order are sorted, and of equal keys the last value is kept.
        bool unordered = false;
        for (uint32_t i = 1; i < vars.count; i++)
            unordered |= slice_compare(vars.at[i - 1].first, vars.at[i].first) >= 0;
        if (unordered) {
            SORT(&vars, core_fetch_by_key);
            uint32_t kept = 0;
            for (uint32_t i = 0; i < vars.count; i++) {
                if (kept && slice_equal(vars.at[kept - 1].first, vars.at[i].first))
                    SWAP(&vars.at[kept - 1].second, &vars.at[i].second);
                else
                    vars.at[kept++] = vars.at[i];
            }
            vars.count = kept;
        }
        struct builder num = {};
        bool graphql = slice_is(encoding, "graphql");
        struct slice doc = graphql ? plan_str(plan, row->document) : (struct slice){};
        if (graphql) {
            EXTEND(&body, bytes_of_text(TEXT("{\"query\":")));
            core_fetch_put_json(&body, json_text(doc));
            EXTEND(&body, bytes_of_text(TEXT(",\"variables\":")));
        }
        struct slice_json_ref_pair_list refs = {};
        for (uint32_t i = 0; i < vars.count; i++)
            PUSH(&refs, ((struct slice_json_ref_pair){vars.at[i].first, &vars.at[i].second}));
        core_fetch_encode_entries(refs, &body, &num);
        if (graphql)
            PUSH(&body, '}');
        core_fetch_default_header(&headers, TEXT("Content-Type"));
    }
    *out = (struct http_request){
        .method = plan_str(plan, row->method),
        .url = url.value,
        .headers = headers,
        .body = body,
    };
    return true;
}

// lib.rs:171-182
struct slice_option core_fetch_expand(struct slice template,
                                      bool (*fill)(void *context, struct slice, struct builder *),
                                      void *context) {
    struct builder out = {};
    struct slice rest = template;
    struct slice text = {};
    struct slice argument = {};
    struct slice name = {};
    struct slice tail = {};
    while (slice_split_once(rest, TEXT("{"), &text, &argument)) {
        put(&out, text);
        if (!slice_split_once(argument, TEXT("}"), &name, &tail))
            return (struct slice_option){};
        if (!fill(context, name, &out))
            return (struct slice_option){};
        rest = tail;
    }
    put(&out, rest);
    return (struct slice_option){true, built(&out)};
}

// lib.rs:184-196
void core_fetch_encode_into(struct slice text, struct builder *out) {
    static const char HEX[] = "0123456789ABCDEF";
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t b = (uint8_t)text.at[i];
        if (is_ascii_alphanumeric(b) || b == '-' || b == '.' || b == '_' || b == '~') {
            put_byte(out, (char)b);
        } else {
            put_byte(out, '%');
            put_byte(out, HEX[b >> 4]);
            put_byte(out, HEX[b & 0x0f]);
        }
    }
}

// Writes a JSON value of any kind as `serde_json` writes it.
static void core_fetch_put_json(struct u8_list *out, struct json value) {
    struct builder text = {};
    json_put(&text, value);
    EXTEND(out, bytes_of_text(built(&text)));
}

static int core_fetch_by_key(const void *a, const void *b) {
    return slice_compare(((const struct slice_json_pair *)a)->first,
                         ((const struct slice_json_pair *)b)->first);
}

// lib.rs:198-213
static void core_fetch_encode_entries(struct slice_json_ref_pair_list entries, struct u8_list *out,
                                      struct builder *num) {
    PUSH(out, '{');
    for (uint32_t i = 0; i < entries.count; i++) {
        if (i > 0)
            PUSH(out, ',');
        core_fetch_put_json(out, json_text(entries.at[i].first));
        PUSH(out, ':');
        core_fetch_encode_json(entries.at[i].second, out, num);
    }
    PUSH(out, '}');
}

static double core_fetch_as_f64(const struct json *json) {
    switch (json->kind) {
    case JSON_UNSIGNED:
        return (double)json->whole;
    case JSON_SIGNED:
        return (double)json->negative;
    default:
        return json->number;
    }
}

// lib.rs:215-237
static void core_fetch_encode_json(const struct json *json, struct u8_list *out, struct builder *num) {
    switch (json->kind) {
    case JSON_UNSIGNED:
    case JSON_SIGNED:
    case JSON_DOUBLE:
        *num = (struct builder){};
        js_push_js(core_fetch_as_f64(json), num);
        EXTEND(out, bytes_of_text(built(num)));
        return;
    case JSON_ARRAY:
        PUSH(out, '[');
        for (uint32_t i = 0; i < json->array.count; i++) {
            if (i > 0)
                PUSH(out, ',');
            core_fetch_encode_json(&json->array.at[i], out, num);
        }
        PUSH(out, ']');
        return;
    case JSON_OBJECT: {
        struct slice_json_ref_pair_list fields = {};
        for (uint32_t i = 0; i < json->object.count; i++)
            PUSH(&fields, ((struct slice_json_ref_pair){json->object.at[i].key, &json->object.at[i].value}));
        core_fetch_encode_entries(fields, out, num);
        return;
    }
    default:
        core_fetch_put_json(out, *json);
        return;
    }
}

// lib.rs:239-248
struct fetch_link core_fetch_with_pages(struct fetch_link link) {
    link.page = core_fetch_page;
    return link;
}

// lib.rs:257-268
static struct plan_value_option_select_counts_pair core_fetch_page_select(
    void *context, const struct select_selection *selection) {
    const struct core_fetch_page_context *c = context;
    struct bound_page policy = {c->plan, c->ty, c->left};
    return select_with(c->body, selection, policy);
}

// lib.rs:250-308
struct plan_value_core_data_failure_result core_fetch_page(const struct plan *plan,
                                                           const struct fetches_row *row, uint32_t ty,
                                                           struct u8_list body, struct u64_size_pair budget) {
    struct u64_size_pair_bound_limit_result left = {.ok = true, .value = budget};
    struct core_fetch_page_context context = {plan, ty, &left, body};
    struct plan_value_option value = core_fetch_with_selection_plan_value_select_counts(
                                         plan, row, ty, nullptr, core_fetch_page_select, &context)
                                         .first;
    if (!left.ok && left.error.kind == BOUND_LIMIT_AGGREGATE)
        return core_fetch_answer_err(core_data_failure_page_limit());
    if (left.ok && value.some && plan_value_conforms(&value.value, plan, ty))
        return core_fetch_answer_ok(value.value);
    if (!left.ok)
        return core_fetch_answer_err(core_fetch_shape_failure(
            plan, row, format("list exceeds the declared maximum {}", left.error.list)));
    if (value.some)
        return core_fetch_answer_err(core_fetch_shape_failure(plan, row, mismatch(plan, &value.value, ty)));
    struct json json = {};
    struct slice error = {};
    if (!json_parse(text_of_bytes(body), &json, &error))
        return core_fetch_answer_err(core_data_failure_new(
            TEXT("error"), format("{}: the reply is not JSON: {}", core_fetch_source(plan, row), error),
            (struct slice){}));
    if (slice_is(plan_str(plan, row->body), "graphql")) {
        struct slice_slice_pair_option graphql = declared_graphql_error(&json);
        if (graphql.some)
            return core_fetch_answer_err(core_data_failure_new(
                TEXT("error"), format("{}: {}", core_fetch_source(plan, row), graphql.value.first),
                graphql.value.second));
    }
    struct slice path = plan_str(plan, row->pointer);
    struct slice why = declared_pointer(&json, path) == nullptr
                           ? format("the reply has nothing at `{}`", path)
                           : format("the reply does not match {}", plan_str(plan, plan_type(plan, ty)->name));
    return core_fetch_answer_err(core_fetch_shape_failure(plan, row, why));
}

// lib.rs:410-442 (the selection that `with_selection` builds; None when it refuses)
static bool core_fetch_selection(const struct plan *plan, const struct fetches_row *row, uint32_t ty,
                                 const struct plan_value *held, struct select_selection *selection) {
    struct js_value_shape shape = {};
    struct slice error = {};
    if (!js_value_shape_from_plan(plan, ty, &shape, &error))
        return false;
    struct slice path = plan_str(plan, row->pointer);
    struct slice_list pointer = {};
    if (path.length) {
        struct slice tokens = {};
        if (!slice_strip_prefix(path, TEXT("/"), &tokens))
            return false;
        struct slice_list parts = slice_split(tokens, TEXT("/"));
        for (uint32_t i = 0; i < parts.count; i++)
            PUSH(&pointer, declared_pointer_token(parts.at[i]));
    }
    *selection = (struct select_selection){
        .pointer = pointer,
        .shape = BOX(shape),
        .errors = slice_is(plan_str(plan, row->body), "graphql"),
        .held = held,
    };
    return true;
}

// lib.rs:410-442
struct plan_value_option_bool_pair core_fetch_with_selection_plan_value_bool(
    const struct plan *plan, const struct fetches_row *row, uint32_t ty, const struct plan_value *held,
    struct plan_value_option_bool_pair (*f)(void *context, const struct select_selection *), void *context) {
    struct select_selection selection = {};
    if (!core_fetch_selection(plan, row, ty, held, &selection))
        return (struct plan_value_option_bool_pair){};
    return f(context, &selection);
}

// lib.rs:410-442
struct plan_value_option_select_counts_pair core_fetch_with_selection_plan_value_select_counts(
    const struct plan *plan, const struct fetches_row *row, uint32_t ty, const struct plan_value *held,
    struct plan_value_option_select_counts_pair (*f)(void *context, const struct select_selection *),
    void *context) {
    struct select_selection selection = {};
    if (!core_fetch_selection(plan, row, ty, held, &selection))
        return (struct plan_value_option_select_counts_pair){};
    return f(context, &selection);
}
