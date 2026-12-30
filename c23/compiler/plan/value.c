// plan/src/value.rs
#include "plan.h"

// InlineStr::CAP: text of up to this many bytes is held inline, longer text is shared.
enum { INLINE_STR_CAP = 14 };

enum conforms_spec_kind {
    CONFORMS_NUM,
    CONFORMS_BOOL,
    CONFORMS_STR,
    CONFORMS_ENUM_STR,
    CONFORMS_OPT_STR,
    CONFORMS_OPT_NUM,
    CONFORMS_OPT_BOOL,
    CONFORMS_STR_LIST,
    CONFORMS_OTHER,
};

// The check of one field of a record element, by its type's kind.
struct conforms_spec {
    enum conforms_spec_kind kind;
    struct fields_range fields;
    uint32_t ty;
};

static struct u8_list_option plan_value_str_bytes(const struct plan_value *self);
static bool plan_value_conforms_string(const struct plan_value *self, const struct plan *plan,
                                       struct fields_range fields);
static bool plan_value_conforms_finite(const struct plan_value *self, const struct plan *plan, uint32_t ty,
                                       bool finite);
static size_t plan_value_shallow_encoded_hint(const struct plan_value *self);
static size_t plan_value_sampled_encoded_len(const struct plan_value *self, uint8_t depth);
static struct conforms_spec conforms_spec_of(const struct plan *plan, uint32_t field_ty);
static bool conforms_spec_matches(const struct conforms_spec *spec, const struct plan_value *v,
                                  const struct plan *plan, bool finite);
static bool plan_value_conforms_list(const struct plan_value *self, const struct plan *plan, uint32_t ty,
                                     uint32_t elem, bool finite);
static bool plan_value_conforms_records(const struct plan_value *self, const struct plan *plan,
                                        const struct types_row *elem_row, bool finite);
static const struct plan_value_list *plan_value_items(const struct plan_value *self);
static void push_le(struct u8_list *buf, uint64_t value, int bytes);
static size_t sat_add(size_t a, size_t b);
static size_t sat_mul(size_t a, size_t b);

// value.rs:76-89
bool plan_value_equal(const struct plan_value *self, const struct plan_value *other) {
    if (self->kind != other->kind)
        return false;
    switch (self->kind) {
    case PLAN_VALUE_NUMBER:
        return self->number == other->number;
    case PLAN_VALUE_BOOL:
        return self->bool_ == other->bool_;
    case PLAN_VALUE_STR:
        return slice_equal(self->str, other->str);
    case PLAN_VALUE_UNIT:
        return true;
    case PLAN_VALUE_OPTION:
        if (!self->option || !other->option)
            return self->option == other->option;
        return plan_value_equal(self->option, other->option);
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        const struct plan_value_list *a = plan_value_items(self);
        const struct plan_value_list *b = plan_value_items(other);
        if (a->count != b->count)
            return false;
        for (uint32_t i = 0; i < a->count; i++)
            if (!plan_value_equal(&a->at[i], &b->at[i]))
                return false;
        return true;
    }
    }
    return false;
}

// value.rs:120-122
struct plan_value plan_value_default(void) {
    return (struct plan_value){.kind = PLAN_VALUE_UNIT};
}

// value.rs:128-133
struct plan_value plan_value_str(struct slice s) {
    return (struct plan_value){.kind = PLAN_VALUE_STR, .str = s};
}

// value.rs:138-140
struct slice plan_value_text(const struct plan_value *self) {
    return self->kind == PLAN_VALUE_STR ? self->str : (struct slice){};
}

// value.rs:153-159
// The text's length in bytes, read without checking it is UTF-8 (it is by construction); 0 for
// any other value.
size_t plan_value_text_len(const struct plan_value *self) {
    return self->kind == PLAN_VALUE_STR ? self->str.length : 0;
}

// value.rs:163-165
bool plan_value_is_str(const struct plan_value *self) {
    return self->kind == PLAN_VALUE_STR;
}

// value.rs:169-175
// The text as shared text: the value's own allocation, or a new one for inline text. For a caller
// that keeps text beyond the value.
struct slice_option plan_value_to_shared_str(const struct plan_value *self) {
    if (self->kind != PLAN_VALUE_STR)
        return (struct slice_option){};
    return (struct slice_option){true, self->str};
}

// value.rs:181-187
bool plan_value_same_str(const struct plan_value *a, const struct plan_value *b) {
    if (a->kind != PLAN_VALUE_STR || b->kind != PLAN_VALUE_STR)
        return false;
    bool a_inline = a->str.length <= INLINE_STR_CAP;
    bool b_inline = b->str.length <= INLINE_STR_CAP;
    if (a_inline != b_inline)
        return false;
    if (a_inline)
        return slice_equal(a->str, b->str);
    return a->str.at == b->str.at && a->str.length == b->str.length;
}

