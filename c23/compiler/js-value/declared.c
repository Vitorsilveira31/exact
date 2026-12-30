// js/value/src/declared.rs
#include "js-value.h"

static struct slice_option declared_pointed_reason(struct u8_list body, struct slice path);
static struct slice declared_read_reason(struct u8_list body, struct slice_option field);
static struct slice declared_describe_plan_type(const struct plan *plan, uint32_t ty);
static struct u32_size_pair plan_project_unwrap_options(struct plan_project self);
static struct plan_value plan_project_wrap_options(struct plan_value value, size_t options);

// declared.rs:16-16
static struct f64_option declared_read_serde_float(struct slice text) {
    struct json value = {};
    struct slice error = {};
    double n = 0;
    if (!json_parse(text, &value, &error) || !json_is_f64(&value, &n))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}
struct f64_option (*const READ_SERDE_FLOAT)(struct slice) = declared_read_serde_float;

// declared.rs:25-25
struct f64_option (*const DECLARED_TEXT_READ_FLOAT)(struct slice) = declared_read_serde_float;

// declared.rs:27-29
struct slice_option declared_text_null(bool fallback, struct declared_text self) {
    (void)fallback;
    (void)self;
    return (struct slice_option){};
}

// declared.rs:30-32
struct slice_option declared_text_bool(bool fallback, struct declared_text self, bool arg1) {
    (void)fallback;
    (void)self;
    (void)arg1;
    return (struct slice_option){};
}

// declared.rs:33-35
struct slice_option declared_text_number(bool fallback, struct declared_text self, struct json_number arg1) {
    (void)fallback;
    (void)self;
    (void)arg1;
    return (struct slice_option){};
}

// declared.rs:36-38
struct slice_option declared_text_string(bool fallback, struct declared_text self, struct slice value) {
    (void)fallback;
    if (self.kind == DECLARED_TEXT_VALUE)
        return (struct slice_option){true, value};
    return (struct slice_option){};
}

// declared.rs:39-42
bool declared_text_array(bool fallback, struct declared_text self, struct parse_items *items,
                         struct slice_option *out, struct js_value_parse_error *error) {
    (void)fallback;
    (void)self;
    if (!parse_items_skip_remaining(items, DECLARED_TEXT_READ_FLOAT, error))
        return false;
    *out = (struct slice_option){};
    return true;
}

// Reads the member's value with the fallback rule of the visitor that asks for it.
static bool declared_text_read_value(bool fallback, struct parse_members *members, struct slice_option *out,
                                     struct js_value_parse_error *error) {
    struct declared_text value = {.kind = DECLARED_TEXT_VALUE};
    if (fallback)
        return parse_members_value_declared_text_true(members, value, out, error);
    return parse_members_value_declared_text(members, value, out, error);
}

// declared.rs:43-64
bool declared_text_object(bool fallback, struct declared_text self, struct parse_members *members,
                          struct slice_option *out, struct js_value_parse_error *error) {
    if (self.kind != DECLARED_TEXT_MEMBER) {
        if (!parse_members_skip_remaining(members, DECLARED_TEXT_READ_FLOAT, error))
            return false;
        *out = (struct slice_option){};
        return true;
    }
    struct slice name = self.member.first;
    struct slice_option field = self.member.second;
    struct slice_option text = {};
    struct slice_option fallback_text = {};
    for (;;) {
        struct slice_option key = {};
        if (!parse_members_key(members, &key, error))
            return false;
        if (!key.some)
            break;
        if (slice_equal(key.value, name)) {
            if (!declared_text_read_value(fallback, members, &text, error))
                return false;
        } else if (fallback && field.some && slice_equal(key.value, field.value)) {
            if (!declared_text_read_value(fallback, members, &fallback_text, error))
                return false;
        } else if (!parse_members_skip_value(members, DECLARED_TEXT_READ_FLOAT, error)) {
            return false;
        }
    }
    bool use_fallback = fallback && (!text.some || text.value.length == 0);
    *out = use_fallback ? fallback_text : text;
    return true;
}

// declared.rs:74-79
struct slice declared_http_refusal(const struct plan *plan, const struct fetches_row *row,
                                   struct u8_list body) {
    struct slice_option field = plan_refusal_field(plan, row->source);
    if (field.some && slice_starts(field.value, TEXT("/"))) {
        struct slice_option reason = declared_pointed_reason(body, field.value);
        return reason.some ? reason.value : (struct slice){};
    }
    return declared_read_reason(body, field);
}

