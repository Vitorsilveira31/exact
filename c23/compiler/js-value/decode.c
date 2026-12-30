// js/value/src/decode.rs
#include "js-value.h"
#include "../base/file.h"

enum : size_t { BUCKET = 8 };

static bool decode_unique_records(const struct js_value_shape *shape, size_t bytes);
static bool js_value_decode_node_needs_tree(struct js_value_decode_node self);
static bool decode_node_value(struct parse_members *members, struct js_value_decode_node node,
                              struct plan_value_slice_result *out, struct js_value_parse_error *error);

static const struct js_value_shape UNIT_SHAPE = {.kind = JS_VALUE_SHAPE_UNIT};

// An `Answer`: `Ok(value)` or `Err(error)`.
static struct plan_value_slice_result answer_of(bool ok, struct plan_value value, struct slice error) {
    if (ok)
        return (struct plan_value_slice_result){true, .value = value};
    return (struct plan_value_slice_result){false, .error = error};
}

static struct plan_value_slice_result answer_from_lean(const struct js_value_json_json *tree,
                                                       const struct js_value_shape *shape) {
    struct plan_value value = {};
    struct slice error = {};
    bool ok = js_value_from_lean(tree, shape, &value, &error);
    return answer_of(ok, value, error);
}

// The closures of `js_value_decode_node_nonnull`, one per kind of value.
static bool decode_bool_node(void *context, struct js_value_decode_node node, struct plan_value *out,
                             struct slice *error) {
    bool value = *(const bool *)context;
    if (node.first && node.first->kind == JS_VALUE_SHAPE_BOOL) {
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value};
        return true;
    }
    return js_value_decode_node_mismatch(node, TEXT("a bool"), out, error);
}

static bool decode_number_node(void *context, struct js_value_decode_node node, struct plan_value *out,
                               struct slice *error) {
    double value = *(const double *)context;
    if (node.first && node.first->kind == JS_VALUE_SHAPE_NUMBER) {
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = value};
        return true;
    }
    return js_value_decode_node_mismatch(node, TEXT("a number"), out, error);
}

static bool decode_string_node(void *context, struct js_value_decode_node node, struct plan_value *out,
                               struct slice *error) {
    struct slice value = *(const struct slice *)context;
    if (node.first && node.first->kind == JS_VALUE_SHAPE_STRING) {
        *out = (struct plan_value){.kind = PLAN_VALUE_STR, .str = value};
        return true;
    }
    return js_value_decode_node_mismatch(node, TEXT("a string"), out, error);
}

struct array_answer {
    struct slice_option error;
    struct plan_value_list values;
};

static bool array_node(void *context, struct js_value_decode_node node, struct plan_value *out,
                       struct slice *error) {
    struct array_answer *answer = context;
    if (!node.first || node.first->kind != JS_VALUE_SHAPE_LIST)
        return js_value_decode_node_mismatch(node, TEXT("an array"), out, error);
    if (answer->error.some) {
        *error = answer->error.value;
        return false;
    }
    *out = (struct plan_value){.kind = PLAN_VALUE_LIST, .list = answer->values};
    return true;
}

struct object_answer {
    struct plan_value_slice_result_option *slots;
    struct slice_js_value_shape_pair_list fields;
    struct slice_option extra;
};

static bool object_node(void *context, struct js_value_decode_node node, struct plan_value *out,
                        struct slice *error) {
    struct object_answer *answer = context;
    if (!node.first || node.first->kind != JS_VALUE_SHAPE_RECORD)
        return js_value_decode_node_mismatch(node, TEXT("an object"), out, error);
    struct plan_value_list values = {};
    for (uint32_t i = 0; i < answer->fields.count; i++) {
        struct slice name = answer->fields.at[i].first;
        struct plan_value_slice_result value = {};
        if (answer->slots[i].some) {
            value = answer->slots[i].value;
        } else {
            struct plan_value_option default_value =
                js_value_shape_default_value(&answer->fields.at[i].second);
            if (!default_value.some) {
                *error = format("field `{}` is missing", name);
                return false;
            }
            value = (struct plan_value_slice_result){true, .value = default_value.value};
        }
        if (!value.ok) {
            *error = format("field `{}`: {}", name, value.error);
            return false;
        }
        PUSH(&values, value.value);
    }
    if (answer->extra.some) {
        *error = format("field `{}` is not in the shape", answer->extra.value);
        return false;
    }
    *out = (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = values};
    return true;
}