// value.rs:210-216
static struct u8_list_option plan_value_str_bytes(const struct plan_value *self) {
    if (self->kind != PLAN_VALUE_STR)
        return (struct u8_list_option){};
    return (struct u8_list_option){true, {(uint8_t *)self->str.at, self->str.length, self->str.length}};
}

// value.rs:219-221
struct plan_value plan_value_some(struct plan_value v) {
    return (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = BOX(v)};
}

// value.rs:224-224
const struct plan_value PLAN_VALUE_NONE = {.kind = PLAN_VALUE_OPTION};

// value.rs:227-229
struct plan_value plan_value_record(struct plan_value_list fields) {
    return (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = fields};
}

// value.rs:232-234
struct plan_value plan_value_list(struct plan_value_list items) {
    return (struct plan_value){.kind = PLAN_VALUE_LIST, .list = items};
}

// value.rs:237-242
struct f64_option plan_value_as_number(const struct plan_value *self) {
    if (self->kind != PLAN_VALUE_NUMBER)
        return (struct f64_option){};
    return (struct f64_option){true, self->number};
}

// value.rs:246-252
struct slice_option plan_value_as_str(const struct plan_value *self) {
    if (self->kind != PLAN_VALUE_STR)
        return (struct slice_option){};
    return (struct slice_option){true, self->str};
}

// value.rs:255-260
struct bool_option plan_value_as_bool(const struct plan_value *self) {
    if (self->kind != PLAN_VALUE_BOOL)
        return (struct bool_option){};
    return (struct bool_option){true, self->bool_};
}

// value.rs:264-266
bool plan_value_conforms(const struct plan_value *self, const struct plan *plan, uint32_t ty) {
    return plan_value_conforms_finite(self, plan, ty, true);
}

// value.rs:270-272
bool plan_value_typed(const struct plan_value *self, const struct plan *plan, uint32_t ty) {
    return plan_value_conforms_finite(self, plan, ty, false);
}

// value.rs:275-283
static bool plan_value_conforms_string(const struct plan_value *self, const struct plan *plan,
                                       struct fields_range fields) {
    if (fields_range_is_empty(fields))
        return true;
    struct slice text = plan_value_text(self);
    for (uint32_t i = 0; i < fields.len; i++)
        if (slice_equal(plan_str(plan, plan_field(plan, fields.start + i)->name), text))
            return true;
    return false;
}

// value.rs:285-404
static bool plan_value_conforms_finite(const struct plan_value *self, const struct plan *plan, uint32_t ty,
                                       bool finite) {
    const struct types_row *row = plan_type(plan, ty);
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
        return self->kind == PLAN_VALUE_NUMBER && (!finite || isfinite(self->number));
    case TYPE_KIND_BOOL:
        return self->kind == PLAN_VALUE_BOOL;
    case TYPE_KIND_STRING:
        return self->kind == PLAN_VALUE_STR && plan_value_conforms_string(self, plan, row->fields);
    case TYPE_KIND_UNIT:
        return self->kind == PLAN_VALUE_UNIT;
    case TYPE_KIND_OPTION:
        if (self->kind != PLAN_VALUE_OPTION)
            return false;
        return !self->option
               || (row->elem.some && plan_value_conforms_finite(self->option, plan, row->elem.value, finite));
    case TYPE_KIND_LIST:
        return self->kind == PLAN_VALUE_LIST && row->elem.some
               && plan_value_conforms_list(self, plan, ty, row->elem.value, finite);
    case TYPE_KIND_RECORD:
        if (self->kind != PLAN_VALUE_RECORD || self->record.count != row->fields.len)
            return false;
        for (uint32_t i = 0; i < row->fields.len; i++) {
            const struct fields_row *f = plan_field(plan, row->fields.start + i);
            if (!plan_value_conforms_finite(&self->record.at[i], plan, f->ty, finite))
                return false;
        }
        return true;
    }
    return false;
}

// The check of a list's items against the element type `elem` of the list type `ty`.
static bool plan_value_conforms_list(const struct plan_value *self, const struct plan *plan, uint32_t ty,
                                     uint32_t elem, bool finite) {
    if (plan_list_length_violation(plan, ty, self->list.count).some)
        return false;
    const struct types_row *elem_row = plan_type(plan, elem);
    switch (elem_row->kind) {
    case TYPE_KIND_NUMBER:
        EACH (v, self->list)
            if (v->kind != PLAN_VALUE_NUMBER || (finite && !isfinite(v->number)))
                return false;
        return true;
    case TYPE_KIND_BOOL:
        EACH (v, self->list)
            if (v->kind != PLAN_VALUE_BOOL)
                return false;
        return true;
    case TYPE_KIND_STRING:
        if (!fields_range_is_empty(elem_row->fields))
            break;
        EACH (v, self->list)
            if (v->kind != PLAN_VALUE_STR)
                return false;
        return true;
    case TYPE_KIND_RECORD:
        if (elem_row->fields.len <= 16)
            return plan_value_conforms_records(self, plan, elem_row, finite);
        break;
    default:
        break;
    }
    EACH (v, self->list)
        if (!plan_value_conforms_finite(v, plan, elem, finite))
            return false;
    return true;
}

