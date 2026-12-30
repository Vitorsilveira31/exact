// js/value/src/declared.rs
#include "js-value.h"

static const struct slice GRAPHQL_REASON_KEYS_1[] = {TEXT("code"), TEXT("errorCode")};
static const struct slice_list GRAPHQL_REASON_KEYS = {(void *)GRAPHQL_REASON_KEYS_1, 2, 0};

static bool declared_project_dom(const struct plan *plan, const struct fetches_row *row, uint32_t ty,
                                 struct u8_list body, struct plan_value *out,
                                 struct js_value_declared_error *error);
static struct scalar_list declared_decoded_chars(struct slice token);

static struct slice graphql_failed(void) {
    return TEXT("the GraphQL operation failed");
}

// The `Error::Shape` of a value that does not fit its type.
static bool declared_shape(struct slice source, struct slice why, struct js_value_declared_error *error) {
    *error = (struct js_value_declared_error){
        .kind = JS_VALUE_DECLARED_ERROR_SHAPE,
        .shape = format("{}: the answer does not fit its type: {}", source, why),
    };
    return false;
}

static bool declared_data(struct slice message, struct slice reason, struct js_value_declared_error *error) {
    *error =
        (struct js_value_declared_error){.kind = JS_VALUE_DECLARED_ERROR_DATA, .data = {message, reason}};
    return false;
}

static bool declared_unavailable(struct slice why, struct js_value_declared_error *error) {
    *error =
        (struct js_value_declared_error){.kind = JS_VALUE_DECLARED_ERROR_UNAVAILABLE, .unavailable = why};
    return false;
}

// A projection's result as the `Some` of a pointer step's output.
static struct plan_value_slice_result_option project_option(bool ok, struct plan_value value,
                                                            struct slice error) {
    struct plan_value_slice_result result = {.ok = ok};
    if (ok)
        result.value = value;
    else
        result.error = error;
    return (struct plan_value_slice_result_option){true, result};
}

// Whether `chars` holds the characters of `text`, in order.
static bool declared_chars_equal(struct scalar_list chars, struct slice text) {
    uint32_t i = 0;
    for (uint32_t offset = 0; offset < text.length;) {
        if (i >= chars.count || chars.at[i] != next_code_point(text, &offset))
            return false;
        i++;
    }
    return i == chars.count;
}

// The number reader of the declared sources: serde_json's `from_str::<f64>(text).ok()`.
static struct f64_option declared_serde_float(struct slice text) {
    struct f64_option out = {};
    out.some = slice_f64(text, &out.value);
    return out;
}

// declared.rs:373-376
struct slice_slice_pair_option pointer_step_split(const struct pointer_step *self) {
    struct slice rest = {};
    if (!slice_strip_prefix(self->pointer, TEXT("/"), &rest))
        return (struct slice_slice_pair_option){};
    uint32_t end = slice_find(rest, TEXT("/"), 0);
    if (end == NONE)
        end = rest.length;
    return (struct slice_slice_pair_option){true, {slice_to(rest, end), slice_from(rest, end)}};
}

// declared.rs:378-384
struct pointer_step pointer_step_child(const struct pointer_step *self, struct slice pointer) {
    return (struct pointer_step){.project = self->project, .pointer = pointer, .errors = nullptr};
}

// declared.rs:389-389
struct f64_option (*const POINTER_STEP_READ_FLOAT)(struct slice) = declared_serde_float;

// declared.rs:391-393
struct plan_value_slice_result_option pointer_step_null(struct pointer_step self) {
    if (self.pointer.length)
        return (struct plan_value_slice_result_option){};
    struct plan_value value = {};
    struct slice error = {};
    bool ok = plan_project_null(self.project, &value, &error);
    return project_option(ok, value, error);
}

// declared.rs:394-396
struct plan_value_slice_result_option pointer_step_bool(struct pointer_step self, bool value) {
    if (self.pointer.length)
        return (struct plan_value_slice_result_option){};
    struct plan_value result = {};
    struct slice error = {};
    bool ok = plan_project_bool(self.project, value, &result, &error);
    return project_option(ok, result, error);
}

// declared.rs:397-399
struct plan_value_slice_result_option pointer_step_number(struct pointer_step self,
                                                          struct json_number value) {
    if (self.pointer.length)
        return (struct plan_value_slice_result_option){};
    struct plan_value result = {};
    struct slice error = {};
    bool ok = plan_project_number(self.project, value, &result, &error);
    return project_option(ok, result, error);
}

// declared.rs:400-402
struct plan_value_slice_result_option pointer_step_string(struct pointer_step self, struct slice value) {
    if (self.pointer.length)
        return (struct plan_value_slice_result_option){};
    struct plan_value result = {};
    struct slice error = {};
    bool ok = plan_project_string(self.project, value, &result, &error);
    return project_option(ok, result, error);
}