// A JSON text that is not empty, as a Rust `Option<String>`.
static struct slice_option declared_json_text(const struct json *value) {
    struct slice text = {};
    if (!value || !json_is_text(value, &text) || !text.length)
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// declared.rs:81-88
static struct slice_option declared_pointed_reason(struct u8_list body, struct slice path) {
    struct json json = {};
    struct slice error = {};
    if (!json_parse((struct slice){(const char *)body.at, body.count}, &json, &error))
        return (struct slice_option){};
    struct slice_option reason = declared_json_text(json_get(&json, TEXT("reason")));
    if (reason.some)
        return reason;
    return declared_json_text(declared_pointer(&json, path));
}

// declared.rs:90-100
static struct slice declared_read_reason(struct u8_list body, struct slice_option field) {
    struct parse_parser parser = parse_parser_new(body);
    struct declared_text visit = {.kind = DECLARED_TEXT_MEMBER, .member = {TEXT("reason"), field}};
    struct slice_option reason = {};
    struct js_value_parse_error error = {};
    if (!parse_parser_value_declared_text_true(&parser, visit, &reason, &error) || !reason.some)
        return (struct slice){};
    struct js_value_parse_error end_error = {};
    return parse_parser_end(&parser, &end_error) ? reason.value : (struct slice){};
}

// declared.rs:113-123
bool plan_type_check_check(const struct plan *plan, uint32_t ty) {
    struct plan_type_check check = {.plan = plan};
    return plan_type_check_visit(&check, ty, 0).some;
}

// declared.rs:127-177
struct size_option plan_type_check_visit(struct plan_type_check *self, uint32_t ty, size_t depth) {
    if (depth > JS_VALUE_MAX_DEPTH)
        return (struct size_option){};
    for (size_t i = 0; i < depth; i++) {
        if (self->visiting.at[i] == ty)
            return (struct size_option){};
    }
    bool cached = false;
    size_t cached_depth = 0;
    for (size_t i = 0; i < self->len && !cached; i++) {
        if (self->small.at[i].first == ty) {
            cached = true;
            cached_depth = self->small.at[i].second;
        }
    }
    if (!cached) {
        size_t *spilled = u32_size_map_get(self->spill, ty);
        if (spilled) {
            cached = true;
            cached_depth = *spilled;
        }
    }
    if (cached) {
        if (depth + cached_depth <= JS_VALUE_MAX_DEPTH)
            return (struct size_option){true, cached_depth};
        return (struct size_option){};
    }
    self->visiting.at[depth] = ty;
    if (ty >= self->plan->types.count)
        return (struct size_option){};
    const struct types_row *row = plan_type(self->plan, ty);
    size_t height = 0;
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
    case TYPE_KIND_BOOL:
    case TYPE_KIND_STRING:
    case TYPE_KIND_UNIT:
        break;
    case TYPE_KIND_OPTION:
    case TYPE_KIND_LIST: {
        if (!row->elem.some)
            return (struct size_option){};
        struct size_option inner = plan_type_check_visit(self, row->elem.value, depth + 1);
        if (!inner.some)
            return (struct size_option){};
        height = inner.value + 1;
        break;
    }
    case TYPE_KIND_RECORD: {
        uint32_t start = row->fields.start;
        uint32_t len = row->fields.len;
        if (start > self->plan->fields.count || len > self->plan->fields.count - start)
            return (struct size_option){};
        const struct fields_row *rows = self->plan->fields.at + start;
        struct slice_set names = {};
        for (uint32_t i = 0; i < len; i++) {
            const struct fields_row *field = &rows[i];
            if (field->name.value >= self->plan->strings.count)
                return (struct size_option){};
            struct slice name = self->plan->strings.at[field->name.value];
            bool repeated = false;
            if (len <= 16) {
                for (uint32_t j = 0; j < i && !repeated; j++)
                    repeated = slice_equal(plan_str(self->plan, rows[j].name), name);
            } else {
                repeated = !slice_set_add(&names, name);
            }
            if (repeated)
                return (struct size_option){};
            struct size_option field_height = plan_type_check_visit(self, field->ty, depth + 1);
            if (!field_height.some)
                return (struct size_option){};
            if (field_height.value + 1 > height)
                height = field_height.value + 1;
        }
        break;
    }
    }
    if (self->len < 16) {
        self->small.at[self->len] = (struct u32_size_pair){ty, height};
        self->len++;
    } else {
        u32_size_map_put(&self->spill, ty, height);
    }
    return (struct size_option){true, height};
}

