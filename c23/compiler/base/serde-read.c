// Reads values as the tables of their types say: from JSON text, from a JSON value, and from what was set
// aside before a later member told its type.
#include "json-reader.h"
#include "serde.h"
#include <string.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "an integer is stored by its low bytes");

enum form : uint8_t {
    FROM_TEXT,    // the value that comes next
    FROM_NAME,    // the name of a member that comes next, in text
    FROM_TREE,    // a value that was read
    FROM_KEY,     // the name of a member of a JSON value
    FROM_REST,    // the members that no field of the struct around has taken
    FROM_NOTHING, // a member that is absent
};
struct serde_reader {
    enum form form;
    bool json; // the tree is a JSON value: its refusals have other words than those of what was set aside
    bool kept; // what was set aside may be read again
    struct slice *error;
    union {
        struct json_reader *text;
        const struct serde_content *tree;
        struct serde_member_list *rest;
        struct slice name; // of a member of a JSON value, or of an absent one
    };
};

static bool read_as(struct serde_reader *r, const struct serde_type *t, void *out);
static bool read_content(struct serde_reader *r, struct serde_content *out);

// ---- Refusals -----------------------------------------------------------------------------------------

static struct slice found(const struct serde_content *x) {
    switch (x->kind) {
    case JSON_NULL: return TEXT("null");
    case JSON_BOOL: return format("boolean `{}`", x->boolean);
    case JSON_UNSIGNED: return format("integer `{}`", x->whole);
    case JSON_SIGNED: return format("integer `{}`", x->negative);
    case JSON_DOUBLE: {
        struct builder b = {};
        json_put_number(&b, x->number, true);
        return format("floating point `{}`", b);
    }
    case JSON_STRING: return format("string {:?}", x->string);
    case JSON_ARRAY: return TEXT("sequence");
    case JSON_OBJECT: return TEXT("map");
    }
    return TEXT("");
}

// What a value of the type, or of its variant `v`, is called where something else was found.
static struct slice wanted(const struct serde_type *t, const struct serde_variant *v) {
    static const char *const VARIANTS[] = {[SERDE_NAMED] = "struct",
                                           [SERDE_IN_ORDER] = "tuple",
                                           [SERDE_NEWTYPE] = "newtype",
                                           [SERDE_EMPTY] = "unit"};
    static const char *const STRUCTS[] = {[SERDE_NAMED] = "struct",
                                          [SERDE_IN_ORDER] = "tuple struct",
                                          [SERDE_NEWTYPE] = "tuple struct",
                                          [SERDE_EMPTY] = "unit struct"};
    static const char *const ENUMS[] = {[SERDE_EXTERNAL] = "enum",
                                        [SERDE_INTERNAL] = "internally tagged enum",
                                        [SERDE_ADJACENT] = "adjacently tagged enum",
                                        [SERDE_UNTAGGED] = "untagged enum"};
    if (v) return format("{} variant {}::{}", VARIANTS[v->shape], t->name, v->rust);
    switch (t->kind) {
    case SERDE_UNIT: return TEXT("unit");
    case SERDE_NONZERO: return format("a nonzero {}", t->name);
    case SERDE_LIST:
    case SERDE_SET: return TEXT("a sequence");
    case SERDE_MAP: return TEXT("a map");
    case SERDE_ARRAY: return t->count ? format("an array of length {}", t->count) : TEXT("an empty array");
    case SERDE_TUPLE: return format("a tuple of size {}", t->count);
    case SERDE_STRUCT: return format("{} {}", STRUCTS[t->shape], t->name);
    case SERDE_ENUM: return format("{} {}", ENUMS[t->tagging], t->name);
    default: return slice_of(t->name);
    }
}

static bool refuse(const struct serde_reader *r, struct slice error) {
    *r->error = error;
    return false;
}

static bool refuse_type(const struct serde_reader *r, const struct serde_content *x, struct slice want) {
    return refuse(r, format("invalid type: {}, expected {}", found(x), want));
}

static bool refuse_missing(const struct serde_reader *r, struct slice name) {
    return refuse(r, format("missing field `{}`", name));
}

static bool refuse_repeated(const struct serde_reader *r, const char *name) {
    return refuse(r, format("duplicate field `{}`", name));
}

// A refusal may say where: " at line 3 column 9" at its end.
static bool has_place(struct slice error) {
    uint32_t start = slice_rfind(error, TEXT(" at line "));
    struct slice line, column;
    uint64_t number;
    return start != NONE && slice_split_once(slice_from(error, start + 9), TEXT(" column "), &line, &column)
           && line.length && is_digit(line.at[0]) && slice_u64(line, &number) && number && column.length
           && is_digit(column.at[0]) && slice_u64(column, &number);
}

// A refusal that does not say where is about the place that the text is at. These are always false.
static bool place_in(struct json_reader *text) {
    return !has_place(*text->error) && json_refuse_at(text, *text->error, text->at);
}
static bool place(struct serde_reader *r) {
    return r->form == FROM_TEXT && place_in(r->text);
}

// The names that a refusal lists: `a`, `a` or `b`, or one of `a`, `b`, `c`.
static struct slice one_of(struct slice_list names) {
    if (names.count == 2) return format("`{}` or `{}`", names.at[0], names.at[1]);
    struct builder b = {};
    if (names.count > 2) put(&b, TEXT("one of "));
    EACH (name, names)
        put_format(&b, name == names.at ? "`{}`" : ", `{}`", *name);
    return built(&b);
}

static void add_names(struct slice_list *list, const char *name, const char *const *names) {
    if (!names) PUSH(list, slice_of(name));
    for (; names && *names; names++)
        PUSH(list, slice_of(*names));
}

static bool refuse_unknown(const struct serde_reader *r, const char *what, struct slice name,
                           struct slice_list known) {
    if (!known.count) return refuse(r, format("unknown {} `{}`, there are no {}s", what, name, what));
    return refuse(r, format("unknown {} `{}`, expected {}", what, name, one_of(known)));
}

// ---- One value -------------------------------------------------------------------------------------------