// The check of a list of records with at most 16 fields: each field is checked by its kind.
static bool plan_value_conforms_records(const struct plan_value *self, const struct plan *plan,
                                        const struct types_row *elem_row, bool finite) {
    uint32_t count = elem_row->fields.len;
    struct conforms_spec specs[16] = {};
    for (uint32_t i = 0; i < count; i++)
        specs[i] = conforms_spec_of(plan, plan->fields.at[elem_row->fields.start + i].ty);
    EACH (item, self->list) {
        if (item->kind != PLAN_VALUE_RECORD || item->record.count != count)
            return false;
        for (uint32_t i = 0; i < count; i++)
            if (!conforms_spec_matches(&specs[i], &item->record.at[i], plan, finite))
                return false;
    }
    return true;
}

// How a record field of type `field_ty` is checked.
static struct conforms_spec conforms_spec_of(const struct plan *plan, uint32_t field_ty) {
    const struct conforms_spec other = {.kind = CONFORMS_OTHER, .ty = field_ty};
    const struct types_row *fr = plan_type(plan, field_ty);
    switch (fr->kind) {
    case TYPE_KIND_NUMBER:
        return (struct conforms_spec){.kind = CONFORMS_NUM};
    case TYPE_KIND_BOOL:
        return (struct conforms_spec){.kind = CONFORMS_BOOL};
    case TYPE_KIND_STRING:
        if (fields_range_is_empty(fr->fields))
            return (struct conforms_spec){.kind = CONFORMS_STR};
        return (struct conforms_spec){.kind = CONFORMS_ENUM_STR, .fields = fr->fields};
    case TYPE_KIND_OPTION: {
        const struct types_row *o = fr->elem.some ? plan_type(plan, fr->elem.value) : nullptr;
        if (o && o->kind == TYPE_KIND_STRING && fields_range_is_empty(o->fields))
            return (struct conforms_spec){.kind = CONFORMS_OPT_STR};
        if (o && o->kind == TYPE_KIND_NUMBER)
            return (struct conforms_spec){.kind = CONFORMS_OPT_NUM};
        if (o && o->kind == TYPE_KIND_BOOL)
            return (struct conforms_spec){.kind = CONFORMS_OPT_BOOL};
        return other;
    }
    case TYPE_KIND_LIST:
        if (fr->elem.some) {
            const struct types_row *l = plan_type(plan, fr->elem.value);
            if (l->kind == TYPE_KIND_STRING && fields_range_is_empty(l->fields))
                return (struct conforms_spec){.kind = CONFORMS_STR_LIST, .ty = field_ty};
        }
        return other;
    default:
        return other;
    }
}

// Whether `v` passes the check of one record field.
static bool conforms_spec_matches(const struct conforms_spec *spec, const struct plan_value *v,
                                  const struct plan *plan, bool finite) {
    switch (spec->kind) {
    case CONFORMS_NUM:
        return v->kind == PLAN_VALUE_NUMBER && (!finite || isfinite(v->number));
    case CONFORMS_BOOL:
        return v->kind == PLAN_VALUE_BOOL;
    case CONFORMS_STR:
        return v->kind == PLAN_VALUE_STR;
    case CONFORMS_ENUM_STR:
        return v->kind == PLAN_VALUE_STR && plan_value_conforms_string(v, plan, spec->fields);
    case CONFORMS_OPT_STR:
    case CONFORMS_OPT_NUM:
    case CONFORMS_OPT_BOOL:
        if (v->kind != PLAN_VALUE_OPTION)
            return false;
        if (!v->option)
            return true;
        if (spec->kind == CONFORMS_OPT_STR)
            return v->option->kind == PLAN_VALUE_STR;
        if (spec->kind == CONFORMS_OPT_NUM)
            return v->option->kind == PLAN_VALUE_NUMBER && (!finite || isfinite(v->option->number));
        return v->option->kind == PLAN_VALUE_BOOL;
    case CONFORMS_STR_LIST:
        if (v->kind != PLAN_VALUE_LIST || plan_list_length_violation(plan, spec->ty, v->list.count).some)
            return false;
        EACH (x, v->list)
            if (x->kind != PLAN_VALUE_STR)
                return false;
        return true;
    case CONFORMS_OTHER:
        return plan_value_conforms_finite(v, plan, spec->ty, finite);
    }
    return false;
}

