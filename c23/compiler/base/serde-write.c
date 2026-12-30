// Writes values as the tables of their types say: to content first, and from it to JSON text or a JSON value.
#include "json-reader.h"
#include "serde.h"
#include <string.h>

// ---- Content --------------------------------------------------------------------------------------------

struct serde_content serde_content_of(const struct json *x) {
    struct serde_content out = {.kind = x->kind};
    switch (x->kind) {
    case JSON_NULL: break;
    case JSON_BOOL: out.boolean = x->boolean; break;
    case JSON_UNSIGNED: out.whole = x->whole; break;
    case JSON_SIGNED: out.negative = x->negative; break;
    case JSON_DOUBLE: out.number = x->number; break;
    case JSON_STRING: out.string = x->string; break;
    case JSON_ARRAY:
        EACH (item, x->array)
            PUSH(&out.array, serde_content_of(item));
        break;
    case JSON_OBJECT:
        EACH (member, x->object)
            PUSH(&out.object, ((struct serde_member){.name = member->key, .value = serde_content_of(&member->value)}));
        break;
    }
    return out;
}

// Without `error`, no raw text is expected.
static bool json_of(const struct serde_content *x, struct json *out, struct slice *error) {
    *out = (struct json){.kind = x->kind};
    switch (x->kind) {
    case JSON_NULL: break;
    case JSON_BOOL: out->boolean = x->boolean; break;
    case JSON_UNSIGNED: out->whole = x->whole; break;
    case JSON_SIGNED: out->negative = x->negative; break;
    case JSON_DOUBLE: out->number = x->number; break;
    case JSON_STRING:
        if (x->wide) {
            *error = TEXT("number out of range");
            return false;
        }
        if (x->raw) return json_parse(x->string, out, error);
        out->string = x->string;
        break;
    case JSON_ARRAY:
        EACH (item, x->array) {
            struct json value;
            TRY(json_of(item, &value, error));
            PUSH(&out->array, value);
        }
        break;
    case JSON_OBJECT:
        EACH (member, x->object) {
            struct json value;
            TRY(json_of(&member->value, &value, error));
            slice_json_map_put(&out->object, member->name, value);
        }
        break;
    }
    return true;
}
struct json serde_json_of(const struct serde_content *x) {
    struct json out;
    json_of(x, &out, nullptr);
    return out;
}

// ---- Values ---------------------------------------------------------------------------------------------------

static struct serde_content whole_content(const struct serde_type *t, const void *value) {
    unsigned __int128 n = 0;
    memcpy(&n, value, t->size);
    if (n <= UINT64_MAX && t->kind != SERDE_SIGNED) return (struct serde_content){.kind = JSON_UNSIGNED, .whole = (uint64_t)n};
    __int128 whole = (__int128)(n << (128 - 8 * t->size)) >> (128 - 8 * t->size);
    bool negative = t->kind == SERDE_SIGNED && whole < 0;
    if (negative && whole >= INT64_MIN) return (struct serde_content){.kind = JSON_SIGNED, .negative = (int64_t)whole};
    if (!negative && n <= UINT64_MAX) return (struct serde_content){.kind = JSON_UNSIGNED, .whole = (uint64_t)n};
    // More than 64 bits.
    if (negative) n = -(unsigned __int128)whole;
    char digits[40];
    uint32_t start = sizeof digits;
    for (; n; n /= 10)
        digits[--start] = (char)('0' + n % 10);
    if (negative) digits[--start] = '-';
    return (struct serde_content){.kind = JSON_STRING, .raw = true, .wide = true, .string = slice_copy((struct slice){digits + start, (uint32_t)sizeof digits - start})};
}

static struct serde_content float_content(const struct serde_type *t, const void *value) {
    bool single = t->size == sizeof(float);
    double n = single ? *(const float *)value : *(const double *)value;
    if (!isfinite(n)) return (struct serde_content){};
    return (struct serde_content){.kind = JSON_DOUBLE, .single = single, .number = n};
}

// The name of a member from the value of a map's key.
static bool key_text(const struct serde_content *x, struct slice *out, struct slice *error) {
    struct builder b = {};
    switch (x->kind) {
    case JSON_STRING: *out = x->string; return true;
    case JSON_BOOL: *out = x->boolean ? TEXT("true") : TEXT("false"); return true;
    case JSON_UNSIGNED: put_unsigned(&b, x->whole); break;
    case JSON_SIGNED: put_integer(&b, x->negative); break;
    case JSON_DOUBLE: json_put_number(&b, x->number, !x->single); break;
    default: *error = TEXT("key must be a string"); return false;
    }
    *out = built(&b);
    return true;
}

