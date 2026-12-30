// contract/types/src/static_data.rs
#include "types.h"

static struct plan_value static_data_zero_value(const struct types_ty *ty, const struct types_shapes *shapes);
static struct slice static_data_json_kind(const struct json_val *v);
static struct size_size_pair json_parser_line_col(const struct json_parser *self);

// The value of the entry named `key`. The parser rejects duplicate keys, so there is at most one.
static const struct json_val *static_data_field(const struct slice_json_val_pair_list *entries,
                                                struct slice key) {
    for (uint32_t i = 0; i < entries->count; i++)
        if (slice_equal(entries->at[i].first, key))
            return &entries->at[i].second;
    return nullptr;
}

static bool static_data_declares(const struct slice_types_ty_pair_list *fields, struct slice name) {
    for (uint32_t i = 0; i < fields->count; i++)
        if (slice_equal(fields->at[i].first, name))
            return true;
    return false;
}

// static_data.rs:365-431
bool static_data_validator_validate_record(struct static_data_validator *self, const struct json_val *json,
                                           struct slice shape_name, struct slice ptr, struct plan_value *out,
                                           struct type_error *error) {
    if (json->kind != JSON_VAL_OBJ)
        return static_data_validator_mismatch(self, ptr, format("object (`shape {}`)", shape_name), json, out,
                                              error);
    const struct slice_json_val_pair_list *entries = &json->obj;
    const struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(self->shapes->map, shape_name);
    if (!fields)
        return sink_err(
            TEXT("data-unsupported-type"),
            format("`{}` at `{}`: unknown shape `{}`", self->display, static_data_shown_ptr(ptr), shape_name),
            self->span, error);
    for (uint32_t i = 0; i < entries->count; i++) {
        struct slice key = entries->at[i].first;
        if (!static_data_declares(fields, key)) {
            struct slice child = static_data_append_ptr(ptr, key);
            return sink_err(TEXT("data-unknown-field"),
                            format("`{}` at `{}`: unknown field `{}` on `shape {}`", self->display,
                                   static_data_shown_ptr(child), key, shape_name),
                            self->span, error);
        }
    }
    struct plan_value_list values = {};
    for (uint32_t i = 0; i < fields->count; i++) {
        struct slice name = fields->at[i].first;
        const struct types_ty *fty = &fields->at[i].second;
        struct slice child = static_data_append_ptr(ptr, name);
        const struct json_val *input = static_data_field(entries, name);
        if (!input)
            input = slice_slice_pair_json_val_map_get(self->defaults,
                                                      (struct slice_slice_pair){shape_name, name});
        struct plan_value val = {};
        if (input) {
            TRY(static_data_validator_validate(self, input, fty, child, &val, error));
        } else if (fty->kind == TYPES_TY_OPTION) {
            val = PLAN_VALUE_NONE;
        } else {
            return sink_err(TEXT("data-missing-field"),
                            format("`{}` at `{}`: missing required field `{}` (`{}`) on `shape {}`",
                                   self->display, static_data_shown_ptr(child), name, types_ty_text(fty),
                                   shape_name),
                            self->span, error);
        }
        const struct scalar_refinement **refinement = slice_slice_pair_scalar_refinement_ref_map_get(
            self->field_refinements, (struct slice_slice_pair){shape_name, name});
        if (refinement)
            TRY(static_data_check_refinement_value(&val, &(*refinement)->kind, child, self->display,
                                                   self->span, error));
        PUSH(&values, val);
    }
    *out = plan_value_record(values);
    return true;
}