// decode.rs:16-23
bool decode_from_json_text(struct slice text, const struct js_value_shape *shape, struct plan_value *out,
                           struct slice *error) {
    struct parse_parser parser = parse_parser_new(bytes_of_text(text));
    struct js_value_decode_node node = {shape, decode_unique_records(shape, text.length), nullptr};
    struct plan_value_slice_result answer = {};
    struct js_value_parse_error parse_error = {};
    if (!js_value_decode_node_decode(node, &parser, &answer, &parse_error)
        || !parse_parser_end(&parser, &parse_error)) {
        *error = js_value_parse_error_text(&parse_error);
        return false;
    }
    if (!answer.ok) {
        *error = answer.error;
        return false;
    }
    *out = answer.value;
    return true;
}

// decode.rs:107-119
struct size_u64_pair js_value_decode_rows_key(const struct js_value_shape *shape, struct u8_list bytes) {
    // A leading id usually distinguishes rows. A hit still compares every byte.
    uint64_t hash = 0xcbf29ce484222325u;
    for (size_t at = 0; at < 64; at += 8) {
        uint64_t word = 0;
        memcpy(&word, bytes.at + at, sizeof word);
        hash = (hash ^ word) * 0x517cc1b727220a95u;
    }
    return (struct size_u64_pair){(size_t)shape, hash};
}

// decode.rs:124-136
struct plan_value_size_pair_option js_value_decode_rows_get(struct js_value_decode_rows *self,
                                                            const struct js_value_shape *shape,
                                                            struct u8_list rest) {
    if (rest.count < 64)
        return (struct plan_value_size_pair_option){};
    struct size_u64_pair key = js_value_decode_rows_key(shape, rest);
    struct u8_list_plan_value_pair_list *bucket =
        size_u64_pair_u8_list_plan_value_pair_list_map_get(self->held, key);
    if (!bucket)
        return (struct plan_value_size_pair_option){};
    uint32_t i = 0;
    while (i < bucket->count && !slice_starts(text_of_bytes(rest), text_of_bytes(bucket->at[i].first)))
        i++;
    if (i == bucket->count)
        return (struct plan_value_size_pair_option){};
    // Moved to this reply's, not copied: an element answered twice in one reply decodes again.
    struct u8_list_plan_value_pair kept = bucket->at[i];
    bucket->at[i] = bucket->at[--bucket->count];
    size_t len = kept.first.count;
    js_value_decode_rows_put(self, key, kept.first, plan_value_clone(&kept.second));
    return (struct plan_value_size_pair_option){true, {.first = kept.second, .second = len}};
}

// decode.rs:138-144
void js_value_decode_rows_keep(struct js_value_decode_rows *self, const struct js_value_shape *shape,
                               struct u8_list bytes, const struct plan_value *value) {
    if (bytes.count >= 64)
        js_value_decode_rows_put(self, js_value_decode_rows_key(shape, bytes), COPY(bytes),
                                 plan_value_clone(value));
}

// decode.rs:146-151
void js_value_decode_rows_put(struct js_value_decode_rows *self, struct size_u64_pair key,
                              struct u8_list bytes, struct plan_value value) {
    struct u8_list_plan_value_pair_list *bucket =
        size_u64_pair_u8_list_plan_value_pair_list_map_entry(&self->next, key, nullptr);
    if (bucket->count < BUCKET)
        PUSH(bucket, {bytes, value});
}

struct unique_checked {
    size_t small[16];
    size_t len;
    bool spilled;
    struct size_set spill;
};

static bool unique_contains(const struct unique_checked *self, size_t ptr) {
    if (self->spilled)
        return size_set_has(self->spill, ptr);
    for (size_t i = 0; i < self->len; i++)
        if (self->small[i] == ptr)
            return true;
    return false;
}