// What comes next. In text, the items of an array and the members of an object are still to be read.
static bool take(struct serde_reader *r, struct serde_content *out) {
    switch (r->form) {
    case FROM_TEXT: {
        int c = json_skip(r->text);
        *out = (struct serde_content){.kind = c == '[' ? JSON_ARRAY : JSON_OBJECT};
        if (c == '[' || c == '{') return true;
        struct json x;
        TRY(json_read_value(r->text, &x));
        *out = serde_content_of(&x);
        out->plain = r->text->plain;
        return true;
    }
    case FROM_NAME:
        r->text->at++; // the quote
        *out = serde_string((struct slice){});
        TRY(json_read_string(r->text, &out->string));
        out->plain = r->text->plain;
        return true;
    case FROM_TREE: *out = *r->tree; return true;
    case FROM_KEY: *out = serde_string(r->name); return true;
    case FROM_REST: return refuse(r, TEXT("can only flatten structs and maps"));
    case FROM_NOTHING: return refuse_missing(r, r->name);
    }
    return false;
}

static bool visit_integer(struct serde_reader *r, const struct serde_type *t, const struct serde_content *x,
                          void *out) {
    if (x->kind != JSON_UNSIGNED && x->kind != JSON_SIGNED) return refuse_type(r, x, wanted(t, nullptr));
    __int128 n = x->kind == JSON_UNSIGNED ? (__int128)x->whole : x->negative;
    uint32_t bits = 8 * t->size;
    bool fits;
    if (t->kind == SERDE_SIGNED)
        fits = bits > 64 || (n >> (bits - 1)) == 0 || (n >> (bits - 1)) == -1;
    else
        fits = n >= (t->kind == SERDE_NONZERO) && (bits > 64 || n >> bits == 0);
    if (!fits) return refuse(r, format("invalid value: {}, expected {}", found(x), wanted(t, nullptr)));
    memcpy(out, &n, t->size);
    return true;
}

static bool visit_scalar(struct serde_reader *r, const struct serde_type *t, const struct serde_content *x,
                         void *out) {
    switch (t->kind) {
    case SERDE_STRUCT: // one without fields
    case SERDE_UNIT:
        if (x->kind == JSON_NULL
            || (r->form == FROM_TREE && !r->json && !r->kept && x->kind == JSON_OBJECT && !x->object.count))
            return true;
        break;
    case SERDE_BOOL:
        if (x->kind != JSON_BOOL) break;
        *(bool *)out = x->boolean;
        return true;
    case SERDE_UNSIGNED:
    case SERDE_SIGNED:
    case SERDE_NONZERO: return visit_integer(r, t, x, out);
    case SERDE_FLOAT:
        if (x->kind != JSON_UNSIGNED && x->kind != JSON_SIGNED && x->kind != JSON_DOUBLE) break;
        if (t->size == sizeof(float))
            *(float *)out = x->kind == JSON_UNSIGNED ? (float)x->whole
                            : x->kind == JSON_SIGNED ? (float)x->negative
                                                     : (float)x->number;
        else
            *(double *)out = x->kind == JSON_UNSIGNED ? (double)x->whole
                             : x->kind == JSON_SIGNED ? (double)x->negative
                                                      : x->number;
        return true;
    case SERDE_CHARACTER:
        if (x->kind != JSON_STRING) break;
        if (slice_characters(x->string) != 1)
            return refuse(r, format("invalid value: {}, expected {}", found(x), wanted(t, nullptr)));
        *(uint32_t *)out = slice_first(x->string);
        return true;
    case SERDE_BORROWED:
        if (!x->plain) break;
        [[fallthrough]];
    case SERDE_TEXT:
    case SERDE_PATH:
        if (x->kind != JSON_STRING) break;
        *(struct slice *)out = x->string;
        return true;
    default: break;
    }
    return refuse_type(r, x, wanted(t, nullptr));
}

// An integer of 128 bits comes from its digits, not from the number that JSON readers keep.
static bool read_wide(struct json_reader *text, const struct serde_type *t, void *out) {
    int c = json_skip(text);
    if (c < 0) return json_refuse_next(text, "EOF while parsing a value");
    bool negative = c == '-';
    if (negative && t->kind != SERDE_SIGNED) return json_refuse_next(text, "number out of range");
    text->at += negative;
    c = json_peek(text);
    text->at += c >= 0;
    if (c < '0' || c > '9') return json_refuse(text, "invalid number");
    unsigned __int128 n = (unsigned)c - '0';
    bool fits = true;
    int next = json_peek(text);
    if (c == '0' && next >= '0' && next <= '9') return json_refuse_next(text, "invalid number");
    for (; (c = json_peek(text)) >= '0' && c <= '9'; text->at++)
        fits =
            fits && !__builtin_mul_overflow(n, 10u, &n) && !__builtin_add_overflow(n, (unsigned)c - '0', &n);
    if (t->kind == SERDE_SIGNED) fits = fits && n <= ((unsigned __int128)1 << 127) - !negative;
    if (!fits) return json_refuse(text, "number out of range");
    if (negative) n = -n;
    memcpy(out, &n, sizeof n);
    return true;
}

static bool read_scalar(struct serde_reader *r, const struct serde_type *t, void *out);

// A number that is the name of a member, so it stands in quotes.
static bool read_number_name(struct serde_reader *r, const struct serde_type *t, void *out) {
    static const char KEY[] = "invalid value: expected key to be a number in quotes";
    bool in_text = r->form == FROM_NAME;
    struct json_reader own = {
        .text = in_text ? (struct slice){} : r->name, .depth = JSON_DEPTH, .error = r->error};
    struct json_reader *text = in_text ? r->text : &own;
    text->at += in_text;
    int c = json_peek(text);
    if (c != '-' && (c < '0' || c > '9')) return in_text ? json_refuse(text, KEY) : refuse(r, slice_of(KEY));
    struct serde_reader number = {.form = FROM_TEXT, .error = r->error, .text = text};
    TRY(read_scalar(&number, t, out));
    c = json_peek(text);
    if (!in_text) return c < 0 || refuse(r, slice_of(KEY));
    if (c != '"') return json_refuse_next(text, "expected `\"`");
    text->at++;
    return true;
}

static bool read_truth_name(struct serde_reader *r, const struct serde_type *t, void *out) {
    struct serde_content x = serde_string((struct slice){});
    if (r->form == FROM_KEY) {
        x.string = r->name;
        *(bool *)out = slice_is(r->name, "true");
        return *(bool *)out || slice_is(r->name, "false") || refuse_type(r, &x, wanted(t, nullptr));
    }
    struct json_reader *text = r->text;
    text->at++;
    int c = json_peek(text);
    if (c < 0) return json_refuse_next(text, "EOF while parsing a value");
    if (c == 't' || c == 'f') {
        text->at++;
        *(bool *)out = c == 't';
        return json_read_word(text, c == 't' ? "rue\"" : "alse\"");
    }
    TRY(json_read_string(text, &x.string));
    return refuse_type(r, &x, wanted(t, nullptr)) || place_in(text);
}