// static_data.rs:433-580
bool static_data_validator_validate_tagged_enum(struct static_data_validator *self,
                                                const struct json_val *json, struct slice enum_name,
                                                struct slice ptr, struct plan_value *out,
                                                struct type_error *error) {
    const struct slice_slice_types_ty_pair_list_pair_list *variants =
        slice_slice_slice_types_ty_pair_list_pair_list_map_get(self->shapes->tagged_enums, enum_name);
    if (!variants)
        return sink_err(
            TEXT("data-unsupported-type"),
            format("`{}` at `{}`: unknown enum `{}`", self->display, static_data_shown_ptr(ptr), enum_name),
            self->span, error);
    struct slice_types_ty_pair_list_option flat_fields =
        types_shapes_enum_record_fields(self->shapes, enum_name);
    if (!flat_fields.some)
        return sink_err(
            TEXT("data-unsupported-type"),
            format("`{}` at `{}`: unknown enum `{}`", self->display, static_data_shown_ptr(ptr), enum_name),
            self->span, error);

    struct slice variant_name = {};
    const struct slice_json_val_pair_list *obj_entries = nullptr;
    switch (json->kind) {
    case JSON_VAL_STR:
        variant_name = json->str;
        break;
    case JSON_VAL_OBJ: {
        const struct json_val *tag = static_data_field(&json->obj, TEXT("$"));
        if (!tag || tag->kind != JSON_VAL_STR)
            return sink_err(TEXT("data-enum-variant"),
                            format("`{}` at `{}`: tagged enum `{}` object must contain string field `\"$\"` "
                                   "naming the variant",
                                   self->display, static_data_shown_ptr(ptr), enum_name),
                            self->span, error);
        variant_name = tag->str;
        obj_entries = &json->obj;
        break;
    }
    default:
        return sink_err(
            TEXT("data-enum-variant"),
            format("`{}` at `{}`: expected tagged enum `{}` object or unit variant string, got {}",
                   self->display, static_data_shown_ptr(ptr), enum_name, static_data_json_kind(json)),
            self->span, error);
    }

    const struct slice_types_ty_pair_list *vfields = nullptr;
    for (uint32_t i = 0; i < variants->count && !vfields; i++)
        if (slice_equal(variants->at[i].first, variant_name))
            vfields = &variants->at[i].second;
    if (!vfields) {
        struct builder choices = {};
        for (uint32_t i = 0; i < variants->count; i++) {
            if (i)
                put(&choices, TEXT(", "));
            put_format(&choices, "\"{}\"", variants->at[i].first);
        }
        return sink_err(TEXT("data-enum-variant"),
                        format("`{}` at `{}`: `{}` has no variant `{}`; declared variants: {}", self->display,
                               static_data_shown_ptr(ptr), enum_name, variant_name, built(&choices)),
                        self->span, error);
    }

    if (!obj_entries && vfields->count)
        return sink_err(TEXT("data-enum-variant"),
                        format("`{}` at `{}`: variant `{}.{}` carries {} field(s) and must be a JSON object "
                               "`{{ \"$\": \"{}\", ... }}`",
                               self->display, static_data_shown_ptr(ptr), enum_name, variant_name,
                               vfields->count, variant_name),
                        self->span, error);

    // Build flattened tagged record matching `contract_lower`'s representation:
    // field 0 is the variant tag string, active variant fields hold their validated
    // values, inactive variant fields hold their canonical zero values.
    struct plan_value_list flat = {};
    PUSH(&flat, plan_value_str(variant_name));
    for (uint32_t i = 1; i < flat_fields.value.count; i++)
        PUSH(&flat, static_data_zero_value(&flat_fields.value.at[i].second, self->shapes));

    if (obj_entries) {
        for (uint32_t i = 0; i < obj_entries->count; i++) {
            struct slice key = obj_entries->at[i].first;
            if (slice_equal(key, TEXT("$")))
                continue;
            if (!static_data_declares(vfields, key)) {
                struct slice child = static_data_append_ptr(ptr, key);
                return sink_err(TEXT("data-unknown-field"),
                                format("`{}` at `{}`: unknown field `{}` on `{}.{}`", self->display,
                                       static_data_shown_ptr(child), key, enum_name, variant_name),
                                self->span, error);
            }
        }
        size_t offset = 1;
        struct size_option at = types_shapes_enum_variant_offset(self->shapes, enum_name, variant_name);
        if (at.some)
            offset = at.value;
        for (uint32_t i = 0; i < vfields->count; i++) {
            struct slice name = vfields->at[i].first;
            const struct types_ty *fty = &vfields->at[i].second;
            struct slice child = static_data_append_ptr(ptr, name);
            // The `$` entry names the variant; it is not a payload field.
            const struct json_val *input =
                slice_equal(name, TEXT("$")) ? nullptr : static_data_field(obj_entries, name);
            struct plan_value val = {};
            if (input) {
                TRY(static_data_validator_validate(self, input, fty, child, &val, error));
            } else if (fty->kind == TYPES_TY_OPTION) {
                val = PLAN_VALUE_NONE;
            } else {
                return sink_err(TEXT("data-missing-field"),
                                format("`{}` at `{}`: missing required field `{}` (`{}`) on `{}.{}`",
                                       self->display, static_data_shown_ptr(child), name, types_ty_text(fty),
                                       enum_name, variant_name),
                                self->span, error);
            }
            flat.at[offset + i] = val;
        }
    }

    *out = plan_value_record(flat);
    return true;
}