static bool write_field(struct serde_content *out, const struct serde_field *f, const void *value, struct slice *error) {
    const char *at = (const char *)value + f->at;
    *out = (struct serde_content){};
    return f->write ? f->write(at, out, error) : serde_write(out, f->type, at, error);
}

// The members of a flattened field join those of the struct around it.
static bool write_flat(struct serde_member_list *members, const struct serde_field *f, const void *value, struct slice *error) {
    struct serde_content x;
    TRY(write_field(&x, f, value, error));
    static const char *const WHAT[] = {[JSON_BOOL] = "a boolean", [JSON_UNSIGNED] = "an integer", [JSON_SIGNED] = "an integer", [JSON_DOUBLE] = "a float", [JSON_STRING] = "a string", [JSON_ARRAY] = "a sequence"};
    switch (x.kind) {
    case JSON_NULL: return true;
    case JSON_OBJECT: EXTEND(members, x.object); return true;
    case JSON_STRING: {
        const struct serde_type *t = f->type;
        while (t->kind == SERDE_BOX || t->kind == SERDE_NULLABLE || t->kind == SERDE_OPTION)
            t = t->of;
        if (t->kind == SERDE_ENUM) { // a variant that is only a name
            PUSH(members, (struct serde_member){.name = x.string});
            return true;
        }
        break;
    }
    default: break;
    }
    *error = format("can only flatten structs and maps (got {})", WHAT[x.kind]);
    return false;
}

static bool write_members(struct serde_member_list *members, const struct serde_field *fields, uint32_t count, const void *value, struct slice *error) {
    for (uint32_t i = 0; i < count; i++) {
        const struct serde_field *f = &fields[i];
        if (f->no_write || (f->skip && f->skip((const char *)value + f->at))) continue;
        if (f->flat) {
            TRY(write_flat(members, f, value, error));
            continue;
        }
        struct serde_member member = {.name = slice_of(f->name)};
        TRY(write_field(&member.value, f, value, error));
        PUSH(members, member);
    }
    return true;
}

static bool write_items(struct serde_content_list *items, const struct serde_field *fields, uint32_t count, const void *value, struct slice *error) {
    for (uint32_t i = 0; i < count; i++) {
        const struct serde_field *f = &fields[i];
        if (f->no_write || (f->skip && f->skip((const char *)value + f->at))) continue;
        struct serde_content item;
        TRY(write_field(&item, f, value, error));
        PUSH(items, item);
    }
    return true;
}

static bool write_struct(struct serde_content *out, const struct serde_type *t, const void *value, struct slice *error) {
    if (t->transparent || t->shape == SERDE_NEWTYPE) {
        for (uint32_t i = 0; i < t->count; i++)
            if (!t->fields[i].no_write) return write_field(out, &t->fields[i], value, error);
        return true;
    }
    if (t->shape == SERDE_EMPTY) return true;
    out->kind = t->shape == SERDE_NAMED ? JSON_OBJECT : JSON_ARRAY;
    return t->shape == SERDE_NAMED ? write_members(&out->object, t->fields, t->count, value, error)
                                   : write_items(&out->array, t->fields, t->count, value, error);
}

// What a variant holds, without its name.
static bool write_variant(struct serde_content *out, const struct serde_variant *v, const void *value, struct slice *error) {
    *out = (struct serde_content){};
    switch (v->shape) {
    case SERDE_EMPTY: return true;
    case SERDE_NEWTYPE: return v->fields[0].no_write || write_field(out, &v->fields[0], value, error);
    case SERDE_IN_ORDER: out->kind = JSON_ARRAY; return write_items(&out->array, v->fields, v->count, value, error);
    case SERDE_NAMED: out->kind = JSON_OBJECT; return write_members(&out->object, v->fields, v->count, value, error);
    }
    return false;
}