static void unique_insert(struct unique_checked *self, size_t ptr) {
    if (self->spilled) {
        size_set_add(&self->spill, ptr);
    } else if (self->len < 16) {
        self->small[self->len++] = ptr;
    } else {
        for (size_t i = 0; i < 16; i++)
            size_set_add(&self->spill, self->small[i]);
        size_set_add(&self->spill, ptr);
        self->spilled = true;
    }
}

static bool unique_visit(const struct js_value_shape *shape, size_t depth, size_t *work,
                         struct unique_checked *checked) {
    if (depth > JS_VALUE_MAX_DEPTH || *work == 0)
        return false;
    (*work)--;
    shape = js_value_shape_without_default(shape);
    if (shape->kind == JS_VALUE_SHAPE_RECORD) {
        size_t ptr = (size_t)record_fields_as_ptr(&shape->record);
        if (unique_contains(checked, ptr))
            return true;
        struct slice_js_value_shape_pair_list fields = record_fields_deref(&shape->record);
        bool unique = true;
        for (uint32_t i = 0; i < fields.count; i++) {
            if (*work < i) {
                unique = false;
                break;
            }
            *work -= i;
            bool repeated = false;
            for (uint32_t j = 0; j < i && !repeated; j++)
                repeated = slice_equal(fields.at[j].first, fields.at[i].first);
            if (repeated || !unique_visit(&fields.at[i].second, depth + 1, work, checked)) {
                unique = false;
                break;
            }
        }
        if (unique)
            unique_insert(checked, ptr);
        return unique;
    }
    if (shape->kind == JS_VALUE_SHAPE_OPTION)
        return unique_visit(shape->option, depth + 1, work, checked);
    if (shape->kind == JS_VALUE_SHAPE_LIST)
        return unique_visit(shape->list, depth + 1, work, checked);
    return true;
}

// decode.rs:189-250
static bool decode_unique_records(const struct js_value_shape *shape, size_t bytes) {
    // A shape is shared by every row in an answer. This optional preflight uses
    // at most one node/name comparison per input byte, capped at 4,096. Tiny answers
    // must not scan huge unused shapes. Exhaustion retains the tree decoder.
    struct unique_checked checked = {};
    size_t work = bytes < 4096 ? bytes : 4096;
    return unique_visit(shape, 0, &work, &checked);
}

// decode.rs:260-271
// Hand-built shapes may repeat a field name: those decode through the value tree, as they always
// have; plan record fields are distinct.
static bool js_value_decode_node_needs_tree(struct js_value_decode_node self) {
    const struct js_value_shape *shape = js_value_decode_node_inner(self);
    if (!shape || shape->kind != JS_VALUE_SHAPE_RECORD || self.second)
        return false;
    struct slice_js_value_shape_pair_list fields = record_fields_deref(&shape->record);
    for (uint32_t i = 0; i < fields.count; i++)
        for (uint32_t j = 0; j < i; j++)
            if (slice_equal(fields.at[j].first, fields.at[i].first))
                return true;
    return false;
}

// decode.rs:273-279
bool js_value_decode_node_decode(struct js_value_decode_node self, struct parse_parser *parser,
                                 struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    if (js_value_decode_node_needs_tree(self)) {
        struct js_value_json_json tree = {};
        if (!parse_parser_value_parse_tree(parser, (struct parse_tree){}, &tree, error))
            return false;
        *out = answer_from_lean(&tree, self.first ? self.first : &UNIT_SHAPE);
        return true;
    }
    return parse_parser_value_js_value_decode_node(parser, self, out, error);
}

// decode.rs:281-293
bool js_value_decode_node_nonnull(struct js_value_decode_node self,
                                  bool (*f)(void *context, struct js_value_decode_node,
                                            struct plan_value *out, struct slice *error),
                                  void *context, struct plan_value *out, struct slice *error) {
    const struct js_value_shape *shape = self.first ? js_value_shape_without_default(self.first) : nullptr;
    size_t options = 0;
    while (shape && shape->kind == JS_VALUE_SHAPE_OPTION) {
        shape = js_value_shape_without_default(shape->option);
        options++;
    }
    struct plan_value value = {};
    if (!f(context, (struct js_value_decode_node){shape, self.second, self.third}, &value, error))
        return false;
    for (size_t i = 0; i < options; i++)
        value = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = BOX(value)};
    *out = value;
    return true;
}

