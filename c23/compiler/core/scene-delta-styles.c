// engine/core/src/scene_delta_styles.rs
#include "core.h"

enum : size_t { U32_ROW_BYTES = 6 };
enum : size_t { ARRAY_ROW_BYTES = 10 };

static struct map_part_u32 *core_styles_retained_part_mut_map_part_u32_1(struct core_styles_retained *self);
static struct map_part_u32_x2 *core_styles_retained_part_mut_map_part_u32_x2_3(
    struct core_styles_retained *self);

static void styles_put_le(struct u8_list *bytes, uint64_t value, uint32_t width) {
    for (uint32_t i = 0; i < width; i++)
        PUSH(bytes, (uint8_t)(value >> (8 * i)));
}

// The first part whose bit is `bit`, by binary search over parts sorted by bit.
static struct size_size_result styles_parts_find(struct styles_part_mut_list parts, uint8_t bit) {
    size_t low = 0, high = parts.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        struct styles_part *part = parts.at[mid];
        if (part->bit(part->self) < bit)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < parts.count && parts.at[low]->bit(parts.at[low]->self) == bit)
        return (struct size_size_result){.ok = true, .value = low};
    return (struct size_size_result){.ok = false, .error = low};
}

static struct size_size_result styles_u32_rows_find(struct u16_u32_pair_list rows, uint16_t key) {
    size_t low = 0, high = rows.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (rows.at[mid].first < key)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < rows.count && rows.at[low].first == key)
        return (struct size_size_result){.ok = true, .value = low};
    return (struct size_size_result){.ok = false, .error = low};
}

static struct size_size_result styles_x2_rows_find(struct u16_u32_x2_pair_list rows, uint16_t key) {
    size_t low = 0, high = rows.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (rows.at[mid].first < key)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < rows.count && rows.at[low].first == key)
        return (struct size_size_result){.ok = true, .value = low};
    return (struct size_size_result){.ok = false, .error = low};
}

static bool styles_x2_same(struct u32_x2 a, struct u32_x2 b) {
    return a.at[0] == b.at[0] && a.at[1] == b.at[1];
}

static bool styles_x2_pair_same(const struct u16_u32_x2_pair *a, const struct u16_u32_x2_pair *b) {
    return a->first == b->first && styles_x2_same(a->second, b->second);
}

static bool styles_own_same(const struct properties_fields *a, const struct properties_fields *b) {
    if (!a || !b)
        return a == b;
    return properties_fields_equal(a, b);
}

static uint64_t styles_x2_digest(struct u32_x2 value, uint16_t key, uint64_t hash) {
    return styles_mix_u64(styles_mix_u64(hash, key), ((uint64_t)value.at[0] << 32) | value.at[1]);
}

static void styles_x2_encode(struct u32_x2 value, struct u8_list *bytes) {
    styles_put_le(bytes, value.at[0], 4);
    styles_put_le(bytes, value.at[1], 4);
}

// Part vtable entries for the two map parts: each takes the erased pointer of its part.
static uint8_t map_part_u32_bit_any(void *self) {
    return map_part_u32_bit(self);
}

static bool map_part_u32_same_any(void *self, struct styles_part *other) {
    return map_part_u32_same(self, other);
}

static uint64_t map_part_u32_digest_any(void *self) {
    return map_part_u32_digest(self);
}

static size_t map_part_u32_bytes_any(void *self) {
    return map_part_u32_bytes(self);
}

static void map_part_u32_encode_any(void *self, struct u8_list *bytes) {
    map_part_u32_encode(self, bytes);
}

static uint8_t map_part_u32_x2_bit_any(void *self) {
    return map_part_u32_x2_bit(self);
}

static bool map_part_u32_x2_same_any(void *self, struct styles_part *other) {
    return map_part_u32_x2_same(self, other);
}

static uint64_t map_part_u32_x2_digest_any(void *self) {
    return map_part_u32_x2_digest(self);
}

static size_t map_part_u32_x2_bytes_any(void *self) {
    return map_part_u32_x2_bytes(self);
}