static bool read_scalar(struct serde_reader *r, const struct serde_type *t, void *out) {
    bool named = r->form == FROM_NAME || r->form == FROM_KEY;
    bool number = t->kind == SERDE_UNSIGNED || t->kind == SERDE_SIGNED || t->kind == SERDE_NONZERO
                  || t->kind == SERDE_FLOAT;
    if (named && number) return read_number_name(r, t, out);
    if (named && t->kind == SERDE_BOOL) return read_truth_name(r, t, out);
    if (number && t->size == 16 && r->form == FROM_TEXT) return read_wide(r->text, t, out);
    struct serde_content x;
    TRY(take(r, &x));
    return visit_scalar(r, t, &x, out) || place(r);
}

// ---- Arrays and objects -----------------------------------------------------------------------------------

// The items of an array or the members of an object, one after the other.
struct serde_access {
    struct serde_reader *from;
    struct serde_reader name;          // of the member
    struct serde_reader value;         // of the member, or the item
    const struct serde_content *group; // null in text
    const struct serde_type *only;     // of the rest: only what this type has a field for
    uint32_t taken;                    // of the group
    bool later;                        // one came before
    struct serde_content name_text;
};
typedef bool visit(struct serde_access *a, const struct serde_type *t, const struct serde_variant *v,
                   void *out);

static uint32_t find_field(const struct serde_field *fields, uint32_t count, struct slice name) {
    for (uint32_t i = 0; i < count; i++) {
        if (fields[i].no_read || fields[i].flat) continue;
        const char *const *names = fields[i].names;
        if (!names && slice_is(name, fields[i].name)) return i;
        for (; names && *names; names++)
            if (slice_is(name, *names)) return i;
    }
    return NONE;
}

static bool next_item(struct serde_access *a, bool *more) {
    if (a->group) {
        *more = a->taken < a->group->array.count;
        if (*more) a->value.tree = &a->group->array.at[a->taken++];
        return true;
    }
    struct json_reader *text = a->from->text;
    int c = json_skip(text);
    if (c < 0) return json_refuse_next(text, "EOF while parsing a list");
    *more = c != ']';
    if (*more && a->later) {
        if (c != ',') return json_refuse_next(text, "expected `,` or `]`");
        text->at++;
        c = json_skip(text);
        if (c == ']') return json_refuse_next(text, "trailing comma");
        if (c < 0) return json_refuse_next(text, "EOF while parsing a value");
    }
    a->later = true;
    return true;
}

static bool is_for(const struct serde_type *t, struct slice name) {
    if (t->kind == SERDE_ENUM) return slice_is(name, t->tag) || slice_is(name, t->content);
    return find_field(t->fields, t->count, name) != NONE;
}

// `a->name` reads the member's name. After `next_value`, `a->value` reads its value.
static bool next_member(struct serde_access *a, bool *more) {
    if (a->group) {
        bool rest = a->from->form == FROM_REST;
        *more = false;
        while (!*more && a->taken < a->group->object.count) {
            struct serde_member *m = &a->group->object.at[a->taken++];
            if (rest && (m->taken || (a->only && !is_for(a->only, m->name)))) continue;
            *more = true;
            if (rest && a->only) m->taken = true;
            a->value.tree = &m->value;
            a->name_text = serde_string(m->name);
            a->name_text.plain = m->plain;
            if (a->name.form == FROM_KEY)
                a->name.name = m->name;
            else
                a->name.tree = &a->name_text;
        }
        return true;
    }
    struct json_reader *text = a->from->text;
    int c = json_skip(text);
    if (c < 0) return json_refuse_next(text, "EOF while parsing an object");
    *more = c != '}';
    if (!*more) return true;
    if (a->later) {
        if (c != ',') return json_refuse_next(text, "expected `,` or `}`");
        text->at++;
        c = json_skip(text);
        if (c == '}') return json_refuse_next(text, "trailing comma");
        if (c < 0) return json_refuse_next(text, "EOF while parsing a value");
    }
    a->later = true;
    return c == '"' || json_refuse_next(text, "key must be a string");
}

static bool read_colon(struct json_reader *text) {
    int c = json_skip(text);
    if (c != ':') return json_refuse_next(text, c < 0 ? "EOF while parsing an object" : "expected `:`");
    text->at++;
    return true;
}

static bool next_value(struct serde_access *a) {
    return a->group || read_colon(a->from->text);
}

// Takes the bracket that closes a group. After a refusal, when `good` is false, the text only moves on.
static bool close_text(struct json_reader *text, char bracket, bool good) {
    int c = json_skip(text);
    bool list = bracket == ']';
    const char *what = "trailing characters";
    if (c == bracket) {
        text->at++;
        return good;
    }
    if (c < 0) {
        what = list ? "EOF while parsing a list" : "EOF while parsing an object";
    } else if (c == ',') {
        text->at += list;
        if (!list || json_skip(text) == ']') what = "trailing comma";
    }
    return good && json_refuse_next(text, what);
}

static bool close_tree(const struct serde_access *a) {
    bool list = a->group->kind == JSON_ARRAY;
    uint32_t count = list ? a->group->array.count : a->group->object.count, taken = a->taken;
    if (a->from->form == FROM_REST || taken == count) return true;
    if (a->from->json)
        return refuse(a->from, format("invalid length {}, expected fewer elements in {}", count,
                                      list ? "array" : "map"));
    return refuse(a->from, format("invalid length {}, expected {} element{} in {}", count, taken,
                                  taken == 1 ? "" : "s", list ? "sequence" : "map"));
}

