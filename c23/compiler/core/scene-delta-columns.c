// engine/core/src/scene_delta_columns.rs
#include "core.h"

static void columns_put_le(struct u8_list *bytes, uint64_t value, uint32_t width) {
    for (uint32_t i = 0; i < width; i++)
        PUSH(bytes, (uint8_t)(value >> (8 * i)));
}

static struct u8_list columns_bytes_of(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, text.length};
}

// The entry of `column` in rows sorted by ordinal, by binary search.
static struct size_size_result columns_find(struct u16_columns_value_pair_list rows, uint16_t column) {
    size_t low = 0, high = rows.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (rows.at[mid].first < column)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < rows.count && rows.at[low].first == column)
        return (struct size_size_result){.ok = true, .value = low};
    return (struct size_size_result){.ok = false, .error = low};
}

static size_t columns_value_bytes(const struct columns_value *value) {
    if (value->kind == COLUMNS_VALUE_STR)
        return 4 + scene_delta_text_len(&value->str);
    if (value->kind == COLUMNS_VALUE_BOOL)
        return 1;
    return 8;
}

static void columns_value_put_debug(struct builder *b, const struct columns_value *value) {
    if (value->kind == COLUMNS_VALUE_STR) {
        put(b, TEXT("Str("));
        scene_delta_text_debug(b, &value->str);
        put(b, TEXT(")"));
    } else if (value->kind == COLUMNS_VALUE_BOOL) {
        put_format(b, "Bool({})", value->bool_);
    } else if (value->kind == COLUMNS_VALUE_INT) {
        put_format(b, "Int({})", value->int_);
    } else {
        put_format(b, "Float({})", value->float_);
    }
}

// An integer the property's 64 bits hold exactly.
static bool columns_int_exact(double n) {
    return isfinite(n) && n >= (double)INT64_MIN && n < -(double)INT64_MIN && n == (double)(int64_t)n;
}

// scene_delta_columns.rs:48-50
struct u16_columns_value_pair_list core_columns_rows_rows(const struct core_columns_rows *self) {
    return self->value;
}

// scene_delta_columns.rs:51-54
const struct columns_value *core_columns_rows_get(const struct core_columns_rows *self, uint16_t column) {
    struct size_size_result at = columns_find(self->value, column);
    if (!at.ok)
        return nullptr;
    return &self->value.at[at.value].second;
}

// scene_delta_columns.rs:55-57
bool core_columns_rows_same(const struct core_columns_rows *self, struct set *other) {
    return u16_columns_value_pair_list_equal(self->value, other->rows(other->self));
}

// scene_delta_columns.rs:58-65
size_t core_columns_rows_bytes(const struct core_columns_rows *self) {
    size_t total = 2;
    EACH (row, self->value) {
        total += 3 + columns_value_bytes(&row->second);
    }
    return total;
}

// scene_delta_columns.rs:66-87
void core_columns_rows_encode(const struct core_columns_rows *self, struct u8_list *bytes) {
    columns_put_le(bytes, (uint16_t)self->value.count, 2);
    EACH (row, self->value) {
        const struct columns_value *value = &row->second;
        columns_put_le(bytes, row->first, 2);
        if (value->kind == COLUMNS_VALUE_STR) {
            PUSH(bytes, COLUMNS_KIND_STR);
            columns_put_le(bytes, scene_delta_text_len(&value->str), 4);
            EXTEND(bytes, columns_bytes_of(value->str.value));
        } else if (value->kind == COLUMNS_VALUE_BOOL) {
            PUSH(bytes, COLUMNS_KIND_BOOL);
            PUSH(bytes, (uint8_t)value->bool_);
        } else if (value->kind == COLUMNS_VALUE_INT) {
            PUSH(bytes, COLUMNS_KIND_INT);
            columns_put_le(bytes, (uint64_t)value->int_, 8);
        } else {
            PUSH(bytes, COLUMNS_KIND_FLOAT);
            columns_put_le(bytes, value->float_, 8);
        }
    }
}

// scene_delta_columns.rs:105-107
void columns_carried_debug(struct builder *b, const struct columns_carried *self) {
    struct u16_columns_value_pair_list rows = self->value->rows(self->value->self);
    put(b, TEXT("["));
    EACH (row, rows) {
        if (row != rows.at)
            put(b, TEXT(", "));
        put_format(b, "({}, ", row->first);
        columns_value_put_debug(b, &row->second);
        put(b, TEXT(")"));
    }
    put(b, TEXT("]"));
}

// scene_delta_columns.rs:110-112
uint8_t columns_carried_bit(const struct columns_carried *self) {
    (void)self;
    return 2;
}

// scene_delta_columns.rs:113-115
size_t columns_carried_bytes(const struct columns_carried *self) {
    return self->value->bytes(self->value->self);
}

// scene_delta_columns.rs:116-118
void columns_carried_encode(const struct columns_carried *self, struct u8_list *bytes) {
    self->value->encode(self->value->self, bytes);
}

// scene_delta_columns.rs:119-123
bool columns_carried_same(const struct columns_carried *self, struct styles_part *other) {
    if (other->bit(other->self) != 2)
        return false;
    const struct columns_carried *rhs = other->self;
    return self->value == rhs->value || self->value->same(self->value->self, rhs->value);
}