static void map_part_u32_x2_encode_any(void *self, struct u8_list *bytes) {
    map_part_u32_x2_encode(self, bytes);
}

// A new `Rc<dyn Part>` holding a map of u32 values.
static struct styles_part *styles_u32_part(struct u16_u32_pair_list rows) {
    struct map_part_u32 *part = BOX((struct map_part_u32){rows});
    return BOX((struct styles_part){
        .self = part,
        .bit = map_part_u32_bit_any,
        .same = map_part_u32_same_any,
        .digest = map_part_u32_digest_any,
        .bytes = map_part_u32_bytes_any,
        .encode = map_part_u32_encode_any,
    });
}

// A new `Rc<dyn Part>` holding a map of pairs of u32 values.
static struct styles_part *styles_x2_part(struct u16_u32_x2_pair_list rows) {
    struct map_part_u32_x2 *part = BOX((struct map_part_u32_x2){rows});
    return BOX((struct styles_part){
        .self = part,
        .bit = map_part_u32_x2_bit_any,
        .same = map_part_u32_x2_same_any,
        .digest = map_part_u32_x2_digest_any,
        .bytes = map_part_u32_x2_bytes_any,
        .encode = map_part_u32_x2_encode_any,
    });
}

// scene_delta_styles.rs:10-13
uint64_t styles_mix_u64(uint64_t hash, uint64_t value) {
    uint64_t h = ((hash << 13) | (hash >> 51)) ^ value;
    h *= 0x9e3779b97f4a7c15ull;
    return h ^ (h >> 31);
}

// scene_delta_styles.rs:16-22
uint64_t styles_mix_bytes(uint64_t hash, struct u8_list bytes) {
    uint64_t h = styles_mix_u64(hash, bytes.count);
    EACH (b, bytes)
        h = styles_mix_u64(h, *b);
    return h;
}

// scene_delta_styles.rs:50-52
struct core_styles_retained core_styles_retained_default(void) {
    return (struct core_styles_retained){.kind = CORE_STYLES_RETAINED_PLAIN};
}

// scene_delta_styles.rs:57-62
const struct properties_fields *core_styles_retained_own(const struct core_styles_retained *self) {
    if (self->kind == CORE_STYLES_RETAINED_PLAIN)
        return &self->plain;
    return self->extended.own;
}

// scene_delta_styles.rs:64-69
struct properties_fields *core_styles_retained_own_mut(struct core_styles_retained *self) {
    if (self->kind == CORE_STYLES_RETAINED_PLAIN)
        return &self->plain;
    if (!self->extended.own)
        self->extended.own = NEW(struct properties_fields);
    return self->extended.own;
}

// scene_delta_styles.rs:71-73
bool core_styles_retained_is_empty(const struct core_styles_retained *self) {
    return self->kind == CORE_STYLES_RETAINED_PLAIN && properties_fields_is_empty(&self->plain);
}

// scene_delta_styles.rs:74-80
void core_styles_retained_compact(struct core_styles_retained *self) {
    if (self->kind == CORE_STYLES_RETAINED_EXTENDED && self->extended.own
        && properties_fields_is_empty(self->extended.own))
        self->extended.own = nullptr;
}

// scene_delta_styles.rs:81-87
uint64_t core_styles_retained_digest(const struct core_styles_retained *self) {
    const struct properties_fields *own = core_styles_retained_own(self);
    uint64_t h = own ? properties_fields_digest(own) : FNV_OFFSET;
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *part = parts.at[i];
        h = styles_mix_u64(styles_mix_u64(h, part->bit(part->self)), part->digest(part->self));
    }
    return h;
}

// scene_delta_styles.rs:89-94
struct styles_part_mut_list core_styles_retained_parts(const struct core_styles_retained *self) {
    if (self->kind == CORE_STYLES_RETAINED_PLAIN)
        return (struct styles_part_mut_list){};
    return self->extended.parts;
}

// scene_delta_styles.rs:96-101
struct styles_part_mut_list *core_styles_retained_parts_mut(struct core_styles_retained *self) {
    if (self->kind == CORE_STYLES_RETAINED_PLAIN)
        return NEW(struct styles_part_mut_list);
    return &self->extended.parts;
}