// Gives an array to `items` or an object to `members`; one that is null is not what the type, or its variant `v`,
// is read from. `any` says that such a type is asked for only after the bracket is taken.
static bool read_group(struct serde_reader *r, const struct serde_type *t, const struct serde_variant *v,
                       visit *items, visit *members, bool any, void *out) {
    struct serde_content x = {.kind = JSON_OBJECT};
    if (r->form == FROM_REST && members)
        x.object = *r->rest;
    else
        TRY(take(r, &x));
    bool group = x.kind == JSON_ARRAY || x.kind == JSON_OBJECT;
    visit *by = x.kind == JSON_ARRAY ? items : x.kind == JSON_OBJECT ? members : nullptr;
    if (!by && !(any && group && r->form == FROM_TEXT)) return refuse_type(r, &x, wanted(t, v)) || place(r);
    struct serde_access a = {
        .from = r, .value = {.form = FROM_TREE, .json = r->json, .kept = r->kept, .error = r->error}};
    a.name = a.value;
    if (r->form != FROM_TEXT) {
        a.group = &x;
        if (r->json) a.name.form = FROM_KEY;
        if (r->form == FROM_REST) {
            bool own = (t->kind == SERDE_STRUCT && !t->flat)
                       || (t->kind == SERDE_ENUM && t->tagging == SERDE_ADJACENT);
            if (own) a.only = t;
            a.value.kept = a.name.kept = !own;
        }
        return by(&a, t, v, out) && close_tree(&a);
    }
    struct json_reader *text = r->text;
    if (!--text->depth) return json_refuse_next(text, "recursion limit exceeded");
    text->at++;
    a.value = a.name = *r;
    a.name.form = FROM_NAME;
    bool good = by ? by(&a, t, v, out) : refuse_type(r, &x, wanted(t, v));
    good = close_text(text, x.kind == JSON_ARRAY ? ']' : '}', good);
    text->depth++;
    return good || place(r);
}

struct raw_list {
    void *at;
    uint32_t count, room;
};

static bool visit_list(struct serde_access *a, const struct serde_type *t, const struct serde_variant *,
                       void *out) {
    struct raw_list list = {};
    for (bool more;;) {
        TRY(next_item(a, &more));
        if (!more) break;
        if (list.count == list.room) list_grow(&list.at, &list.room, list.count, 1, t->step);
        char *item = (char *)list.at + (size_t)list.count * t->step;
        memset(item, 0, t->step);
        TRY(read_as(&a->value, t->of, item));
        list.count++;
    }
    memcpy(out, &list, sizeof list);
    return true;
}

static bool visit_set(struct serde_access *a, const struct serde_type *t, const struct serde_variant *,
                      void *out) {
    struct raw_list set = {};
    void *item = allocate(t->step);
    for (bool more, added;;) {
        TRY(next_item(a, &more));
        if (!more) break;
        memset(item, 0, t->step);
        TRY(read_as(&a->value, t->of, item));
        sorted_add(&set.at, &set.count, &set.room, t->step, item, t->step, t->by, &added);
    }
    memcpy(out, &set, sizeof set);
    return true;
}

// The last of the values with one key stays.
static bool visit_map(struct serde_access *a, const struct serde_type *t, const struct serde_variant *,
                      void *out) {
    struct raw_list map = {};
    char *entry = allocate(t->step);
    for (bool more, added;;) {
        TRY(next_member(a, &more));
        if (!more) break;
        memset(entry, 0, t->step);
        TRY(read_as(&a->name, t->key, entry));
        TRY(next_value(a));
        TRY(read_as(&a->value, t->of, entry + t->at));
        uint32_t i = sorted_add(&map.at, &map.count, &map.room, t->step, entry, t->step, t->by, &added);
        if (!added) memcpy((char *)map.at + (size_t)i * t->step + t->at, entry + t->at, t->step - t->at);
    }
    memcpy(out, &map, sizeof map);
    return true;
}

static bool refuse_length(const struct serde_access *a, uint32_t length, struct slice want) {
    return refuse(a->from, format("invalid length {}, expected {}", length, want));
}

static bool visit_array(struct serde_access *a, const struct serde_type *t, const struct serde_variant *,
                        void *out) {
    for (uint32_t i = 0; i < t->count; i++) {
        bool more;
        TRY(next_item(a, &more));
        if (!more) return refuse_length(a, i, wanted(t, nullptr));
        TRY(read_as(&a->value, t->of, (char *)out + (size_t)i * t->step));
    }
    return true;
}

// ---- Fields ------------------------------------------------------------------------------------------------

struct fields {
    const struct serde_field *at;
    uint32_t count;
    bool flat;
    char *whole; // the type's own default, once it is needed
};

static struct fields fields_of(const struct serde_type *t, const struct serde_variant *v) {
    return v ? (struct fields){v->fields, v->count, v->flat, nullptr}
             : (struct fields){t->fields, t->count, t->flat, nullptr};
}

static bool read_field(struct serde_reader *r, const struct serde_field *f, void *out) {
    char *at = (char *)out + f->at;
    return f->read ? f->read(r, at, r->error) : read_as(r, f->type, at);
}

// The value of an absent field, if it has one.
static bool give_default(const struct serde_type *t, struct fields *fields, const struct serde_field *f,
                         void *out) {
    char *at = (char *)out + f->at;
    if (f->fallback) {
        f->fallback(at);
    } else if (f->zero) {
        memset(at, 0, f->type->size);
    } else if (t->fallback) {
        if (!fields->whole) {
            fields->whole = allocate(t->size);
            t->fallback(fields->whole);
        }
        memcpy(at, fields->whole + f->at, f->type->size);
    } else {
        return false;
    }
    return true;
}

static bool visit_in_order(struct serde_access *a, const struct serde_type *t, const struct serde_variant *v,
                           void *out) {
    struct fields fields = fields_of(t, v);
    uint32_t length = 0, all = 0;
    for (uint32_t i = 0; i < fields.count; i++)
        all += !fields.at[i].no_read;
    for (uint32_t i = 0; i < fields.count; i++) {
        const struct serde_field *f = &fields.at[i];
        bool more = false;
        if (!f->no_read) TRY(next_item(a, &more));
        if (more) {
            TRY(read_field(&a->value, f, out));
        } else if (!give_default(t, &fields, f, out)) {
            struct slice want = wanted(t, v);
            if (t->kind != SERDE_TUPLE && !t->uncounted) want = format("{} with {} element{}", want, all, all == 1 ? "" : "s");
            return refuse_length(a, length, want);
        }
        length += !f->no_read;
    }
    return true;
}