// declared.rs:180-193
static struct slice declared_describe_plan_type(const struct plan *plan, uint32_t ty) {
    const struct types_row *row = plan_type(plan, ty);
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
        return TEXT("a number");
    case TYPE_KIND_BOOL:
        return TEXT("a bool");
    case TYPE_KIND_STRING:
        return TEXT("a string");
    case TYPE_KIND_UNIT:
        return TEXT("null");
    case TYPE_KIND_OPTION:
        return format("null or {}", declared_describe_plan_type(plan, row->elem.value));
    case TYPE_KIND_LIST:
        return TEXT("an array");
    case TYPE_KIND_RECORD:
        return TEXT("an object");
    }
    UNREACHABLE("a plan type has one of the seven kinds");
}

// declared.rs:202-210
static struct u32_size_pair plan_project_unwrap_options(struct plan_project self) {
    uint32_t ty = self.ty;
    size_t options = 0;
    while (plan_type(self.plan, ty)->kind == TYPE_KIND_OPTION) {
        ty = plan_type(self.plan, ty)->elem.value;
        options++;
    }
    return (struct u32_size_pair){ty, options};
}

// declared.rs:212-217
static struct plan_value plan_project_wrap_options(struct plan_value value, size_t options) {
    for (size_t i = 0; i < options; i++)
        value = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = BOX(value)};
    return value;
}

// declared.rs:219-224
bool plan_project_mismatch(const struct plan *plan, uint32_t ty, struct slice actual, struct plan_value *out,
                           struct slice *error) {
    (void)out;
    *error = format("expected {}, got {}", declared_describe_plan_type(plan, ty), actual);
    return false;
}

// A mismatch as the visitor's own result: `Ok(Err(…))` in Rust.
static bool plan_project_result_mismatch(const struct plan *plan, uint32_t ty, struct slice actual,
                                         struct plan_value_slice_result *out) {
    struct plan_value value = {};
    struct slice error = {};
    plan_project_mismatch(plan, ty, actual, &value, &error);
    *out = (struct plan_value_slice_result){.ok = false, .error = error};
    return true;
}

// declared.rs:229-229
struct f64_option (*const PLAN_PROJECT_READ_FLOAT)(struct slice) = declared_read_serde_float;

// declared.rs:231-237
bool plan_project_null(struct plan_project self, struct plan_value *out, struct slice *error) {
    switch (plan_type(self.plan, self.ty)->kind) {
    case TYPE_KIND_UNIT:
        *out = (struct plan_value){.kind = PLAN_VALUE_UNIT};
        return true;
    case TYPE_KIND_OPTION:
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        return true;
    default:
        return plan_project_mismatch(self.plan, self.ty, TEXT("null"), out, error);
    }
}

// declared.rs:239-246
bool plan_project_bool(struct plan_project self, bool value, struct plan_value *out, struct slice *error) {
    struct u32_size_pair inner = plan_project_unwrap_options(self);
    if (plan_type(self.plan, inner.first)->kind == TYPE_KIND_BOOL) {
        *out = plan_project_wrap_options((struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value},
                                         inner.second);
        return true;
    }
    return plan_project_mismatch(self.plan, inner.first, TEXT("a bool"), out, error);
}

// declared.rs:248-263
bool plan_project_number(struct plan_project self, struct json_number value, struct plan_value *out,
                         struct slice *error) {
    struct u32_size_pair inner = plan_project_unwrap_options(self);
    if (plan_type(self.plan, inner.first)->kind != TYPE_KIND_NUMBER)
        return plan_project_mismatch(self.plan, inner.first, TEXT("a number"), out, error);
    double n = 0;
    switch (value.kind) {
    case JSON_NUMBER_POS_INT:
        n = (double)value.pos_int;
        break;
    case JSON_NUMBER_NEG_INT:
        n = (double)value.neg_int;
        break;
    case JSON_NUMBER_FLOAT:
        n = value.float_;
        break;
    }
    if (!isfinite(n)) {
        *error = TEXT("a non-finite number");
        return false;
    }
    *out =
        plan_project_wrap_options((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n}, inner.second);
    return true;
}

// declared.rs:265-272
bool plan_project_string(struct plan_project self, struct slice value, struct plan_value *out,
                         struct slice *error) {
    struct u32_size_pair inner = plan_project_unwrap_options(self);
    if (plan_type(self.plan, inner.first)->kind == TYPE_KIND_STRING) {
        *out = plan_project_wrap_options(plan_value_str(value), inner.second);
        return true;
    }
    return plan_project_mismatch(self.plan, inner.first, TEXT("a string"), out, error);
}