// scene_delta_styles.rs:102-106
const struct columns_carried *core_styles_retained_part_columns_carried(
    const struct core_styles_retained *self) {
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *part = parts.at[i];
        if (part->bit(part->self) == 2)
            return part->self;
    }
    return nullptr;
}

// scene_delta_styles.rs:102-106
const struct map_part_u32 *core_styles_retained_part_map_part_u32_1(const struct core_styles_retained *self) {
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *part = parts.at[i];
        if (part->bit(part->self) == 1)
            return part->self;
    }
    return nullptr;
}

// scene_delta_styles.rs:102-106
const struct map_part_u32_x2 *core_styles_retained_part_map_part_u32_x2_3(
    const struct core_styles_retained *self) {
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *part = parts.at[i];
        if (part->bit(part->self) == 3)
            return part->self;
    }
    return nullptr;
}

// scene_delta_styles.rs:107-112
static struct map_part_u32 *core_styles_retained_part_mut_map_part_u32_1(struct core_styles_retained *self) {
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *part = parts.at[i];
        if (!is_shared(part) && part->bit(part->self) == 1)
            return part->self;
    }
    return nullptr;
}

// scene_delta_styles.rs:107-112
static struct map_part_u32_x2 *core_styles_retained_part_mut_map_part_u32_x2_3(
    struct core_styles_retained *self) {
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *part = parts.at[i];
        if (!is_shared(part) && part->bit(part->self) == 3)
            return part->self;
    }
    return nullptr;
}

// scene_delta_styles.rs:113-139
bool core_styles_retained_replace(struct core_styles_retained *self, uint8_t bit, struct styles_part *value,
                                  struct core_fault *error) {
    if (self->kind == CORE_STYLES_RETAINED_PLAIN) {
        if (!value)
            return true;
        struct properties_fields *own = nullptr;
        if (!properties_fields_is_empty(&self->plain))
            own = BOX(self->plain);
        struct styles_part_mut_list parts = LIST_OF(struct styles_part_mut_list, value);
        self->kind = CORE_STYLES_RETAINED_EXTENDED;
        self->extended.own = own;
        self->extended.parts = parts;
        return true;
    }
    struct size_size_result at = styles_parts_find(self->extended.parts, bit);
    if (at.ok && value) {
        self->extended.parts.at[at.value] = value;
        return true;
    }
    if (at.ok && !value && self->extended.parts.count == 1) {
        struct properties_fields *own = self->extended.own;
        self->kind = CORE_STYLES_RETAINED_PLAIN;
        self->plain = own ? *own : (struct properties_fields){};
        return true;
    }
    if (!at.ok && !value)
        return true;
    struct styles_part_mut_list parts = {};
    if (!properties_edited_styles_part_mut(self->extended.parts, at, value, &parts, error))
        return false;
    self->extended.parts = parts;
    return true;
}

#if EXACT_MOVED_ROWS
// The pair of `field` before and after a change to nothing else.
// scene_delta_styles.rs:142-155
struct u32_x2_x2_option core_styles_retained_moved(const struct core_styles_retained *self,
                                                   const struct core_styles_retained *was, uint16_t field) {
    const struct map_part_u32_x2 *now_part = core_styles_retained_part_map_part_u32_x2_3(self);
    const struct map_part_u32_x2 *was_part = core_styles_retained_part_map_part_u32_x2_3(was);
    if (!now_part || !was_part)
        return (struct u32_x2_x2_option){};
    struct u16_u32_x2_pair_list now = now_part->value;
    struct u16_u32_x2_pair_list before = was_part->value;
    struct size_size_result found = styles_x2_rows_find(now, field);
    if (!found.ok)
        return (struct u32_x2_x2_option){};
    size_t at = found.value;
    if (now.count != before.count || before.at[at].first != field)
        return (struct u32_x2_x2_option){};
    for (size_t i = 0; i < now.count; i++) {
        if (i != at && !styles_x2_pair_same(&now.at[i], &before.at[i]))
            return (struct u32_x2_x2_option){};
    }
    if (!styles_own_same(core_styles_retained_own(self), core_styles_retained_own(was)))
        return (struct u32_x2_x2_option){};
    struct styles_part_mut_list parts = core_styles_retained_parts(self);
    struct styles_part_mut_list was_parts = core_styles_retained_parts(was);
    if (parts.count != was_parts.count)
        return (struct u32_x2_x2_option){};
    for (size_t i = 0; i < parts.count; i++) {
        struct styles_part *a = parts.at[i];
        struct styles_part *b = was_parts.at[i];
        if (a == b || (a->bit(a->self) == 3 && b->bit(b->self) == 3) || a->same(a->self, b))
            continue;
        return (struct u32_x2_x2_option){};
    }
    return (struct u32_x2_x2_option){true, {.at = {before.at[at].second, now.at[at].second}}};
}
#endif