static bool visit_fields(struct serde_access *a, const struct serde_type *t, const struct serde_variant *v,
                         void *out) {
    struct fields fields = fields_of(t, v);
    struct serde_member_list rest = {};
    bool *seen = allocate(fields.count + 1);
    for (bool more;;) {
        TRY(next_member(a, &more));
        if (!more) break;
        struct serde_content name;
        TRY(take(&a->name, &name));
        uint32_t i = find_field(fields.at, fields.count, name.string);
        if (i != NONE) {
            if (seen[i]) return refuse_repeated(a->from, fields.at[i].name);
            seen[i] = true;
            TRY(next_value(a));
            TRY(read_field(&a->value, &fields.at[i], out));
        } else if (fields.flat) {
            struct serde_member member = {.name = name.string, .plain = name.plain};
            TRY(next_value(a));
            TRY(read_content(&a->value, &member.value));
            PUSH(&rest, member);
        } else if (t->deny_unknown) {
            struct slice_list known = {};
            for (uint32_t k = 0; k < fields.count; k++)
                if (!fields.at[k].no_read) add_names(&known, fields.at[k].name, fields.at[k].names);
            return refuse_unknown(a->from, "field", name.string, known);
        } else {
            TRY(next_value(a));
            TRY(read_as(&a->value, &serde_ignored, nullptr));
        }
    }
    for (uint32_t i = 0; i < fields.count; i++) {
        const struct serde_field *f = &fields.at[i];
        if (seen[i] || (f->flat && !f->no_read) || give_default(t, &fields, f, out)) continue;
        if (f->read) return refuse_missing(a->from, slice_of(f->name));
        struct serde_reader nothing = {
            .form = FROM_NOTHING, .error = a->from->error, .name = slice_of(f->name)};
        TRY(read_as(&nothing, f->type, (char *)out + f->at));
    }
    for (uint32_t i = 0; i < fields.count; i++) {
        struct serde_reader others = {.form = FROM_REST, .error = a->from->error, .rest = &rest};
        if (fields.at[i].flat && !fields.at[i].no_read) TRY(read_field(&others, &fields.at[i], out));
    }
    if (fields.flat && t->deny_unknown)
        EACH (member, rest)
            if (!member->taken) return refuse(a->from, format("unknown field `{}`", member->name));
    return true;
}

static bool read_struct(struct serde_reader *r, const struct serde_type *t, void *out) {
    if (t->transparent || (t->shape == SERDE_NEWTYPE && r->form != FROM_NOTHING)) {
        struct fields fields = fields_of(t, nullptr);
        for (uint32_t i = 0; i < fields.count; i++)
            if (t->transparent && fields.at[i].no_read)
                give_default(t, &fields, &fields.at[i], out);
            else
                TRY(read_field(r, &fields.at[i], out));
        return true;
    }
    if (t->shape == SERDE_EMPTY) return r->form == FROM_REST || read_scalar(r, t, out);
    return read_group(r, t, nullptr, t->flat ? nullptr : visit_in_order,
                      t->shape == SERDE_NAMED ? visit_fields : nullptr, false, out);
}

// ---- Any value -----------------------------------------------------------------------------------------------

static const struct serde_type CONTENT = {.kind = SERDE_CUSTOM, .name = "any value"};

static bool visit_content_items(struct serde_access *a, const struct serde_type *,
                                const struct serde_variant *, void *out) {
    struct serde_content_list items = {};
    for (bool more;;) {
        TRY(next_item(a, &more));
        if (!more) break;
        struct serde_content item;
        TRY(read_content(&a->value, &item));
        PUSH(&items, item);
    }
    *(struct serde_content *)out = (struct serde_content){.kind = JSON_ARRAY, .array = items};
    return true;
}

static bool visit_content_members(struct serde_access *a, const struct serde_type *,
                                  const struct serde_variant *, void *out) {
    struct serde_member_list members = {};
    for (bool more;;) {
        TRY(next_member(a, &more));
        if (!more) break;
        struct serde_content name;
        TRY(take(&a->name, &name));
        TRY(next_value(a));
        struct serde_member member = {.name = name.string, .plain = name.plain};
        TRY(read_content(&a->value, &member.value));
        PUSH(&members, member);
    }
    *(struct serde_content *)out = (struct serde_content){.kind = JSON_OBJECT, .object = members};
    return true;
}

static bool read_content(struct serde_reader *r, struct serde_content *out) {
    int c = r->form == FROM_TEXT ? json_skip(r->text) : 0;
    if (r->form == FROM_REST || c == '[' || c == '{')
        return read_group(r, &CONTENT, nullptr, visit_content_items, visit_content_members, true, out);
    return take(r, out);
}

static bool comes_null(struct serde_reader *r) {
    return r->form == FROM_TEXT ? json_skip(r->text) == 'n'
                                : r->form == FROM_TREE && r->tree->kind == JSON_NULL;
}

static bool read_option(struct serde_reader *r, const struct serde_type *t, void *out) {
    if (r->form == FROM_NOTHING) return true;
    if (comes_null(r)) return read_as(r, &serde_unit, nullptr);
    if (t->kind == SERDE_OPTION) {
        *(bool *)out = true;
        if (read_as(r, t->of, (char *)out + t->at)) return true;
    } else {
        void *at = allocate(t->of->size);
        memcpy(out, &at, sizeof at);
        if (read_as(r, t->of, at)) return true;
    }
    memset(out, 0, t->size);
    return r->form == FROM_REST; // a flattened option is none where its type cannot be read
}

// ---- Enums ----------------------------------------------------------------------------------------------------

static const struct serde_variant *find_variant(const struct serde_type *t, struct slice name) {
    for (uint32_t i = 0; i < t->count; i++) {
        const struct serde_variant *v = &t->variants[i];
        if (v->no_read) continue;
        if (!v->names && slice_is(name, v->name)) return v;
        for (const char *const *names = v->names; names && *names; names++)
            if (slice_is(name, *names)) return v;
    }
    return nullptr;
}

static bool visit_variant_name(const struct serde_reader *r, const struct serde_type *t, struct slice name,
                               const struct serde_variant **out) {
    *out = find_variant(t, name);
    if (*out) return true;
    struct slice_list known = {};
    for (uint32_t i = 0; i < t->count; i++) {
        const struct serde_variant *v = &t->variants[i];
        if (v->no_read) continue;
        if (v->other) *out = v;
        add_names(&known, v->name, v->names);
    }
    return *out || refuse_unknown(r, "variant", name, known);
}

// The variant that a text names. What was set aside may also give its number.
static bool read_variant_name(struct serde_reader *r, const struct serde_type *t,
                              const struct serde_variant **out) {
    struct serde_content x;
    TRY(take(r, &x));
    if (x.kind == JSON_STRING) return visit_variant_name(r, t, x.string, out) || place(r);
    if (x.kind != JSON_UNSIGNED || r->form != FROM_TREE || r->json)
        return refuse_type(r, &x, TEXT("variant identifier")) || place(r);
    uint32_t count = 0;
    const struct serde_variant *other = nullptr;
    for (uint32_t i = 0; i < t->count; i++) {
        if (t->variants[i].no_read) continue;
        if (t->variants[i].other) other = &t->variants[i];
        if (count++ != x.whole) continue;
        *out = &t->variants[i];
        return true;
    }
    *out = other;
    return other
           || refuse(r, format("invalid value: {}, expected variant index 0 <= i < {}", found(&x), count));
}

