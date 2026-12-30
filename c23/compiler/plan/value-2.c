// plan/src/value.rs
#include "plan.h"

// The longest text held inline in a value, in bytes (`InlineStr::CAP`).
enum : uint32_t { VALUE_INLINE_CAP = 14 };

static bool plan_value_decode_container(uint8_t tag, struct bytes_reader *r, uint32_t depth,
                                        struct value_pool *pool,
                                        bool (*charge)(void *context, uint64_t, size_t,
                                                       struct plan_error *error),
                                        void *context, struct plan_value *out, struct plan_error *error);
static uint64_t value_text_hash(struct slice s);
static struct plan_value_list objects_get_empty(struct objects *self, bool record);
static uint64_t value_shallow_hash(const struct plan_value *v);
static bool value_shallow_eq(const struct plan_value *a, const struct plan_value *b);

// The value of a list or a record of `items`.
static struct plan_value items_value(bool record, struct plan_value_list items) {
    if (record)
        return (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = items};
    return (struct plan_value){.kind = PLAN_VALUE_LIST, .list = items};
}

// Eight little-endian bytes as one word.
static uint64_t value_load_8(const uint8_t *at) {
    uint64_t word = 0;
    for (size_t i = 0; i < 8; i++)
        word |= (uint64_t)at[i] << (8 * i);
    return word;
}

// The items of `stack[start..]`, taken off the stack.
static struct plan_value_list take_from_stack(struct plan_value_list *stack, size_t start) {
    struct plan_value_list rest = SUBLIST(*stack, start, stack->count);
    struct plan_value_list items = COPY(rest);
    stack->count = (uint32_t)start;
    return items;
}

// A table size for `want` entries: the next power of two, from 256 up to `most`.
static size_t table_slots(size_t want, size_t most) {
    size_t slots = 1;
    while (slots < want)
        slots *= 2;
    return slots < 256 ? 256 : slots > most ? most : slots;
}

// value.rs:557-592
static bool plan_value_decode_depth(struct bytes_reader *r, uint32_t depth, struct value_pool *pool,
                                    bool (*charge)(void *context, uint64_t, size_t, struct plan_error *error),
                                    void *context, struct plan_value *out, struct plan_error *error) {
    if (depth > 64) {
        *error = (struct plan_error){.kind = PLAN_ERROR_VALUE_TOO_DEEP};
        return false;
    }
    uint8_t tag;
    TRY(bytes_reader_u8(r, &tag, error));
    switch (tag) {
    case 0: {
        double n;
        TRY(bytes_reader_f64(r, &n, error));
        if (!isfinite(n)) {
            *error = (struct plan_error){.kind = PLAN_ERROR_NON_FINITE_VALUE};
            return false;
        }
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
        break;
    }
    case 1: {
        uint8_t b;
        TRY(bytes_reader_u8(r, &b, error));
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b != 0};
        break;
    }
    case 2: {
        struct slice s;
        TRY(bytes_reader_str(r, &s, error));
        TRY(charge(context, 0, s.length, error));
        if (s.length <= VALUE_INLINE_CAP) {
            pool->unique = false;
            *out = (struct plan_value){.kind = PLAN_VALUE_STR, .str = s};
            return true;
        }
        pool->unique = s.length > VALUE_STRINGS_SHORT;
        *out = (struct plan_value){.kind = PLAN_VALUE_STR,
                                   .str = value_strings_get(&pool->strings, s, bytes_reader_remaining(r))};
        return true;
    }
    case 3:
        *out = (struct plan_value){.kind = PLAN_VALUE_UNIT};
        break;
    case 4:
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        break;
    case 5:
    case 6:
    case 7:
        return plan_value_decode_container(tag, r, depth, pool, charge, context, out, error);
    default:
        *error = (struct plan_error){.kind = PLAN_ERROR_UNKNOWN_VALUE_TAG, .unknown_value_tag = tag};
        return false;
    }
    pool->unique = false;
    return true;
}