static bool write_enum(struct serde_content *out, const struct serde_type *t, const void *value, struct slice *error) {
    uint32_t kind = 0;
    memcpy(&kind, value, t->kind_size);
    const struct serde_variant *v = t->variants;
    while (v < t->variants + t->count && v->kind != kind)
        v++;
    if (v == t->variants + t->count || v->no_write) {
        *error = format("the enum variant {}::{} cannot be serialized", t->name, v == t->variants + t->count ? "?" : v->rust);
        return false;
    }
    bool alone = v->shape == SERDE_EMPTY || (v->shape == SERDE_NEWTYPE && v->fields[0].no_write);
    if (alone && t->tagging == SERDE_EXTERNAL) {
        *out = serde_string(slice_of(v->name));
        return true;
    }
    struct serde_content content;
    TRY(write_variant(&content, v, value, error));
    if (t->tagging == SERDE_UNTAGGED) {
        *out = content;
        return true;
    }
    out->kind = JSON_OBJECT;
    if (t->tagging == SERDE_EXTERNAL) {
        PUSH(&out->object, ((struct serde_member){.name = slice_of(v->name), .value = content}));
        return true;
    }
    PUSH(&out->object, ((struct serde_member){.name = slice_of(t->tag), .value = serde_string(slice_of(v->name))}));
    if (t->tagging == SERDE_ADJACENT) {
        if (!alone) PUSH(&out->object, ((struct serde_member){.name = slice_of(t->content), .value = content}));
        return true;
    }
    static const char *const WHAT[] = {[JSON_BOOL] = "a boolean", [JSON_UNSIGNED] = "an integer", [JSON_SIGNED] = "an integer", [JSON_DOUBLE] = "a float", [JSON_STRING] = "a string", [JSON_ARRAY] = "a sequence"};
    if (content.kind != JSON_NULL && content.kind != JSON_OBJECT) {
        *error = format("cannot serialize tagged newtype variant {}::{} containing {}", t->name, v->rust, WHAT[content.kind]);
        return false;
    }
    if (content.kind == JSON_OBJECT) EXTEND(&out->object, content.object);
    return true;
}

struct raw_list {
    const char *at;
    uint32_t count, room;
};

bool serde_write(struct serde_content *out, const struct serde_type *t, const void *value, struct slice *error) {
    *out = (struct serde_content){};
    const char *at = value;
    struct raw_list list = {};
    switch (t->kind) {
    case SERDE_UNIT:
    case SERDE_IGNORED: return true;
    case SERDE_BOOL: *out = (struct serde_content){.kind = JSON_BOOL, .boolean = *(const bool *)value}; return true;
    case SERDE_UNSIGNED:
    case SERDE_SIGNED:
    case SERDE_NONZERO: *out = whole_content(t, value); return true;
    case SERDE_FLOAT: *out = float_content(t, value); return true;
    case SERDE_CHARACTER: *out = serde_string(character_text(*(const uint32_t *)value)); return true;
    case SERDE_TEXT:
    case SERDE_BORROWED: *out = serde_string(*(const struct slice *)value); return true;
    case SERDE_PATH:
        *out = serde_string(*(const struct slice *)value);
        if (!out->string.length || valid_utf8(out->string.at, out->string.length)) return true;
        *error = TEXT("path contains invalid UTF-8 characters");
        return false;
    case SERDE_RAW: *out = (struct serde_content){.kind = JSON_STRING, .raw = true, .string = *(const struct slice *)value}; return true;
    case SERDE_JSON: *out = serde_content_of(value); return true;
    case SERDE_BOX:
    case SERDE_NULLABLE: memcpy(&at, value, sizeof at); return !at || serde_write(out, t->of, at, error);
    case SERDE_OPTION: return !*(const bool *)value || serde_write(out, t->of, at + t->at, error);
    case SERDE_LIST:
    case SERDE_SET:
    case SERDE_ARRAY:
        if (t->kind == SERDE_ARRAY)
            list = (struct raw_list){at, t->count, 0};
        else
            memcpy(&list, value, sizeof list);
        out->kind = JSON_ARRAY;
        for (uint32_t i = 0; i < list.count; i++) {
            struct serde_content item;
            TRY(serde_write(&item, t->of, list.at + (size_t)i * t->step, error));
            PUSH(&out->array, item);
        }
        return true;
    case SERDE_MAP:
        memcpy(&list, value, sizeof list);
        out->kind = JSON_OBJECT;
        for (uint32_t i = 0; i < list.count; i++) {
            const char *entry = list.at + (size_t)i * t->step;
            struct serde_member member = {};
            struct serde_content key;
            TRY(serde_write(&key, t->key, entry, error) && key_text(&key, &member.name, error));
            TRY(serde_write(&member.value, t->of, entry + t->at, error));
            PUSH(&out->object, member);
        }
        return true;
    case SERDE_TUPLE: out->kind = JSON_ARRAY; return write_items(&out->array, t->fields, t->count, value, error);
    case SERDE_STRUCT: return write_struct(out, t, value, error);
    case SERDE_ENUM: return write_enum(out, t, value, error);
    case SERDE_CUSTOM: return t->write(value, out, error);
    }
    return false;
}

// ---- Text ---------------------------------------------------------------------------------------------------------

static void put_break(struct builder *b, bool pretty, uint32_t depth) {
    if (!pretty) return;
    put_byte(b, '\n');
    put_bytes(b, ' ', 2 * depth);
}