static void set_kind(const struct serde_type *t, const struct serde_variant *v, void *out) {
    memcpy(out, &v->kind, t->kind_size);
}

// A variant of one field that is not read has nothing to read.
static enum serde_shape shape_of(const struct serde_variant *v) {
    return v->shape == SERDE_NEWTYPE && v->fields[0].no_read ? SERDE_EMPTY : v->shape;
}

static void give_unread(const struct serde_type *t, const struct serde_variant *v, void *out) {
    struct fields fields = fields_of(t, v);
    if (v->shape == SERDE_NEWTYPE) give_default(t, &fields, &v->fields[0], out);
}

// The text of an enum that names a variant and nothing more.
static bool visit_alone(const struct serde_reader *r, const struct serde_type *t,
                        const struct serde_variant *v, void *out) {
    if (!out) return true;
    set_kind(t, v, out);
    switch (shape_of(v)) {
    case SERDE_EMPTY: give_unread(t, v, out); return true;
    case SERDE_NAMED:
        if (!v->flat) return refuse(r, TEXT("invalid type: unit variant, expected struct variant"));
        [[fallthrough]];
    case SERDE_NEWTYPE: return refuse(r, TEXT("invalid type: unit variant, expected newtype variant"));
    default: return refuse(r, TEXT("invalid type: unit variant, expected tuple variant"));
    }
}

// The value beside the name of a variant. Without `out` the variant is only named, and the value is null.
static bool read_named_value(struct serde_reader *r, const struct serde_type *t,
                             const struct serde_variant *v, void *out) {
    if (!out) return read_as(r, &serde_unit, nullptr);
    set_kind(t, v, out);
    const struct serde_content *x = r->form == FROM_TREE ? r->tree : nullptr;
    static const struct serde_content NOTHING_HERE = {};
    switch (shape_of(v)) {
    case SERDE_EMPTY: give_unread(t, v, out); return read_as(r, &serde_unit, nullptr);
    case SERDE_NEWTYPE: return read_field(r, &v->fields[0], out);
    case SERDE_IN_ORDER:
        if (x && x->kind != JSON_ARRAY) return refuse_type(r, x, TEXT("tuple variant"));
        if (x && r->json && !x->array.count) return refuse_type(r, &NOTHING_HERE, wanted(t, v));
        return read_group(r, t, v, visit_in_order, nullptr, false, out);
    case SERDE_NAMED:
        if (v->flat) return read_group(r, t, v, nullptr, visit_fields, false, out);
        if (x && x->kind != JSON_OBJECT && (r->json || x->kind != JSON_ARRAY))
            return refuse_type(r, x, TEXT("struct variant"));
        return read_group(r, t, v, visit_in_order, visit_fields, false, out);
    }
    return false;
}

static bool read_external_text(struct serde_reader *r, const struct serde_type *t,
                               const struct serde_variant **v, void *out) {
    struct json_reader *text = r->text;
    struct serde_reader next = {.form = FROM_TEXT, .error = r->error, .text = text};
    int c = json_skip(text);
    if (c == '"') return read_variant_name(&next, t, v) && visit_alone(r, t, *v, out);
    if (c != '{') return json_refuse_next(text, c < 0 ? "EOF while parsing a value" : "expected value");
    if (!--text->depth) return json_refuse_next(text, "recursion limit exceeded");
    text->at++;
    c = json_skip(text);
    if (c != '"')
        return json_refuse_next(text, c < 0      ? "EOF while parsing an object"
                                      : c == '}' ? "expected value"
                                                 : "key must be a string");
    next.form = FROM_NAME;
    if (!read_variant_name(&next, t, v)) return place_in(text);
    TRY(read_colon(text));
    next.form = FROM_TEXT;
    TRY(read_named_value(&next, t, *v, out));
    text->depth++;
    c = json_skip(text);
    if (c != '}') return json_refuse(text, c < 0 ? "EOF while parsing an object" : "expected value");
    text->at++;
    return true;
}

// `v` gets the variant. Without `out` only the name is wanted: the tag of an adjacently tagged enum.
static bool read_external(struct serde_reader *r, const struct serde_type *t, const struct serde_variant **v,
                          void *out) {
    if (r->form == FROM_TEXT || r->form == FROM_NAME) return read_external_text(r, t, v, out);
    struct serde_content x;
    const struct serde_member *member = nullptr;
    if (r->form == FROM_REST) {
        EACH (one, *r->rest)
            if (!member && !one->taken && find_variant(t, one->name)) {
                one->taken = true;
                member = one;
            }
        if (!member) return refuse(r, format("no variant of enum {} found in flattened data", t->name));
    } else {
        TRY(take(r, &x));
        if (x.kind == JSON_OBJECT) {
            if (x.object.count != 1)
                return refuse(r, TEXT("invalid value: map, expected map with a single key"));
            member = x.object.at;
        } else if (x.kind != JSON_STRING) {
            return refuse_type(r, &x, TEXT("string or map"));
        }
    }
    TRY(visit_variant_name(r, t, member ? member->name : x.string, v));
    if (!member) return visit_alone(r, t, *v, out);
    struct serde_reader value = {
        .form = FROM_TREE, .json = r->json, .kept = r->kept, .error = r->error, .tree = &member->value};
    return read_named_value(&value, t, *v, out);
}

struct tagged {
    const struct serde_variant *variant;
    struct serde_content content; // all but the tag
};

static bool visit_tagged_items(struct serde_access *a, const struct serde_type *t,
                               const struct serde_variant *, void *out) {
    struct tagged *tagged = out;
    bool more;
    TRY(next_item(a, &more));
    if (!more) return refuse_missing(a->from, slice_of(t->tag));
    TRY(read_variant_name(&a->value, t, &tagged->variant));
    return visit_content_items(a, t, nullptr, &tagged->content);
}