// static_data.rs:582-593
bool static_data_validator_mismatch(const struct static_data_validator *self, struct slice ptr,
                                    struct slice expected, const struct json_val *got, struct plan_value *out,
                                    struct type_error *error) {
    (void)out;
    return sink_err(TEXT("data-type-mismatch"),
                    format("`{}` at `{}`: expected {}, got {}", self->display, static_data_shown_ptr(ptr),
                           expected, static_data_json_kind(got)),
                    self->span, error);
}

// static_data.rs:598-623
// Canonical zero value matching `contract_lower` / `exact_runner::zero` for inactive tagged-enum
// payload slots.
static struct plan_value static_data_zero_value(const struct types_ty *ty,
                                                const struct types_shapes *shapes) {
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = 0.0};
    case TYPES_TY_ID:
        if (ty->id.carrier == ID_CARRIER_NUMBER)
            return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = 0.0};
        return plan_value_str(TEXT(""));
    case TYPES_TY_BOOL:
        return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = false};
    case TYPES_TY_STRING:
        return plan_value_str(TEXT(""));
    case TYPES_TY_ENUM:
        return plan_value_str(ty->enum_.count ? ty->enum_.at[0] : TEXT(""));
    case TYPES_TY_UNIT:
    case TYPES_TY_ACTION:
    case TYPES_TY_UNKNOWN:
        return plan_value_default();
    case TYPES_TY_OPTION:
        return PLAN_VALUE_NONE;
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST:
        return plan_value_list((struct plan_value_list){});
    case TYPES_TY_RECORD: {
        struct plan_value_list fields = {};
        const struct slice_types_ty_pair_list *declared =
            slice_slice_types_ty_pair_list_map_get(shapes->map, ty->record);
        for (uint32_t i = 0; declared && i < declared->count; i++)
            PUSH(&fields, static_data_zero_value(&declared->at[i].second, shapes));
        return plan_value_record(fields);
    }
    case TYPES_TY_TAGGED_ENUM: {
        struct plan_value_list fields = {};
        struct slice_types_ty_pair_list_option flat =
            types_shapes_enum_record_fields(shapes, ty->tagged_enum);
        for (uint32_t i = 0; flat.some && i < flat.value.count; i++)
            PUSH(&fields, static_data_zero_value(&flat.value.at[i].second, shapes));
        return plan_value_record(fields);
    }
    }
    UNREACHABLE("static data zero value of an unknown type");
}