// declared.rs:404-421
bool pointer_step_array(struct pointer_step self, struct parse_items *items,
                        struct plan_value_slice_result_option *out, struct js_value_parse_error *error) {
    struct slice_slice_pair_option split = pointer_step_split(&self);
    if (!split.some) {
        struct plan_value_slice_result result = {};
        TRY(plan_project_array(self.project, items, &result, error));
        *out = (struct plan_value_slice_result_option){true, result};
        return true;
    }
    struct slice head = split.value.first;
    struct slice tail = split.value.second;
    struct size_option index = declared_array_index(head);
    if (!index.some) {
        TRY(parse_items_skip_remaining(items, POINTER_STEP_READ_FLOAT, error));
        *out = (struct plan_value_slice_result_option){};
        return true;
    }
    for (size_t i = 0; i < index.value; i++) {
        bool skipped = false;
        TRY(parse_items_skip_next(items, POINTER_STEP_READ_FLOAT, &skipped, error));
        if (!skipped) {
            *out = (struct plan_value_slice_result_option){};
            return true;
        }
    }
    struct plan_value_slice_result_option_option next = {};
    TRY(parse_items_next_pointer_step(items, pointer_step_child(&self, tail), &next, error));
    struct plan_value_slice_result_option found =
        next.some ? next.value : (struct plan_value_slice_result_option){};
    TRY(parse_items_skip_remaining(items, POINTER_STEP_READ_FLOAT, error));
    *out = found;
    return true;
}

// declared.rs:423-444
bool pointer_step_object(struct pointer_step self, struct parse_members *members,
                         struct plan_value_slice_result_option *out, struct js_value_parse_error *error) {
    struct slice_slice_pair_option split = pointer_step_split(&self);
    if (!split.some) {
        struct plan_value_slice_result result = {};
        TRY(plan_project_object(self.project, members, &result, error));
        *out = (struct plan_value_slice_result_option){true, result};
        return true;
    }
    struct slice head = split.value.first;
    struct slice tail = split.value.second;
    bool escaped = slice_contains(head, TEXT("~"));
    struct plan_value_slice_result_option found = {};
    for (;;) {
        struct slice_option key = {};
        TRY(parse_members_key(members, &key, error));
        if (!key.some)
            break;
        bool matches = escaped ? declared_chars_equal(declared_decoded_chars(head), key.value)
                               : slice_equal(head, key.value);
        if (matches) {
            TRY(parse_members_value_pointer_step(members, pointer_step_child(&self, tail), &found, error));
        } else if (self.errors && slice_is(key.value, "errors")) {
            struct slice_slice_pair_option errors = {};
            TRY(parse_members_value_gql_errors(members, (struct gql_errors){}, &errors, error));
            *self.errors = errors;
        } else {
            TRY(parse_members_skip_value(members, POINTER_STEP_READ_FLOAT, error));
        }
    }
    *out = found;
    return true;
}

// declared.rs:450-450
struct f64_option (*const GQL_FIRST_ERROR_READ_FLOAT)(struct slice) = declared_serde_float;

// declared.rs:451-453
struct slice_slice_pair gql_first_error_null(struct gql_first_error self) {
    (void)self;
    return (struct slice_slice_pair){graphql_failed(), TEXT("")};
}

// declared.rs:454-456
struct slice_slice_pair gql_first_error_bool(struct gql_first_error self, bool arg1) {
    (void)self;
    (void)arg1;
    return (struct slice_slice_pair){graphql_failed(), TEXT("")};
}

// declared.rs:457-459
struct slice_slice_pair gql_first_error_number(struct gql_first_error self, struct json_number arg1) {
    (void)self;
    (void)arg1;
    return (struct slice_slice_pair){graphql_failed(), TEXT("")};
}

// declared.rs:460-462
struct slice_slice_pair gql_first_error_string(struct gql_first_error self, struct slice arg1) {
    (void)self;
    (void)arg1;
    return (struct slice_slice_pair){graphql_failed(), TEXT("")};
}

// declared.rs:463-466
bool gql_first_error_array(struct gql_first_error self, struct parse_items *items,
                           struct slice_slice_pair *out, struct js_value_parse_error *error) {
    (void)self;
    TRY(parse_items_skip_remaining(items, GQL_FIRST_ERROR_READ_FLOAT, error));
    *out = (struct slice_slice_pair){graphql_failed(), TEXT("")};
    return true;
}