// value.rs:410-412
void plan_value_encode(const struct plan_value *self, struct bytes_writer *w) {
    plan_value_encode_into(self, &w->buf);
}

// value.rs:414-453
void plan_value_encode_into(const struct plan_value *self, struct u8_list *buf) {
    switch (self->kind) {
    case PLAN_VALUE_NUMBER: {
        uint64_t bits;
        memcpy(&bits, &self->number, sizeof bits);
        PUSH(buf, 0);
        push_le(buf, bits, 8);
        return;
    }
    case PLAN_VALUE_BOOL:
        PUSH(buf, 1);
        PUSH(buf, (uint8_t)self->bool_);
        return;
    case PLAN_VALUE_STR: {
        struct u8_list bytes = plan_value_str_bytes(self).value;
        PUSH(buf, 2);
        push_le(buf, bytes.count, 4);
        EXTEND(buf, bytes);
        return;
    }
    case PLAN_VALUE_UNIT:
        PUSH(buf, 3);
        return;
    case PLAN_VALUE_OPTION:
        if (!self->option) {
            PUSH(buf, 4);
            return;
        }
        PUSH(buf, 5);
        plan_value_encode_into(self->option, buf);
        return;
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        const struct plan_value_list *items = plan_value_items(self);
        PUSH(buf, self->kind == PLAN_VALUE_LIST ? 6 : 7);
        push_le(buf, items->count, 4);
        for (uint32_t i = 0; i < items->count; i++)
            plan_value_encode_into(&items->at[i], buf);
        return;
    }
    }
}

// value.rs:456-458
// Bounded byte-capacity estimate for `Value::to_bytes`.
static size_t plan_value_shallow_encoded_hint(const struct plan_value *self) {
    size_t n = plan_value_sampled_encoded_len(self, 0);
    return n < 4 * 1024 * 1024 ? n : 4 * 1024 * 1024;
}

// value.rs:460-499
static size_t plan_value_sampled_encoded_len(const struct plan_value *self, uint8_t depth) {
    switch (self->kind) {
    case PLAN_VALUE_UNIT:
        return 1;
    case PLAN_VALUE_OPTION:
        if (!self->option)
            return 1;
        if (depth >= 4)
            return 10;
        return 1 + plan_value_sampled_encoded_len(self->option, depth + 1);
    case PLAN_VALUE_BOOL:
        return 2;
    case PLAN_VALUE_NUMBER:
        return 9;
    case PLAN_VALUE_STR:
        return 5 + plan_value_text_len(self);
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        const struct plan_value_list *items = plan_value_items(self);
        size_t n = items->count;
        if (n == 0)
            return 5;
        if (depth >= 4)
            return sat_add(5, sat_mul(n, 12));
        if (n <= 16) {
            size_t total = 5;
            for (uint32_t i = 0; i < n; i++)
                total = sat_add(total, plan_value_sampled_encoded_len(&items->at[i], depth + 1));
            return total;
        }
        // Allow one eighth for variation. Bound the estimate by the smallest sample so one large row
        // cannot dominate it.
        size_t first = plan_value_sampled_encoded_len(&items->at[0], depth + 1);
        size_t mid = plan_value_sampled_encoded_len(&items->at[n / 2], depth + 1);
        size_t last = plan_value_sampled_encoded_len(&items->at[n - 1], depth + 1);
        size_t lo = first < mid ? first : mid;
        if (last < lo)
            lo = last;
        size_t sum = sat_add(sat_add(first, mid), last);
        size_t avg = sum / 3 + (sum % 3 != 0);
        size_t per = sat_add(avg, avg / 8);
        size_t cap = sat_mul(lo, 2);
        if (cap < 16)
            cap = 16;
        if (per > cap)
            per = cap;
        return sat_add(5, sat_mul(n, per));
    }
    }
    return 0;
}

// value.rs:502-506
struct u8_list plan_value_to_bytes(const struct plan_value *self) {
    struct bytes_writer w = bytes_writer_with_capacity(plan_value_shallow_encoded_hint(self));
    plan_value_encode(self, &w);
    return bytes_writer_into_vec(w);
}

// value.rs:536-538
bool plan_value_unbounded(uint64_t arg0, size_t arg1, struct plan_error *error) {
    (void)arg0;
    (void)arg1;
    (void)error;
    return true;
}

static const struct plan_value_list *plan_value_items(const struct plan_value *self) {
    return self->kind == PLAN_VALUE_LIST ? &self->list : &self->record;
}

// Appends the low `bytes` bytes of `value`, least significant first.
static void push_le(struct u8_list *buf, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; i++)
        PUSH(buf, (uint8_t)(value >> (8 * i)));
}

static size_t sat_add(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

static size_t sat_mul(size_t a, size_t b) {
    return b && a > SIZE_MAX / b ? SIZE_MAX : a * b;
}