// value.rs:594-639
static bool plan_value_decode_container(uint8_t tag, struct bytes_reader *r, uint32_t depth,
                                        struct value_pool *pool,
                                        bool (*charge)(void *context, uint64_t, size_t,
                                                       struct plan_error *error),
                                        void *context, struct plan_value *out, struct plan_error *error) {
    if (tag == 5) {
        struct plan_value inner = {};
        TRY(plan_value_decode_depth(r, depth + 1, pool, charge, context, &inner, error));
        struct plan_value *shared =
            options_get(&pool->options, inner, pool->unique, bytes_reader_remaining(r));
        pool->unique = true;
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = shared};
        return true;
    }
    size_t n;
    TRY(bytes_reader_count(r, &n, error));
    TRY(charge(context, (uint64_t)n, 0, error));
    bool record = tag == 7;
    if (n == 0) {
        struct plan_value_list items = objects_get_empty(&pool->objects, record);
        pool->unique = false;
        *out = items_value(record, items);
        return true;
    }
    // Gather children on the pool's stack to avoid a temporary vector per object.
    size_t start = pool->stack.count;
    size_t headroom = depth == 0 && n > 64 ? 32 : 0;
    size_t reserve = bytes_reader_reserve(r, n + headroom, 1);
    if (reserve > RESERVE)
        reserve = RESERVE;
    if (pool->stack.room - pool->stack.count < reserve)
        list_grow((void **)&pool->stack.at, &pool->stack.room, pool->stack.count, (uint32_t)reserve,
                  sizeof *pool->stack.at);
    bool unique = false;
    for (size_t i = 0; i < n; i++) {
        struct plan_value item = {};
        TRY(plan_value_decode_depth(r, depth + 1, pool, charge, context, &item, error));
        unique |= pool->unique;
        PUSH(&pool->stack, item);
    }
    struct plan_value_list items =
        objects_get(&pool->objects, record, &pool->stack, start, unique, bytes_reader_remaining(r));
    pool->unique = unique || items.count > OBJECTS_LONGEST;
    *out = items_value(record, items);
    return true;
}

static bool plan_value_charge_unbounded(void *context, uint64_t nodes, size_t text, struct plan_error *error) {
    (void)context;
    return plan_value_unbounded(nodes, text, error);
}

// value.rs:540-553
static bool plan_value_decode_one(struct u8_list bytes,
                                  bool (*charge)(void *context, uint64_t, size_t, struct plan_error *error),
                                  void *context, struct plan_value *out, struct plan_error *error) {
    struct bytes_reader r = bytes_reader_new(bytes);
    struct value_pool pool = {};
    // Each container reserves its immediate children before allocation. A present option uses the
    // node already reserved for its payload.
    TRY(charge(context, 1, 0, error));
    TRY(plan_value_decode_depth(&r, 0, &pool, charge, context, out, error));
    if (!bytes_reader_is_empty(&r)) {
        *error = (struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES, .trailing_bytes = bytes_reader_remaining(&r)};
        return false;
    }
    return true;
}

// value.rs:515-517
bool plan_value_from_bytes(struct u8_list bytes, struct plan_value *out, struct plan_error *error) {
    return plan_value_decode_one(bytes, plan_value_charge_unbounded, nullptr, out, error);
}

// value.rs:656-658
uint64_t value_mix(uint64_t h, uint64_t x) {
    uint64_t rotated = (h << 5) | (h >> 59);
    return (rotated ^ x) * 0x517cc1b727220a95u;
}

// value.rs:681-704
struct slice value_strings_get(struct value_strings *self, struct slice s, size_t remaining) {
    if (s.length > VALUE_STRINGS_SHORT)
        return s;
    if (!self->slots.count) {
        self->seen++;
        if (self->seen < VALUE_STRINGS_AFTER || remaining < 16)
            return s;
        size_t cap = table_slots(remaining / 16, VALUE_STRINGS_SLOTS);
        self->slots.at = allocate(cap * sizeof *self->slots.at);
        self->slots.count = self->slots.room = (uint32_t)cap;
    }
    // FxHash over the bytes; the high bits pick the slot.
    size_t mask = self->slots.count - 1;
    struct slice_option *slot = &self->slots.at[(size_t)(value_text_hash(s) >> 52) & mask];
    if (slot->some && slice_equal(slot->value, s))
        return slot->value;
    *slot = (struct slice_option){true, s};
    return s;
}