// declared.rs:467-484
bool gql_first_error_object(struct gql_first_error self, struct parse_members *members,
                            struct slice_slice_pair *out, struct js_value_parse_error *error) {
    (void)self;
    struct slice_option message = {};
    struct slice_option code = {};
    for (;;) {
        struct slice_option key = {};
        TRY(parse_members_key(members, &key, error));
        if (!key.some)
            break;
        if (slice_is(key.value, "message")) {
            TRY(parse_members_value_declared_text(
                members, (struct declared_text){.kind = DECLARED_TEXT_VALUE}, &message, error));
        } else if (slice_is(key.value, "extensions")) {
            struct declared_text reason = {
                .kind = DECLARED_TEXT_MEMBER,
                .member = {GRAPHQL_REASON_KEYS.at[0], {true, GRAPHQL_REASON_KEYS.at[1]}},
            };
            TRY(parse_members_value_declared_text_true(members, reason, &code, error));
        } else {
            TRY(parse_members_skip_value(members, GQL_FIRST_ERROR_READ_FLOAT, error));
        }
    }
    *out = (struct slice_slice_pair){message.some ? message.value : graphql_failed(),
                                     code.some ? code.value : TEXT("")};
    return true;
}

// declared.rs:490-490
struct f64_option (*const GQL_ERRORS_READ_FLOAT)(struct slice) = declared_serde_float;

// declared.rs:491-493
struct slice_slice_pair_option gql_errors_null(struct gql_errors self) {
    (void)self;
    return (struct slice_slice_pair_option){};
}

// declared.rs:494-496
struct slice_slice_pair_option gql_errors_bool(struct gql_errors self, bool arg1) {
    (void)self;
    (void)arg1;
    return (struct slice_slice_pair_option){};
}

// declared.rs:497-499
struct slice_slice_pair_option gql_errors_number(struct gql_errors self, struct json_number arg1) {
    (void)self;
    (void)arg1;
    return (struct slice_slice_pair_option){};
}

// declared.rs:500-502
struct slice_slice_pair_option gql_errors_string(struct gql_errors self, struct slice arg1) {
    (void)self;
    (void)arg1;
    return (struct slice_slice_pair_option){};
}

// declared.rs:503-509
bool gql_errors_array(struct gql_errors self, struct parse_items *items, struct slice_slice_pair_option *out,
                      struct js_value_parse_error *error) {
    (void)self;
    struct slice_slice_pair_option first = {};
    TRY(parse_items_next_gql_first_error(items, (struct gql_first_error){}, &first, error));
    if (first.some)
        TRY(parse_items_skip_remaining(items, GQL_ERRORS_READ_FLOAT, error));
    *out = first;
    return true;
}

// declared.rs:510-513
bool gql_errors_object(struct gql_errors self, struct parse_members *members,
                       struct slice_slice_pair_option *out, struct js_value_parse_error *error) {
    (void)self;
    TRY(parse_members_skip_remaining(members, GQL_ERRORS_READ_FLOAT, error));
    *out = (struct slice_slice_pair_option){};
    return true;
}

// declared.rs:516-540
static bool declared_project_dom(const struct plan *plan, const struct fetches_row *row, uint32_t ty,
                                 struct u8_list body, struct plan_value *out,
                                 struct js_value_declared_error *error) {
    struct slice source = plan_str(plan, plan->sources.at[row->source].name);
    struct json json = {};
    struct slice parse_error = {};
    if (!json_parse((struct slice){(const char *)body.at, body.count}, &json, &parse_error))
        return declared_data(format("{}: the reply is not JSON: {}", source, parse_error), TEXT(""), error);
    if (slice_is(plan_str(plan, row->body), "graphql")) {
        struct slice_slice_pair_option graphql = declared_graphql_error(&json);
        if (graphql.some)
            return declared_data(format("{}: {}", source, graphql.value.first), graphql.value.second, error);
    }
    struct slice pointer = plan_str(plan, row->pointer);
    const struct json *at = declared_pointer(&json, pointer);
    if (!at)
        return declared_shape(source, format("the reply has nothing at `{}`", pointer), error);
    struct js_value_shape shape = {};
    struct slice shape_error = {};
    if (!js_value_shape_from_plan(plan, ty, &shape, &shape_error))
        return declared_unavailable(shape_error, error);
    struct plan_value value = {};
    struct slice project_error = {};
    if (!js_value_project_json(at, &shape, &value, &project_error))
        return declared_shape(source, project_error, error);
    if (!plan_value_conforms(&value, plan, ty))
        return declared_shape(source, mismatch(plan, &value, ty), error);
    *out = value;
    return true;
}