// decode.rs:295-300
bool js_value_decode_node_mismatch(struct js_value_decode_node self, struct slice actual,
                                   struct plan_value *out, struct slice *error) {
    if (self.first) {
        *error = format("expected {}, got {}", js_value_describe(self.first), actual);
        return false;
    }
    *out = (struct plan_value){.kind = PLAN_VALUE_UNIT};
    return true;
}

// decode.rs:302-308
const struct js_value_shape *js_value_decode_node_inner(struct js_value_decode_node self) {
    const struct js_value_shape *shape = self.first ? js_value_shape_without_default(self.first) : nullptr;
    while (shape && shape->kind == JS_VALUE_SHAPE_OPTION)
        shape = js_value_shape_without_default(shape->option);
    return shape;
}

// decode.rs:314-320
bool js_value_decode_node_null(struct js_value_decode_node self, struct plan_value *out,
                               struct slice *error) {
    const struct js_value_shape *shape = self.first ? js_value_shape_without_default(self.first) : nullptr;
    if (!shape || shape->kind == JS_VALUE_SHAPE_UNIT) {
        *out = (struct plan_value){.kind = PLAN_VALUE_UNIT};
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_OPTION) {
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        return true;
    }
    return js_value_decode_node_mismatch(self, TEXT("null"), out, error);
}

// decode.rs:321-326
bool js_value_decode_node_bool(struct js_value_decode_node self, bool value, struct plan_value *out,
                               struct slice *error) {
    return js_value_decode_node_nonnull(self, decode_bool_node, &value, out, error);
}

// decode.rs:327-337
bool js_value_decode_node_number(struct js_value_decode_node self, struct json_number value,
                                 struct plan_value *out, struct slice *error) {
    double number = value.kind == JSON_NUMBER_POS_INT   ? (double)value.pos_int
                    : value.kind == JSON_NUMBER_NEG_INT ? (double)value.neg_int
                                                        : value.float_;
    return js_value_decode_node_nonnull(self, decode_number_node, &number, out, error);
}

// decode.rs:338-343
bool js_value_decode_node_string(struct js_value_decode_node self, struct slice value, struct plan_value *out,
                                 struct slice *error) {
    return js_value_decode_node_nonnull(self, decode_string_node, &value, out, error);
}

// decode.rs:344-409
bool js_value_decode_node_array(struct js_value_decode_node self, struct parse_items *items,
                                struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    // The element shape of a list, not unwrapped.
    const struct js_value_shape *element = js_value_decode_node_inner(self);
    element = element && element->kind == JS_VALUE_SHAPE_LIST ? element->list : nullptr;
    size_t base = parse_items_value_scratch_len(items);
    struct slice_option item_error = {};
    // An element of a record shape is looked up by its bytes; one decoded
    // is kept for the next reply, and decoded without the rows, so what it
    // holds isn't kept twice.
    struct js_value_decode_node node = {element, self.second, nullptr};
    bool rows_on = self.third && element && element->kind == JS_VALUE_SHAPE_RECORD
                   && !js_value_decode_node_needs_tree(node);
    for (;;) {
        struct plan_value_slice_result item = {};
        if (rows_on) {
            struct size_option start = {};
            if (!parse_items_next_start(items, &start, error))
                return false;
            if (!start.some)
                break;
            struct plan_value_size_pair_option hit =
                js_value_decode_rows_get(self.third, element, parse_items_rest(items, start.value));
            if (hit.some) {
                parse_items_skip_to(items, start.value + hit.value.second);
                item = (struct plan_value_slice_result){true, .value = hit.value.first};
            } else {
                if (!parse_items_visit_at(items, start.value, node, &item, error))
                    return false;
                if (item.ok) {
                    size_t end = parse_items_at(items);
                    struct u8_list kept = parse_items_rest(items, start.value);
                    kept.count = end - start.value;
                    js_value_decode_rows_keep(self.third, element, kept, &item.value);
                }
            }
        } else if (js_value_decode_node_needs_tree(node)) {
            struct js_value_json_json_option tree = {};
            if (!parse_items_next_parse_tree(items, (struct parse_tree){}, &tree, error))
                return false;
            if (!tree.some)
                break;
            item = answer_from_lean(&tree.value, element ? element : &UNIT_SHAPE);
        } else {
            struct plan_value_slice_result_option next = {};
            if (!parse_items_next_js_value_decode_node(items, node, &next, error))
                return false;
            if (!next.some)
                break;
            item = next.value;
        }
        if (element && !item_error.some) {
            if (item.ok) {
                parse_items_push_value(items, item.value);
            } else {
                parse_items_truncate_values(items, base);
                item_error = (struct slice_option){true, item.error};
            }
        }
    }
    struct array_answer answer = {item_error, parse_items_finish_value_array(items, base)};
    struct plan_value value = {};
    struct slice text = {};
    bool ok = js_value_decode_node_nonnull(self, array_node, &answer, &value, &text);
    *out = answer_of(ok, value, text);
    return true;
}