// value.rs:708-725
static uint64_t value_text_hash(struct slice s) {
    const uint8_t *bytes = (const uint8_t *)s.at;
    uint64_t h = value_mix(0, s.length);
    size_t i = 0;
    for (; i + 8 <= s.length; i += 8)
        h = value_mix(h, value_load_8(bytes + i));
    if (i < s.length) {
        uint64_t tail = 0;
        for (size_t shift = 0; i + shift < s.length; shift++)
            tail |= (uint64_t)bytes[i + shift] << (shift * 8);
        h = value_mix(h, tail);
    }
    return h;
}

// value.rs:753-758
bool objects_sharing(struct objects *self) {
    if (self->seen < OBJECTS_AFTER)
        self->seen++;
    return self->seen >= OBJECTS_AFTER;
}

// An empty list or record without touching the stack or hash table.
static struct plan_value_list objects_get_empty(struct objects *self, bool record) {
    if (!objects_sharing(self))
        return (struct plan_value_list){};
    struct plan_value_list_option *slot = record ? &self->empty_record : &self->empty_list;
    if (!slot->some)
        *slot = (struct plan_value_list_option){true, {}};
    return slot->value;
}

// value.rs:775-819
struct plan_value_list objects_get(struct objects *self, bool record, struct plan_value_list *stack,
                                   size_t start, bool unique, size_t remaining) {
    struct plan_value_list items = SUBLIST(*stack, start, stack->count);
    if (unique || items.count > OBJECTS_LONGEST)
        return take_from_stack(stack, start);
    if (!self->slots.count) {
        if (!objects_sharing(self) || remaining < 16)
            return take_from_stack(stack, start);
        size_t cap = table_slots(remaining / 16, OBJECTS_SLOTS);
        self->slots.at = allocate(cap * sizeof *self->slots.at);
        self->slots.count = self->slots.room = (uint32_t)cap;
    }
    // The kind and the length are in the hash, so a stored object with the same hash is compared
    // field by field, and only then.
    uint64_t h = value_mix(record, items.count);
    for (uint32_t i = 0; i < items.count; i++)
        h = value_mix(h, value_shallow_hash(&items.at[i]));
    size_t mask = self->slots.count - 1;
    struct u64_plan_value_list_pair_option *slot = &self->slots.at[(size_t)(h >> 51) & mask];
    if (slot->some && slot->value.first == h && slot->value.second.count == items.count) {
        bool same = true;
        for (uint32_t i = 0; same && i < items.count; i++)
            same = value_shallow_eq(&slot->value.second.at[i], &items.at[i]);
        if (same) {
            stack->count = (uint32_t)start;
            return slot->value.second;
        }
    }
    struct plan_value_list shared = take_from_stack(stack, start);
    *slot = (struct u64_plan_value_list_pair_option){true, {h, shared}};
    return shared;
}

// value.rs:834-857
struct plan_value *options_get(struct options *self, struct plan_value inner, bool unique, size_t remaining) {
    if (unique)
        return BOX(inner);
    if (!self->slots.count) {
        self->seen++;
        if (self->seen < OPTIONS_AFTER || remaining < 16)
            return BOX(inner);
        size_t cap = table_slots(remaining / 8, OPTIONS_SLOTS);
        self->slots.at = allocate(cap * sizeof *self->slots.at);
        self->slots.count = self->slots.room = (uint32_t)cap;
    }
    uint64_t h = value_mix(0, value_shallow_hash(&inner));
    size_t mask = self->slots.count - 1;
    struct plan_value **slot = &self->slots.at[(size_t)(h >> 52) & mask];
    if (*slot && value_shallow_eq(*slot, &inner))
        return *slot;
    *slot = BOX(inner);
    return *slot;
}

// The hash of inline text as `InlineStr::hash` takes it: the length, then the zero-padded bytes as two words.
static uint64_t value_inline_hash(struct slice s) {
    uint8_t bytes[VALUE_INLINE_CAP] = {};
    for (uint32_t i = 0; i < s.length; i++)
        bytes[i] = (uint8_t)s.at[i];
    return value_mix(value_mix(s.length, value_load_8(bytes)), value_load_8(bytes + VALUE_INLINE_CAP - 8));
}