static void put_content(struct builder *b, const struct serde_content *x, bool pretty, uint32_t depth) {
    switch (x->kind) {
    case JSON_NULL: put(b, TEXT("null")); return;
    case JSON_BOOL: put(b, x->boolean ? TEXT("true") : TEXT("false")); return;
    case JSON_UNSIGNED: put_unsigned(b, x->whole); return;
    case JSON_SIGNED: put_integer(b, x->negative); return;
    case JSON_DOUBLE: json_put_number(b, x->number, !x->single); return;
    case JSON_STRING:
        if (x->raw)
            put(b, x->string);
        else
            json_put_string(b, x->string);
        return;
    case JSON_ARRAY:
        put_byte(b, '[');
        EACH (item, x->array) {
            if (item != x->array.at) put_byte(b, ',');
            put_break(b, pretty, depth + 1);
            put_content(b, item, pretty, depth + 1);
        }
        if (x->array.count) put_break(b, pretty, depth);
        put_byte(b, ']');
        return;
    case JSON_OBJECT:
        put_byte(b, '{');
        EACH (member, x->object) {
            if (member != x->object.at) put_byte(b, ',');
            put_break(b, pretty, depth + 1);
            json_put_string(b, member->name);
            put(b, pretty ? TEXT(": ") : TEXT(":"));
            put_content(b, &member->value, pretty, depth + 1);
        }
        if (x->object.count) put_break(b, pretty, depth);
        put_byte(b, '}');
        return;
    }
}

static bool print_as(const struct serde_type *type, const void *value, bool pretty, struct slice *out, struct slice *error) {
    struct serde_content content;
    TRY(serde_write(&content, type, value, error));
    struct builder b = {};
    put_content(&b, &content, pretty, 0);
    *out = built(&b);
    return true;
}

bool serde_print(const struct serde_type *type, const void *value, struct slice *out, struct slice *error) {
    return print_as(type, value, false, out, error);
}

bool serde_print_pretty(const struct serde_type *type, const void *value, struct slice *out, struct slice *error) {
    return print_as(type, value, true, out, error);
}

bool serde_value(const struct serde_type *type, const void *value, struct json *out, struct slice *error) {
    struct serde_content content;
    TRY(serde_write(&content, type, value, error));
    return json_of(&content, out, error);
}

// ---- Types that every crate uses --------------------------------------------------------------------------------------

#define WHOLE(name_, kind_, type) {.kind = kind_, .size = sizeof(type), .name = name_}
const struct serde_type serde_unit = {.kind = SERDE_UNIT}, serde_bool = {.kind = SERDE_BOOL, .size = sizeof(bool), .name = "a boolean"},
    serde_u8 = WHOLE("u8", SERDE_UNSIGNED, uint8_t), serde_u16 = WHOLE("u16", SERDE_UNSIGNED, uint16_t),
    serde_u32 = WHOLE("u32", SERDE_UNSIGNED, uint32_t), serde_u64 = WHOLE("u64", SERDE_UNSIGNED, uint64_t),
    serde_u128 = WHOLE("u128", SERDE_UNSIGNED, unsigned __int128), serde_size = WHOLE("usize", SERDE_UNSIGNED, size_t),
    serde_i8 = WHOLE("i8", SERDE_SIGNED, int8_t), serde_i16 = WHOLE("i16", SERDE_SIGNED, int16_t),
    serde_i32 = WHOLE("i32", SERDE_SIGNED, int32_t), serde_i64 = WHOLE("i64", SERDE_SIGNED, int64_t),
    serde_i128 = WHOLE("i128", SERDE_SIGNED, __int128), serde_offset = WHOLE("isize", SERDE_SIGNED, ptrdiff_t),
    serde_f32 = WHOLE("f32", SERDE_FLOAT, float), serde_f64 = WHOLE("f64", SERDE_FLOAT, double),
    serde_character = WHOLE("a character", SERDE_CHARACTER, uint32_t), serde_text = WHOLE("a string", SERDE_TEXT, struct slice),
    serde_borrowed = WHOLE("a borrowed string", SERDE_BORROWED, struct slice), serde_path = WHOLE("path string", SERDE_PATH, struct slice),
    serde_raw = WHOLE("any valid JSON value", SERDE_RAW, struct slice), serde_json = WHOLE("any valid JSON value", SERDE_JSON, struct json),
    serde_ignored = {.kind = SERDE_IGNORED};

bool serde_is_none(const void *option) {
    return !*(const bool *)option;
}
bool serde_is_null(const void *pointer) {
    const void *at;
    memcpy(&at, pointer, sizeof at);
    return !at;
}
bool serde_is_empty(const void *value) {
    struct raw_list list;
    memcpy(&list, value, sizeof list);
    return !list.count;
}
bool serde_is_empty_text(const void *text) {
    return !((const struct slice *)text)->length;
}
bool serde_is_false(const void *truth) {
    return !*(const bool *)truth;
}