static bool visit_tagged_members(struct serde_access *a, const struct serde_type *t,
                                 const struct serde_variant *, void *out) {
    struct tagged *tagged = out;
    tagged->content = (struct serde_content){.kind = JSON_OBJECT};
    for (bool more;;) {
        TRY(next_member(a, &more));
        if (!more) break;
        struct serde_content name;
        TRY(take(&a->name, &name));
        bool tag = slice_is(name.string, t->tag);
        if (tag && tagged->variant) return refuse_repeated(a->from, t->tag);
        TRY(next_value(a));
        if (tag) {
            TRY(read_variant_name(&a->value, t, &tagged->variant));
            continue;
        }
        struct serde_member member = {.name = name.string, .plain = name.plain};
        TRY(read_content(&a->value, &member.value));
        PUSH(&tagged->content.object, member);
    }
    return tagged->variant || refuse_missing(a->from, slice_of(t->tag));
}

static bool read_internal(struct serde_reader *r, const struct serde_type *t, void *out) {
    struct tagged tagged = {};
    TRY(read_group(r, t, nullptr, visit_tagged_items, visit_tagged_members, true, &tagged));
    const struct serde_variant *v = tagged.variant;
    struct serde_reader others = {.form = FROM_TREE, .error = r->error, .tree = &tagged.content};
    set_kind(t, v, out);
    switch (shape_of(v)) {
    case SERDE_EMPTY:
        give_unread(t, v, out);
        if (tagged.content.kind == JSON_OBJECT || !tagged.content.array.count) return true;
        return refuse(
            r, format("invalid length {}, expected 0 elements in sequence", tagged.content.array.count));
    case SERDE_NEWTYPE: return read_field(&others, &v->fields[0], out);
    default: return read_group(&others, t, v, v->flat ? nullptr : visit_in_order, visit_fields, true, out);
    }
}

// The content of a variant whose name is known from elsewhere, or is being tried.
static bool read_untold(struct serde_reader *r, const struct serde_type *t, const struct serde_variant *v,
                        void *out) {
    set_kind(t, v, out);
    switch (shape_of(v)) {
    case SERDE_EMPTY:
        give_unread(t, v, out);
        return comes_null(r) ? read_as(r, &serde_unit, nullptr)
                             : read_group(r, t, v, nullptr, nullptr, true, out);
    case SERDE_NEWTYPE: return read_field(r, &v->fields[0], out);
    case SERDE_IN_ORDER: return read_group(r, t, v, visit_in_order, nullptr, false, out);
    default: return read_group(r, t, v, nullptr, visit_fields, true, out);
    }
}

enum part : uint8_t { PART_NONE, PART_TAG, PART_CONTENT };

static bool next_part(struct serde_access *a, const struct serde_type *t, enum part *out) {
    for (bool more;;) {
        TRY(next_member(a, &more));
        *out = PART_NONE;
        if (!more) return true;
        struct serde_content name;
        TRY(take(&a->name, &name));
        *out = slice_is(name.string, t->tag)       ? PART_TAG
               : slice_is(name.string, t->content) ? PART_CONTENT
                                                   : PART_NONE;
        if (*out) return true;
        if (t->deny_unknown)
            return refuse(a->from, format("invalid value: string {:?}, expected {:?} or {:?}", name.string,
                                          t->tag, t->content));
        TRY(next_value(a));
        TRY(read_as(&a->value, &serde_ignored, nullptr));
    }
}

static bool visit_adjacent_members(struct serde_access *a, const struct serde_type *t,
                                   const struct serde_variant *, void *out) {
    const struct serde_variant *v;
    struct serde_content content;
    enum part first, part;
    TRY(next_part(a, t, &first));
    if (!first) return refuse_missing(a->from, slice_of(t->tag));
    TRY(next_value(a));
    TRY(first == PART_TAG ? read_external(&a->value, t, &v, nullptr) : read_content(&a->value, &content));
    TRY(next_part(a, t, &part));
    if (part == first) return refuse_repeated(a->from, part == PART_TAG ? t->tag : t->content);
    if (!part) {
        if (first == PART_CONTENT) return refuse_missing(a->from, slice_of(t->tag));
        set_kind(t, v, out);
        if (v->shape == SERDE_EMPTY) return true;
        if (v->shape != SERDE_NEWTYPE) return refuse_missing(a->from, slice_of(t->content));
        struct serde_reader nothing = {
            .form = FROM_NOTHING, .error = a->from->error, .name = slice_of(t->content)};
        return read_as(&nothing, v->fields[0].type, (char *)out + v->fields[0].at);
    }
    TRY(next_value(a));
    if (part == PART_TAG) {
        TRY(read_external(&a->value, t, &v, nullptr));
        struct serde_reader aside = {.form = FROM_TREE, .error = a->from->error, .tree = &content};
        TRY(read_untold(&aside, t, v, out));
    } else {
        TRY(read_untold(&a->value, t, v, out));
    }
    TRY(next_part(a, t, &part));
    return !part || refuse_repeated(a->from, part == PART_TAG ? t->tag : t->content);
}

static bool visit_adjacent_items(struct serde_access *a, const struct serde_type *t,
                                 const struct serde_variant *, void *out) {
    const struct serde_variant *v;
    bool more;
    TRY(next_item(a, &more));
    if (!more) return refuse_length(a, 0, wanted(t, nullptr));
    TRY(read_variant_name(&a->value, t, &v));
    TRY(next_item(a, &more));
    return more ? read_untold(&a->value, t, v, out) : refuse_length(a, 1, wanted(t, nullptr));
}

static bool read_untagged(struct serde_reader *r, const struct serde_type *t, void *out) {
    struct serde_content content;
    TRY(read_content(r, &content));
    for (uint32_t i = 0; i < t->count; i++) {
        struct slice unused;
        struct serde_reader again = {.form = FROM_TREE, .kept = true, .error = &unused, .tree = &content};
        if (!t->variants[i].no_read && read_untold(&again, t, &t->variants[i], out)) return true;
        memset(out, 0, t->size);
    }
    return refuse(r, format("data did not match any variant of untagged enum {}", t->name));
}

// ---- Any type ---------------------------------------------------------------------------------------------------