// declared.rs:542-576
bool declared_project(const struct plan *plan, const struct fetches_row *row, uint32_t ty,
                      struct u8_list body, struct plan_value *out, struct js_value_declared_error *error) {
    struct slice source = plan_str(plan, plan->sources.at[row->source].name);
    bool is_graphql = slice_is(plan_str(plan, row->body), "graphql");
    struct slice pointer = plan_str(plan, row->pointer);
    // The tree handles selections that also need the same value for GraphQL
    // errors, and supplies the original diagnostics for invalid input.
    struct slice_list parts = slice_split(pointer, TEXT("/"));
    bool errors_pointer = parts.count > 1 && slice_is(parts.at[1], "errors");
    if ((pointer.length && !slice_starts(pointer, TEXT("/")))
        || (is_graphql && (pointer.length == 0 || errors_pointer)) || !plan_type_check_check(plan, ty))
        return declared_project_dom(plan, row, ty, body, out, error);
    struct parse_parser parser = parse_parser_new(body);
    struct slice_slice_pair_option gql_err = {};
    struct pointer_step step = {
        .project = {plan, ty},
        .pointer = pointer,
        .errors = is_graphql ? &gql_err : nullptr,
    };
    struct plan_value_slice_result_option found = {};
    struct js_value_parse_error parse_error = {};
    bool parsed = parse_parser_value_pointer_step(&parser, step, &found, &parse_error)
                  && parse_parser_end(&parser, &parse_error);
    if (!parsed)
        return declared_project_dom(plan, row, ty, body, out, error);
    if (gql_err.some)
        return declared_data(format("{}: {}", source, gql_err.value.first), gql_err.value.second, error);
    if (!found.some)
        return declared_shape(source, format("the reply has nothing at `{}`", pointer), error);
    if (!found.value.ok)
        return declared_shape(source, found.value.error, error);
    struct plan_value value = found.value.value;
    if (!plan_value_conforms(&value, plan, ty))
        return declared_shape(source, mismatch(plan, &value, ty), error);
    *out = value;
    return true;
}

// declared.rs:579-594
const struct json *declared_pointer(const struct json *json, struct slice pointer) {
    if (!pointer.length)
        return json;
    struct slice rest = {};
    if (!slice_strip_prefix(pointer, TEXT("/"), &rest))
        return nullptr;
    const struct json *at = json;
    struct slice_list tokens = slice_split(rest, TEXT("/"));
    EACH (token, tokens) {
        struct slice key = declared_pointer_token(*token);
        if (json_is_object(at)) {
            at = json_get(at, key);
        } else if (json_is_array(at)) {
            struct size_option index = declared_array_index(key);
            if (!index.some)
                return nullptr;
            at = json_at(at, index.value);
        } else {
            return nullptr;
        }
        if (!at)
            return nullptr;
    }
    return at;
}

// declared.rs:597-605
struct slice declared_pointer_token(struct slice token) {
    uint32_t first = slice_find(token, TEXT("~"), 0);
    if (first == NONE)
        return token;
    struct builder out = {};
    put(&out, slice_to(token, first));
    struct scalar_list chars = declared_decoded_chars(slice_from(token, first));
    EACH (c, chars)
        put_code_point(&out, *c);
    return built(&out);
}

// declared.rs:607-616
static struct scalar_list declared_decoded_chars(struct slice token) {
    struct scalar_list out = {};
    for (uint32_t i = 0; i < token.length;) {
        uint32_t c = next_code_point(token, &i);
        if (c == '~' && i < token.length && token.at[i] == '1') {
            c = '/';
            i++;
        } else if (c == '~' && i < token.length && token.at[i] == '0') {
            c = '~';
            i++;
        }
        PUSH(&out, c);
    }
    return out;
}

// declared.rs:620-638
struct size_option declared_array_index(struct slice token) {
    if (!token.length)
        return (struct size_option){};
    if (token.at[0] == '0')
        return token.length == 1 ? (struct size_option){true, 0} : (struct size_option){};
    if (token.at[0] < '1' || token.at[0] > '9')
        return (struct size_option){};
    size_t n = 0;
    for (uint32_t i = 0; i < token.length; i++) {
        int digit = (unsigned char)token.at[i] - '0';
        if (digit < 0 || digit > 9)
            return (struct size_option){};
        if (n > (SIZE_MAX - (size_t)digit) / 10)
            return (struct size_option){};
        n = n * 10 + (size_t)digit;
    }
    return (struct size_option){true, n};
}

// declared.rs:644-657
struct slice_slice_pair_option declared_graphql_error(const struct json *json) {
    struct json *errors = json_get(json, TEXT("errors"));
    struct json_list *list = errors ? json_is_array(errors) : nullptr;
    if (!list || !list->count)
        return (struct slice_slice_pair_option){};
    const struct json *first = &list->at[0];
    struct slice message = graphql_failed();
    struct slice text = {};
    struct json *message_value = json_get(first, TEXT("message"));
    if (message_value && json_is_text(message_value, &text))
        message = text;
    struct json *extensions = json_get(first, TEXT("extensions"));
    struct slice reason = {};
    EACH (key, GRAPHQL_REASON_KEYS) {
        struct json *value = extensions ? json_get(extensions, *key) : nullptr;
        if (value && json_is_text(value, &text) && text.length) {
            reason = text;
            break;
        }
    }
    return (struct slice_slice_pair_option){true, {message, reason}};
}