// scene_delta_styles.rs:156-161
struct u32_option core_styles_retained_entry_u32_1(const struct core_styles_retained *self, uint16_t field) {
    const struct map_part_u32 *part = core_styles_retained_part_map_part_u32_1(self);
    if (!part)
        return (struct u32_option){};
    struct size_size_result found = styles_u32_rows_find(part->value, field);
    if (!found.ok)
        return (struct u32_option){};
    return (struct u32_option){true, part->value.at[found.value].second};
}

// scene_delta_styles.rs:156-161
struct u32_x2_option core_styles_retained_entry_u32_x2_3(const struct core_styles_retained *self,
                                                         uint16_t field) {
    const struct map_part_u32_x2 *part = core_styles_retained_part_map_part_u32_x2_3(self);
    if (!part)
        return (struct u32_x2_option){};
    struct size_size_result found = styles_x2_rows_find(part->value, field);
    if (!found.ok)
        return (struct u32_x2_option){};
    return (struct u32_x2_option){true, part->value.at[found.value].second};
}

// scene_delta_styles.rs:162-189
bool core_styles_retained_set_entry_u32_1(struct core_styles_retained *self, uint16_t field,
                                          struct u32_option value, struct core_fault *error) {
    const struct map_part_u32 *part = core_styles_retained_part_map_part_u32_1(self);
    struct u16_u32_pair_list old = part ? part->value : (struct u16_u32_pair_list){};
    struct size_size_result at = styles_u32_rows_find(old, field);
    if (at.ok && value.some && old.at[at.value].second == value.value)
        return true;
    if (!at.ok && !value.some)
        return true;
    if (at.ok && !value.some && old.count == 1)
        return core_styles_retained_replace(self, 1, nullptr, error);
    if (at.ok && value.some) {
        struct map_part_u32 *existing = core_styles_retained_part_mut_map_part_u32_1(self);
        if (existing) {
            existing->value.at[at.value].second = value.value;
            return true;
        }
    }
    struct u16_u32_pair_option pair = {};
    if (value.some)
        pair = (struct u16_u32_pair_option){true, {field, value.value}};
    struct u16_u32_pair_list boxed = {};
    if (!properties_edited_u16_u32_pair(old, at, pair, &boxed, error))
        return false;
    struct map_part_u32 *existing = core_styles_retained_part_mut_map_part_u32_1(self);
    if (existing) {
        existing->value = boxed;
        return true;
    }
    return core_styles_retained_replace(self, 1, styles_u32_part(boxed), error);
}