// scene_delta_columns.rs:124-138
uint64_t columns_carried_digest(const struct columns_carried *self) {
    struct u16_columns_value_pair_list rows = self->value->rows(self->value->self);
    uint64_t h = styles_mix_u64(FNV_OFFSET, rows.count);
    EACH (row, rows) {
        const struct columns_value *value = &row->second;
        h = styles_mix_u64(h, row->first);
        if (value->kind == COLUMNS_VALUE_STR)
            h = styles_mix_bytes(styles_mix_u64(h, 0), columns_bytes_of(value->str.value));
        else if (value->kind == COLUMNS_VALUE_BOOL)
            h = styles_mix_u64(styles_mix_u64(h, 1), value->bool_);
        else if (value->kind == COLUMNS_VALUE_INT)
            h = styles_mix_u64(styles_mix_u64(h, 2), (uint64_t)value->int_);
        else
            h = styles_mix_u64(styles_mix_u64(h, 3), value->float_);
    }
    return h;
}

// scene_delta_columns.rs:140-142
struct set *columns_held(const struct core_styles_retained *record) {
    const struct columns_carried *part = core_styles_retained_part_columns_carried(record);
    return part ? SHARE(part->value) : nullptr;
}

// scene_delta_columns.rs:144-148
bool columns_staged_apply(const struct columns_staged *self, struct core_styles_retained *record,
                          struct core_fault *error) {
    struct set *set = columns_held(record);
    const struct columns_value *value = self->value.some ? &self->value.value : nullptr;
    if (!self->link->write(&set, self->column, value, error))
        return false;
    struct styles_part *part = nullptr;
    if (set)
        part = BOX(columns_carried_as_styles_part(BOX((struct columns_carried){set})));
    return core_styles_retained_replace(record, 2, part, error);
}

// scene_delta_columns.rs:149-151
struct slice_option columns_staged_refused(const struct columns_staged *self) {
    if (!self->refused)
        return (struct slice_option){};
    return (struct slice_option){true, self->link->line(self->column)};
}

// scene_delta_columns.rs:152-154
struct u16_columns_value_ref_pair_option columns_staged_column(const struct columns_staged *self) {
    const struct columns_value *value = self->value.some ? &self->value.value : nullptr;
    return (struct u16_columns_value_ref_pair_option){true, {self->column, value}};
}

static struct slice columns_no_line(uint16_t column) {
    (void)column;
    return (struct slice){};
}

// scene_delta_columns.rs:178-186
struct columns_link columns_link(void (*number)(double, struct builder *)) {
    return (struct columns_link){
        .value = columns_value,
        .write = columns_write,
        .number = number,
        .line = columns_no_line,
        .lines = core_turn_unset_lines,
    };
}

// scene_delta_columns.rs:188-214
bool columns_value(const struct columns_link *link, enum columns_kind kind, struct operand operand,
                   bool (*intern)(void *context, struct slice, struct scene_delta_text *out,
                                  struct core_fault *error),
                   void *context, struct columns_value *out, struct core_fault *error) {
    if (kind == COLUMNS_KIND_STR && operand.kind == OPERAND_TEXT) {
        struct scene_delta_text text;
        if (!intern(context, operand.text, &text, error))
            return false;
        *out = (struct columns_value){.kind = COLUMNS_VALUE_STR, .str = text};
        return true;
    }
    if (kind == COLUMNS_KIND_STR && operand.kind == OPERAND_NUMBER) {
        struct builder number = {};
        link->number(operand.number, &number);
        struct scene_delta_text text;
        if (!intern(context, built(&number), &text, error))
            return false;
        *out = (struct columns_value){.kind = COLUMNS_VALUE_STR, .str = text};
        return true;
    }
    if (kind == COLUMNS_KIND_BOOL && operand.kind == OPERAND_BOOL) {
        *out = (struct columns_value){.kind = COLUMNS_VALUE_BOOL, .bool_ = operand.bool_};
        return true;
    }
    if (kind == COLUMNS_KIND_INT && operand.kind == OPERAND_NUMBER && columns_int_exact(operand.number)) {
        *out = (struct columns_value){.kind = COLUMNS_VALUE_INT, .int_ = (int64_t)operand.number};
        return true;
    }
    if (kind == COLUMNS_KIND_FLOAT && operand.kind == OPERAND_NUMBER) {
        *out =
            (struct columns_value){.kind = COLUMNS_VALUE_FLOAT, .float_ = action_held_bits(operand.number)};
        return true;
    }
    *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
    return false;
}

// scene_delta_columns.rs:216-234
bool columns_write(struct set **held, uint16_t column, const struct columns_value *value,
                   struct core_fault *error) {
    struct u16_columns_value_pair_list old =
        *held ? (*held)->rows((*held)->self) : (struct u16_columns_value_pair_list){};
    struct size_size_result at = columns_find(old, column);
    bool unchanged = false;
    if (at.ok && value)
        unchanged = columns_value_equal(&old.at[at.value].second, value);
    else if (!at.ok && !value)
        unchanged = true;
    if (unchanged)
        return true;
    struct u16_columns_value_pair_option pair = {};
    if (value)
        pair = (struct u16_columns_value_pair_option){true, {column, columns_value_clone(value)}};
    struct u16_columns_value_pair_list rows = {};
    if (!properties_edited_u16_columns_value_pair(old, at, pair, &rows, error))
        return false;
    *held = nullptr;
    if (rows.count)
        *held = BOX(core_columns_rows_as_set(BOX((struct core_columns_rows){rows})));
    return true;
}