// decode.rs:410-463
bool js_value_decode_node_object(struct js_value_decode_node self, struct parse_members *members,
                                 struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    const struct js_value_shape *shape = js_value_decode_node_inner(self);
    struct slice_js_value_shape_pair_list fields = {};
    if (shape && shape->kind == JS_VALUE_SHAPE_RECORD)
        fields = record_fields_deref(&shape->record);
    struct plan_value_slice_result_option stack_slots[16] = {};
    struct plan_value_slice_result_option *slots = stack_slots;
    if (fields.count > 16)
        slots = allocate(fields.count * sizeof *slots);
    struct slice_option extra = {};
    uint32_t cursor = 0;
    for (;;) {
        struct slice_option key = {};
        if (!parse_members_key(members, &key, error))
            return false;
        if (!key.some)
            break;
        uint32_t found = fields.count;
        if (cursor < fields.count && slice_equal(fields.at[cursor].first, key.value))
            found = cursor;
        for (uint32_t i = 0; found == fields.count && i < fields.count; i++)
            if (slice_equal(fields.at[i].first, key.value))
                found = i;
        if (found == fields.count) {
            // Kept past the next read, so it is copied as `to_owned` copies it, before the value is read.
            struct slice name = {copied(key.value.at, key.value.length), key.value.length};
            struct plan_value_slice_result discard = {};
            struct js_value_decode_node unknown = {nullptr, self.second, nullptr};
            if (!decode_node_value(members, unknown, &discard, error))
                return false;
            if (!extra.some || slice_compare(name, extra.value) < 0)
                extra = (struct slice_option){true, name};
        } else {
            cursor = found + 1;
            struct js_value_decode_node field = {&fields.at[found].second, self.second, self.third};
            struct plan_value_slice_result value = {};
            if (!decode_node_value(members, field, &value, error))
                return false;
            slots[found] = (struct plan_value_slice_result_option){true, value};
        }
    }
    struct object_answer answer = {slots, fields, extra};
    struct plan_value value = {};
    struct slice text = {};
    bool ok = js_value_decode_node_nonnull(self, object_node, &answer, &value, &text);
    *out = answer_of(ok, value, text);
    return true;
}

// decode.rs:468-474
// A member's value through `Node::decode`'s rules (the tree fallback for repeated field names
// applies to members as it does at the top).
static bool decode_node_value(struct parse_members *members, struct js_value_decode_node node,
                              struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    if (!js_value_decode_node_needs_tree(node))
        return parse_members_value_js_value_decode_node(members, node, out, error);
    struct js_value_json_json tree = {};
    if (!parse_members_value_parse_tree(members, (struct parse_tree){}, &tree, error))
        return false;
    *out = answer_from_lean(&tree, node.first ? node.first : &UNIT_SHAPE);
    return true;
}