// scene_delta_styles.rs:162-189
bool core_styles_retained_set_entry_u32_x2_3(struct core_styles_retained *self, uint16_t field,
                                             struct u32_x2_option value, struct core_fault *error) {
    const struct map_part_u32_x2 *part = core_styles_retained_part_map_part_u32_x2_3(self);
    struct u16_u32_x2_pair_list old = part ? part->value : (struct u16_u32_x2_pair_list){};
    struct size_size_result at = styles_x2_rows_find(old, field);
    if (at.ok && value.some && styles_x2_same(old.at[at.value].second, value.value))
        return true;
    if (!at.ok && !value.some)
        return true;
    if (at.ok && !value.some && old.count == 1)
        return core_styles_retained_replace(self, 3, nullptr, error);
    if (at.ok && value.some) {
        struct map_part_u32_x2 *existing = core_styles_retained_part_mut_map_part_u32_x2_3(self);
        if (existing) {
            existing->value.at[at.value].second = value.value;
            return true;
        }
    }
    struct u16_u32_x2_pair_option pair = {};
    if (value.some)
        pair = (struct u16_u32_x2_pair_option){true, {field, value.value}};
    struct u16_u32_x2_pair_list boxed = {};
    if (!properties_edited_u16_u32_x2_pair(old, at, pair, &boxed, error))
        return false;
    struct map_part_u32_x2 *existing = core_styles_retained_part_mut_map_part_u32_x2_3(self);
    if (existing) {
        existing->value = boxed;
        return true;
    }
    return core_styles_retained_replace(self, 3, styles_x2_part(boxed), error);
}

// scene_delta_styles.rs:200-202
uint64_t u32_digest(uint32_t self, uint16_t key, uint64_t hash) {
    return styles_mix_u64(hash, ((uint64_t)key << 32) | self);
}

// scene_delta_styles.rs:203-205
void u32_encode(uint32_t self, struct u8_list *bytes) {
    styles_put_le(bytes, self, 4);
}

// scene_delta_styles.rs:226-228
uint8_t map_part_u32_x2_bit(const struct map_part_u32_x2 *self) {
    (void)self;
    return 3;
}

// scene_delta_styles.rs:226-228
uint8_t map_part_u32_bit(const struct map_part_u32 *self) {
    (void)self;
    return 1;
}

// scene_delta_styles.rs:229-231
bool map_part_u32_same(const struct map_part_u32 *self, struct styles_part *other) {
    return other->bit(other->self) == 1 && map_part_u32_equal(self, other->self);
}

// scene_delta_styles.rs:229-231
bool map_part_u32_x2_same(const struct map_part_u32_x2 *self, struct styles_part *other) {
    return other->bit(other->self) == 3 && map_part_u32_x2_equal(self, other->self);
}

// scene_delta_styles.rs:232-234
uint64_t map_part_u32_digest(const struct map_part_u32 *self) {
    uint64_t h = FNV_OFFSET;
    for (uint32_t i = 0; i < self->value.count; i++)
        h = u32_digest(self->value.at[i].second, self->value.at[i].first, h);
    return h;
}

// scene_delta_styles.rs:232-234
uint64_t map_part_u32_x2_digest(const struct map_part_u32_x2 *self) {
    uint64_t h = FNV_OFFSET;
    for (uint32_t i = 0; i < self->value.count; i++)
        h = styles_x2_digest(self->value.at[i].second, self->value.at[i].first, h);
    return h;
}

// scene_delta_styles.rs:235-237
size_t map_part_u32_bytes(const struct map_part_u32 *self) {
    return 4 + U32_ROW_BYTES * self->value.count;
}

// scene_delta_styles.rs:235-237
size_t map_part_u32_x2_bytes(const struct map_part_u32_x2 *self) {
    return 4 + ARRAY_ROW_BYTES * self->value.count;
}

// scene_delta_styles.rs:238-244
void map_part_u32_encode(const struct map_part_u32 *self, struct u8_list *bytes) {
    styles_put_le(bytes, self->value.count, 4);
    for (uint32_t i = 0; i < self->value.count; i++) {
        styles_put_le(bytes, self->value.at[i].first, 2);
        u32_encode(self->value.at[i].second, bytes);
    }
}

// scene_delta_styles.rs:238-244
void map_part_u32_x2_encode(const struct map_part_u32_x2 *self, struct u8_list *bytes) {
    styles_put_le(bytes, self->value.count, 4);
    for (uint32_t i = 0; i < self->value.count; i++) {
        styles_put_le(bytes, self->value.at[i].first, 2);
        styles_x2_encode(self->value.at[i].second, bytes);
    }
}