// declared.rs:274-298
bool plan_project_array(struct plan_project self, struct parse_items *items,
                        struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    struct u32_size_pair inner = plan_project_unwrap_options(self);
    const struct types_row *row = plan_type(self.plan, inner.first);
    if (row->kind != TYPE_KIND_LIST) {
        if (!parse_items_skip_remaining(items, PLAN_PROJECT_READ_FLOAT, error))
            return false;
        return plan_project_result_mismatch(self.plan, inner.first, TEXT("an array"), out);
    }
    uint32_t elem = row->elem.value;
    size_t base = parse_items_value_scratch_len(items);
    for (;;) {
        struct plan_value_slice_result_option next = {};
        if (!parse_items_next_plan_project(items, (struct plan_project){self.plan, elem}, &next, error))
            return false;
        if (!next.some)
            break;
        if (!next.value.ok) {
            parse_items_truncate_values(items, base);
            if (!parse_items_skip_remaining(items, PLAN_PROJECT_READ_FLOAT, error))
                return false;
            *out = (struct plan_value_slice_result){.ok = false, .error = next.value.error};
            return true;
        }
        parse_items_push_value(items, next.value.value);
    }
    struct plan_value_list values = parse_items_finish_value_items(items, base);
    *out = (struct plan_value_slice_result){
        .ok = true,
        .value = plan_project_wrap_options((struct plan_value){.kind = PLAN_VALUE_LIST, .list = values},
                                           inner.second),
    };
    return true;
}

// declared.rs:300-362
bool plan_project_object(struct plan_project self, struct parse_members *members,
                         struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    struct u32_size_pair inner = plan_project_unwrap_options(self);
    const struct types_row *row = plan_type(self.plan, inner.first);
    if (row->kind != TYPE_KIND_RECORD) {
        if (!parse_members_skip_remaining(members, PLAN_PROJECT_READ_FLOAT, error))
            return false;
        return plan_project_result_mismatch(self.plan, inner.first, TEXT("an object"), out);
    }
    struct fields_range range = row->fields;
    uint32_t n = range.len;
    const struct fields_row *fields = self.plan->fields.at + range.start;
    struct plan_value_slice_result_option *slots = allocate(n * sizeof *slots);
    size_t cursor = 0;
    for (;;) {
        struct slice_option key = {};
        if (!parse_members_key(members, &key, error))
            return false;
        if (!key.some)
            break;
        bool found = false;
        uint32_t index = 0;
        if (cursor < n && slice_equal(plan_str(self.plan, fields[cursor].name), key.value)) {
            found = true;
            index = (uint32_t)cursor;
        } else {
            for (uint32_t i = 0; i < n && !found; i++) {
                if (slice_equal(plan_str(self.plan, fields[i].name), key.value)) {
                    found = true;
                    index = i;
                }
            }
        }
        if (found) {
            cursor = index + 1;
            struct plan_project field_visit = {self.plan, fields[index].ty};
            if (!parse_members_value_plan_project(members, field_visit, &slots[index].value, error))
                return false;
            slots[index].some = true;
        } else if (!parse_members_skip_value(members, PLAN_PROJECT_READ_FLOAT, error)) {
            return false;
        }
    }
    size_t base = parse_members_value_scratch_len(members);
    for (uint32_t i = 0; i < n; i++) {
        struct plan_value_slice_result_option got = slots[i];
        uint32_t id = range.start + i;
        if (!got.some) {
            const struct field_defaults_row *default_row = plan_default_for(self.plan, id);
            if (default_row) {
                struct plan_value_option default_value = plan_default_value(self.plan, default_row);
                if (default_value.some) {
                    got.some = true;
                    got.value = (struct plan_value_slice_result){.ok = true, .value = default_value.value};
                }
            }
        }
        if (got.some && !got.value.ok) {
            parse_members_truncate_values(members, base);
            *out = (struct plan_value_slice_result){
                .ok = false,
                .error = format("field `{}`: {}", plan_str(self.plan, fields[i].name), got.value.error),
            };
            return true;
        }
        struct plan_value v = {};
        if (got.some) {
            v = got.value.value;
        } else if (plan_type(self.plan, fields[i].ty)->kind == TYPE_KIND_OPTION) {
            v = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        } else {
            parse_members_truncate_values(members, base);
            *out = (struct plan_value_slice_result){
                .ok = false,
                .error = format("field `{}` is missing", plan_str(self.plan, fields[i].name)),
            };
            return true;
        }
        parse_members_push_value(members, v);
    }
    struct plan_value_list values = parse_members_finish_value_items(members, base);
    *out = (struct plan_value_slice_result){
        .ok = true,
        .value = plan_project_wrap_options((struct plan_value){.kind = PLAN_VALUE_RECORD, .record = values},
                                           inner.second),
    };
    return true;
}