// A field's part of an object's key (see `Objects`).
static uint64_t value_shallow_hash(const struct plan_value *v) {
    switch (v->kind) {
    case PLAN_VALUE_NUMBER: {
        uint64_t bits;
        memcpy(&bits, &v->number, sizeof bits);
        return value_mix(1, bits);
    }
    case PLAN_VALUE_BOOL:
        return 2 + v->bool_;
    case PLAN_VALUE_STR:
        // Short text is compared by its bytes, longer text by its allocation.
        if (v->str.length <= VALUE_INLINE_CAP)
            return value_mix(3, value_inline_hash(v->str) | 1);
        return value_mix(3, (uint64_t)(uintptr_t)v->str.at);
    case PLAN_VALUE_UNIT:
        return 4;
    case PLAN_VALUE_OPTION:
        if (!v->option)
            return 5;
        return value_mix(6, (uint64_t)(uintptr_t)v->option);
    case PLAN_VALUE_LIST:
        return value_mix(7, (uint64_t)(uintptr_t)v->list.at);
    case PLAN_VALUE_RECORD:
        return value_mix(8, (uint64_t)(uintptr_t)v->record.at);
    }
    UNREACHABLE("value kind");
}

// Whether two fields are the same part of a key: what `shallow_hash` reads, compared the way it
// reads it.
static bool value_shallow_eq(const struct plan_value *a, const struct plan_value *b) {
    switch (a->kind) {
    case PLAN_VALUE_NUMBER: {
        if (b->kind != PLAN_VALUE_NUMBER)
            return false;
        uint64_t x, y;
        memcpy(&x, &a->number, sizeof x);
        memcpy(&y, &b->number, sizeof y);
        return x == y;
    }
    case PLAN_VALUE_BOOL:
        return b->kind == PLAN_VALUE_BOOL && a->bool_ == b->bool_;
    case PLAN_VALUE_STR:
        return plan_value_same_str(a, b);
    case PLAN_VALUE_UNIT:
        return b->kind == PLAN_VALUE_UNIT;
    case PLAN_VALUE_OPTION:
        return b->kind == PLAN_VALUE_OPTION && (a->option ? a->option == b->option : !b->option);
    case PLAN_VALUE_LIST:
        return b->kind == PLAN_VALUE_LIST && a->list.at == b->list.at && a->list.count == b->list.count;
    case PLAN_VALUE_RECORD:
        return b->kind == PLAN_VALUE_RECORD && a->record.at == b->record.at
               && a->record.count == b->record.count;
    }
    UNREACHABLE("value kind");
}

// value.rs:899-904
struct size_option plan_field_index(const struct plan *self, uint32_t ty, struct slice name) {
    struct u32_list fields = fields_range_iter(plan_type(self, ty)->fields);
    size_t position = 0;
    EACH (f, fields) {
        if (slice_equal(plan_str(self, plan_field(self, *f)->name), name))
            return (struct size_option){true, position};
        position++;
    }
    return (struct size_option){};
}

// value.rs:1166-1175
void value_push_json_number(double n, struct builder *out) {
    if (!isfinite(n))
        put(out, TEXT("null"));
    else if (n > -1e15 && n < 1e15 && (double)(int64_t)n == n)
        put_format(out, "{}", (int64_t)n);
    else
        shortest_push_to((struct shortest){n}, out);
}

// value.rs:1178-1184
struct u16_option value_json_hex4(struct scalar_list chars) {
    if (chars.count < 4)
        return (struct u16_option){};
    uint16_t unit = 0;
    for (uint32_t i = 0; i < 4; i++) {
        int digit = hex_digit(chars.at[i]);
        if (digit < 0)
            return (struct u16_option){};
        unit = (uint16_t)((unit << 4) | digit);
    }
    return (struct u16_option){true, unit};
}