static bool read_as(struct serde_reader *r, const struct serde_type *t, void *out) {
    const struct serde_variant *v;
    struct serde_content content;
    switch (t->kind) {
    case SERDE_BOX: {
        void *at = allocate(t->of->size);
        memcpy(out, &at, sizeof at);
        return read_as(r, t->of, at);
    }
    case SERDE_NULLABLE:
    case SERDE_OPTION: return read_option(r, t, out);
    case SERDE_LIST: return read_group(r, t, nullptr, visit_list, nullptr, false, out);
    case SERDE_SET: return read_group(r, t, nullptr, visit_set, nullptr, false, out);
    case SERDE_MAP: return read_group(r, t, nullptr, nullptr, visit_map, false, out);
    case SERDE_ARRAY: return read_group(r, t, nullptr, visit_array, nullptr, false, out);
    case SERDE_TUPLE: return read_group(r, t, nullptr, visit_in_order, nullptr, false, out);
    case SERDE_STRUCT: return read_struct(r, t, out);
    case SERDE_ENUM:
        switch (t->tagging) {
        case SERDE_EXTERNAL: return read_external(r, t, &v, out);
        case SERDE_INTERNAL: return read_internal(r, t, out);
        case SERDE_ADJACENT:
            return read_group(r, t, nullptr, visit_adjacent_items, visit_adjacent_members, false, out);
        case SERDE_UNTAGGED: return read_untagged(r, t, out);
        }
        return false;
    case SERDE_JSON:
        if (r->form == FROM_TEXT) return json_read_value(r->text, out);
        TRY(read_content(r, &content));
        *(struct json *)out = serde_json_of(&content);
        return true;
    case SERDE_RAW: {
        if (r->form == FROM_NOTHING) return refuse_missing(r, r->name);
        if (r->form != FROM_TEXT)
            return refuse(r, TEXT("invalid type: newtype struct, expected any valid JSON value"));
        json_skip(r->text);
        uint32_t start = r->text->at;
        TRY(json_skip_value(r->text));
        struct slice raw = *(struct slice *)out = slice_range(r->text->text, start, r->text->at);
        uint32_t valid = r->text->bytes ? (uint32_t)valid_utf8_length(raw.at, raw.length) : raw.length;
        return valid == raw.length || json_refuse_at(r->text, TEXT("invalid unicode code point"), start + valid + 1);
    }
    case SERDE_IGNORED:
        if (r->form == FROM_TEXT) return json_skip_value(r->text);
        return r->form == FROM_REST || take(r, &content);
    case SERDE_UNIT: return r->form == FROM_REST || read_scalar(r, t, out);
    case SERDE_CUSTOM: return t->read(r, out, r->error);
    default: return read_scalar(r, t, out);
    }
}

// What a function of the program's own reads refuses to the place that this function names.
struct own_visit {
    const char *expecting;
    serde_visit_by *items, *members;
    void *context;
};

static bool visit_own_items(struct serde_access *a, const struct serde_type *, const struct serde_variant *,
                            void *out) {
    const struct own_visit *own = out;
    return own->items(a, own->context, a->from->error);
}

static bool visit_own_members(struct serde_access *a, const struct serde_type *, const struct serde_variant *,
                              void *out) {
    const struct own_visit *own = out;
    return own->members(a, own->context, a->from->error);
}

static bool read_own(struct serde_reader *r, const struct serde_type *type, const struct own_visit *own,
                     void *out, struct slice *error) {
    struct serde_reader mine = *r;
    bool in_text = r->form == FROM_TEXT || r->form == FROM_NAME, good;
    mine.error = error;
    if (in_text) mine.text->error = error;
    if (own)
        good = read_group(&mine, &(struct serde_type){.kind = SERDE_CUSTOM, .name = own->expecting}, nullptr,
                          own->items ? visit_own_items : nullptr, own->members ? visit_own_members : nullptr,
                          false, (void *)own);
    else
        good = type ? read_as(&mine, type, out) : read_content(&mine, out);
    if (in_text) r->text->error = r->error;
    return good;
}

bool serde_read(struct serde_reader *r, const struct serde_type *type, void *out, struct slice *error) {
    return read_own(r, type, nullptr, out, error);
}

bool serde_read_content(struct serde_reader *r, struct serde_content *out, struct slice *error) {
    return read_own(r, nullptr, nullptr, out, error);
}

enum json_kind serde_next_kind(const struct serde_reader *r) {
    if (r->form != FROM_TEXT)
        return r->form == FROM_NAME || r->form == FROM_KEY ? JSON_STRING
               : r->form == FROM_TREE                      ? r->tree->kind
                                                           : JSON_OBJECT;
    int c = json_skip(r->text);
    return c == '{'               ? JSON_OBJECT
           : c == '['             ? JSON_ARRAY
           : c == '"'             ? JSON_STRING
           : c == 't' || c == 'f' ? JSON_BOOL
           : c == '-'             ? JSON_SIGNED
           : c >= '0' && c <= '9' ? JSON_UNSIGNED
                                  : JSON_NULL;
}

bool serde_visit(struct serde_reader *r, const char *expecting, serde_visit_by *items,
                 serde_visit_by *members, void *context, struct slice *error) {
    return read_own(r, nullptr, &(struct own_visit){expecting, items, members, context}, nullptr, error);
}

bool serde_next_item(struct serde_access *a, const struct serde_type *type, void *item, bool *more,
                     struct slice *error) {
    TRY(next_item(a, more));
    return !*more || serde_read(&a->value, type, item, error);
}

bool serde_next_name(struct serde_access *a, const struct serde_type *type, void *name, bool *more,
                     struct slice *error) {
    TRY(next_member(a, more));
    return !*more || serde_read(&a->name, type, name, error);
}

bool serde_next_value(struct serde_access *a, const struct serde_type *type, void *value,
                      struct slice *error) {
    return next_value(a) && serde_read(&a->value, type, value, error);
}

static bool read_text(const struct serde_type *type, struct json_reader *text, void *out) {
    struct serde_reader r = {.form = FROM_TEXT, .error = text->error, .text = text};
    memset(out, 0, type->size);
    return read_as(&r, type, out) && (json_skip(text) < 0 || json_refuse_next(text, "trailing characters"));
}

bool serde_read_text(const struct serde_type *type, struct slice text, void *out, struct slice *error) {
    return read_text(type, &(struct json_reader){.text = text, .depth = JSON_DEPTH, .error = error}, out);
}

bool serde_read_bytes(const struct serde_type *type, struct slice bytes, void *out, struct slice *error) {
    return read_text(
        type, &(struct json_reader){.text = bytes, .depth = JSON_DEPTH, .bytes = true, .error = error}, out);
}

bool serde_read_value(const struct serde_type *type, const struct json *value, void *out,
                      struct slice *error) {
    struct serde_content tree = serde_content_of(value);
    struct serde_reader r = {.form = FROM_TREE, .json = true, .error = error, .tree = &tree};
    memset(out, 0, type->size);
    return read_as(&r, type, out);
}