// static_data.rs:625-672
bool static_data_check_refinement_value(const struct plan_value *val, const struct refinement_kind *kind,
                                        struct slice ptr, struct slice display, struct syntax_span span,
                                        struct type_error *error) {
    if (kind->kind == REFINEMENT_KIND_RANGE) {
        struct f64_option n = plan_value_as_number(val);
        if (n.some && (!isfinite(n.value) || n.value < kind->range.min || n.value > kind->range.max))
            return sink_err(TEXT("data-refinement-violated"),
                            format("`{}` at `{}`: value {} violates `where {}..{}`", display,
                                   static_data_shown_ptr(ptr), n.value, kind->range.min, kind->range.max),
                            span, error);
        return true;
    }
    struct slice_option text = plan_value_as_str(val);
    if (text.some && !text.value.length)
        return sink_err(TEXT("data-refinement-violated"),
                        format("`{}` at `{}`: empty string violates `where !isEmpty`", display,
                               static_data_shown_ptr(ptr)),
                        span, error);
    if (val->kind == PLAN_VALUE_LIST && !val->list.count)
        return sink_err(
            TEXT("data-refinement-violated"),
            format("`{}` at `{}`: empty list violates `where !isEmpty`", display, static_data_shown_ptr(ptr)),
            span, error);
    return true;
}

// static_data.rs:674-683
static struct slice static_data_json_kind(const struct json_val *v) {
    switch (v->kind) {
    case JSON_VAL_NULL:
        return TEXT("null");
    case JSON_VAL_BOOL:
        return TEXT("bool");
    case JSON_VAL_NUM:
        return TEXT("number");
    case JSON_VAL_STR:
        return TEXT("string");
    case JSON_VAL_ARR:
        return TEXT("array");
    case JSON_VAL_OBJ:
        return TEXT("object");
    }
    UNREACHABLE("JSON value of an unknown kind");
}

// static_data.rs:686-698
struct slice static_data_append_ptr(struct slice base, struct slice segment) {
    struct builder out = {};
    put(&out, base);
    put_byte(&out, '/');
    for (uint32_t i = 0; i < segment.length; i++) {
        char c = segment.at[i];
        if (c == '~')
            put(&out, TEXT("~0"));
        else if (c == '/')
            put(&out, TEXT("~1"));
        else
            put_byte(&out, c);
    }
    return built(&out);
}

// static_data.rs:700-706
struct slice static_data_shown_ptr(struct slice ptr) {
    return ptr.length ? ptr : TEXT("/");
}

// static_data.rs:721-730
struct json_parser json_parser_new(struct slice src, struct slice display, struct syntax_span span) {
    // RFC 8259 forbids a byte order mark, so none is stripped.
    return (struct json_parser){
        .src = src,
        .bytes = {(uint8_t *)src.at, src.length, src.length},
        .pos = 0,
        .display = display,
        .span = span,
    };
}

// static_data.rs:732-739
bool json_parser_err(const struct json_parser *self, struct slice id, struct slice msg,
                     struct type_error *error) {
    struct size_size_pair at = json_parser_line_col(self);
    return sink_err(id, format("`{}`:{}:{}: {}", self->display, at.first, at.second, msg), self->span, error);
}

// static_data.rs:741-758
static struct size_size_pair json_parser_line_col(const struct json_parser *self) {
    size_t end = self->pos < self->src.length ? self->pos : self->src.length;
    // Move back to a character boundary: a continuation byte starts inside a character.
    while (end > 0 && end < self->src.length && ((unsigned char)self->src.at[end] & 0xC0) == 0x80)
        end--;
    size_t line = 1, col = 1;
    for (size_t i = 0; i < end; i++) {
        if (self->src.at[i] == '\n') {
            line++;
            col = 1;
        } else {
            col++;
        }
    }
    return (struct size_size_pair){line, col};
}

// static_data.rs:760-768
void json_parser_skip_ws(struct json_parser *self) {
    while (self->pos < self->bytes.count) {
        uint8_t b = self->bytes.at[self->pos];
        if (b != ' ' && b != '\t' && b != '\r' && b != '\n')
            break;
        self->pos++;
    }
}