// value.rs:1187-1197
struct scalar_option value_json_unicode_escape(struct scalar_list chars) {
    struct u16_option first = value_json_hex4(chars);
    if (!first.some)
        return (struct scalar_option){};
    if (first.value >= 0xDC00 && first.value <= 0xDFFF)
        return (struct scalar_option){};
    if (first.value < 0xD800 || first.value > 0xDBFF)
        return (struct scalar_option){true, first.value};
    if (chars.count < 6 || chars.at[4] != '\\' || chars.at[5] != 'u')
        return (struct scalar_option){};
    struct u16_option low = value_json_hex4(SUBLIST(chars, 6, chars.count));
    if (!low.some || low.value < 0xDC00 || low.value > 0xDFFF)
        return (struct scalar_option){};
    return (struct scalar_option){true,
                                  0x10000 + (((uint32_t)first.value - 0xD800) << 10) + (low.value - 0xDC00)};
}

// value.rs:1202-1230
// Scan from `at` to the first quote, backslash or control byte, or the end of the input. The JSON
// reader and writer can skip whole UTF-8 sequences without decoding them.
size_t value_scan_plain_json_bytes(struct u8_list bytes, size_t at) {
    const uint64_t LO = 0x0101010101010101u;
    const uint64_t HI = 0x8080808080808080u;
    const uint64_t QUOTE = LO * '"';
    const uint64_t SLASH = LO * '\\';
    const uint64_t CTRL = LO * 0x20;
    size_t len = bytes.count;
    while (len > at && len - at >= 8) {
        uint64_t w = value_load_8(bytes.at + at);
        uint64_t ctrl = (w - CTRL) & ~w & HI;
        uint64_t q = w ^ QUOTE;
        uint64_t has_quote = (q - LO) & ~q & HI;
        uint64_t s = w ^ SLASH;
        uint64_t has_slash = (s - LO) & ~s & HI;
        uint64_t mask = ctrl | has_quote | has_slash;
        if (mask)
            return at + (size_t)(__builtin_ctzll(mask) >> 3);
        at += 8;
    }
    while (at < len) {
        uint8_t b = bytes.at[at];
        if (b < 0x20 || b == '"' || b == '\\')
            break;
        at++;
    }
    return at;
}

// value.rs:1233-1258
void value_quote_json(struct slice s, struct builder *out) {
    struct u8_list bytes = {(uint8_t *)s.at, s.length, 0};
    put_byte(out, '"');
    size_t start = 0;
    size_t cursor = value_scan_plain_json_bytes(bytes, 0);
    while (cursor < s.length) {
        put(out, slice_range(s, (uint32_t)start, (uint32_t)cursor));
        uint8_t byte = bytes.at[cursor];
        switch (byte) {
        case '"':
            put(out, TEXT("\\\""));
            break;
        case '\\':
            put(out, TEXT("\\\\"));
            break;
        case '\n':
            put(out, TEXT("\\n"));
            break;
        case '\r':
            put(out, TEXT("\\r"));
            break;
        case '\t':
            put(out, TEXT("\\t"));
            break;
        default:
            put_format(out, "\\u{:04x}", byte);
            break;
        }
        start = cursor + 1;
        cursor = value_scan_plain_json_bytes(bytes, start);
    }
    put(out, slice_from(s, (uint32_t)start));
    put_byte(out, '"');
}

// value.rs:1261-1280
void value_untyped_json(const struct plan_value *v, struct builder *out) {
    switch (v->kind) {
    case PLAN_VALUE_NUMBER:
        value_push_json_number(v->number, out);
        return;
    case PLAN_VALUE_BOOL:
        put(out, v->bool_ ? TEXT("true") : TEXT("false"));
        return;
    case PLAN_VALUE_STR:
        value_quote_json(v->str, out);
        return;
    case PLAN_VALUE_UNIT:
        put(out, TEXT("null"));
        return;
    case PLAN_VALUE_OPTION:
        if (v->option)
            value_untyped_json(v->option, out);
        else
            put(out, TEXT("null"));
        return;
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        const struct plan_value_list *items = v->kind == PLAN_VALUE_LIST ? &v->list : &v->record;
        put_byte(out, '[');
        for (uint32_t i = 0; i < items->count; i++) {
            if (i > 0)
                put_byte(out, ',');
            value_untyped_json(&items->at[i], out);
        }
        put_byte(out, ']');
        return;
    }
    }
    UNREACHABLE("value kind");
}
