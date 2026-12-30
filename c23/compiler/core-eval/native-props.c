// engine/core-eval/src/native_props.rs
#include "core-eval.h"

enum : size_t { MAX_SCHEMA_DEPTH = 64 };

static bool native_props_typed_json(const struct plan_value *v,
                                    const struct core_eval_native_props_json *schema, struct builder *out);
static struct core_eval_native_props_json_option native_props_parse_json(struct slice input);
static bool native_props_parser_eat(struct native_props_parser *self, uint8_t b);
static struct slice_option native_props_parser_str_cow(bool collect, struct native_props_parser *self);

// The value of `key` in an object, or `schema` itself: `schema.get(key).unwrap_or(schema)`.
static const struct core_eval_native_props_json *native_props_member_or(
    const struct core_eval_native_props_json *schema, struct slice key) {
    const struct core_eval_native_props_json *member = core_eval_native_props_json_get(schema, key);
    return member ? member : schema;
}

// A value as the parser returns it: kept when the caller collects, `null` when it does not.
static struct core_eval_native_props_json_option native_props_kept(bool collect,
                                                                   struct core_eval_native_props_json value) {
    if (!collect)
        value = (struct core_eval_native_props_json){.kind = CORE_EVAL_NATIVE_PROPS_JSON_NULL};
    return (struct core_eval_native_props_json_option){true, value};
}

// The scalars of `text` from `from` on, at most `count` of them.
static struct scalar_list native_props_scalars(struct slice text, size_t from, size_t count) {
    struct scalar_list out = {};
    for (size_t i = from; i < text.length && i < from + count; i++)
        PUSH(&out, (uint32_t)(uint8_t)text.at[i]);
    return out;
}

// `json_unicode_escape` of the bytes from `from` on, and how many bytes it reads: ten for a
// surrogate pair and four otherwise. Ten is the most it reads, so ten scalars give the same answer.
static struct scalar_option native_props_unicode(struct slice text, size_t from, size_t *consumed) {
    struct scalar_list window = native_props_scalars(text, from, 10);
    struct scalar_option decoded = value_json_unicode_escape(window);
    if (!decoded.some)
        return decoded;
    struct u16_option first = value_json_hex4(window);
    *consumed = first.value >= 0xD800 && first.value <= 0xDBFF ? 10 : 4;
    return decoded;
}

// native_props.rs:10-31
struct string_property_scan {
    struct slice key;
    struct slice_option found;
};

static bool string_property_item(void *context, struct native_props_parser *p) {
    struct string_property_scan *scan = context;
    struct slice_option k = native_props_parser_field(true, p);
    if (!k.some)
        return false;
    bool same = slice_equal(k.value, scan->key);
    struct u8_option next = native_props_parser_peek(p);
    if (same && next.some && next.value == '"') {
        struct slice_option text = native_props_parser_str_cow(true, p);
        if (!text.some)
            return false;
        scan->found = text;
    } else {
        if (!native_props_parser_value(false, p, 1).some)
            return false;
        if (same)
            scan->found = (struct slice_option){};
    }
    return true;
}

struct slice_option native_props_string_property(struct slice input, struct slice key) {
    if (!slice_contains(input, TEXT("\\")) && !slice_contains(input, key))
        return (struct slice_option){};
    struct native_props_parser p = {input, 0};
    native_props_parser_ws(&p);
    struct string_property_scan scan = {key, {}};
    if (!native_props_parser_delimited(&p, '{', '}', string_property_item, &scan))
        return (struct slice_option){};
    native_props_parser_ws(&p);
    if (p.pos != p.s.length)
        return (struct slice_option){};
    return scan.found;
}

// native_props.rs:33-80
struct slice_option native_props_serialize(struct plan_value_list pairs) {
    struct builder out = {};
    put_byte(&out, '{');
    for (uint32_t i = 0; i < pairs.count; i += 2) {
        if (i + 1 >= pairs.count)
            return (struct slice_option){};
        const struct plan_value *key = &pairs.at[i];
        const struct plan_value *value = &pairs.at[i + 1];
        if (value->kind == PLAN_VALUE_OPTION) {
            if (!value->option)
                continue;
            value = value->option;
        }
        bool typed = key->kind == PLAN_VALUE_LIST;
        struct slice name = {};
        struct core_eval_native_props_json schema = {};
        if (typed) {
            struct plan_value_list k = key->list;
            if (k.count != 2 || k.at[1].kind != PLAN_VALUE_STR)
                return (struct slice_option){};
            struct core_eval_native_props_json_option parsed = native_props_parse_json(k.at[1].str);
            if (!parsed.some || k.at[0].kind != PLAN_VALUE_STR)
                return (struct slice_option){};
            name = k.at[0].str;
            schema = parsed.value;
        } else {
            if (key->kind != PLAN_VALUE_STR)
                return (struct slice_option){};
            name = key->str;
        }
        if (out.length > 1)
            put_byte(&out, ',');
        value_quote_json(name, &out);
        put_byte(&out, ':');
        if (typed) {
            struct builder typed_buf = {};
            if (!native_props_typed_json(value, &schema, &typed_buf))
                return (struct slice_option){};
            value_quote_json(built(&typed_buf), &out);
        } else if (value->kind == PLAN_VALUE_STR) {
            value_quote_json(value->str, &out);
        } else if (value->kind == PLAN_VALUE_NUMBER) {
            put_byte(&out, '"');
            js_push_js(value->number, &out);
            put_byte(&out, '"');
        } else if (value->kind == PLAN_VALUE_BOOL) {
            put(&out, value->bool_ ? TEXT("\"true\"") : TEXT("\"false\""));
        } else {
            return (struct slice_option){};
        }
    }
    put_byte(&out, '}');
    return (struct slice_option){true, built(&out)};
}

// native_props.rs:82-132
static bool native_props_typed_json(const struct plan_value *v,
                                    const struct core_eval_native_props_json *schema, struct builder *out) {
    switch (v->kind) {
    case PLAN_VALUE_OPTION:
        if (!v->option) {
            put(out, TEXT("null"));
            return true;
        }
        return native_props_typed_json(v->option, native_props_member_or(schema, TEXT("o")), out);
    case PLAN_VALUE_LIST: {
        const struct core_eval_native_props_json *item = core_eval_native_props_json_get(schema, TEXT("l"));
        if (!item)
            return false;
        put_byte(out, '[');
        for (uint32_t i = 0; i < v->list.count; i++) {
            if (i > 0)
                put_byte(out, ',');
            if (!native_props_typed_json(&v->list.at[i], item, out))
                return false;
        }
        put_byte(out, ']');
        return true;
    }
    case PLAN_VALUE_RECORD: {
        const struct core_eval_native_props_json *names = core_eval_native_props_json_get(schema, TEXT("r"));
        if (!names || names->kind != CORE_EVAL_NATIVE_PROPS_JSON_ARRAY)
            return false;
        put_byte(out, '{');
        bool first = true;
        uint32_t n = names->array.count < v->record.count ? names->array.count : v->record.count;
        for (uint32_t i = 0; i < n; i++) {
            const struct plan_value *x = &v->record.at[i];
            if (x->kind == PLAN_VALUE_OPTION && !x->option)
                continue;
            if (!first)
                put_byte(out, ',');
            first = false;
            const struct core_eval_native_props_json *field = &names->array.at[i];
            if (field->kind != CORE_EVAL_NATIVE_PROPS_JSON_ARRAY)
                return false;
            const struct core_eval_native_props_json_list *pair = &field->array;
            if (pair->count == 0 || pair->at[0].kind != CORE_EVAL_NATIVE_PROPS_JSON_STR || pair->count < 2)
                return false;
            value_quote_json(pair->at[0].str, out);
            put_byte(out, ':');
            if (!native_props_typed_json(x, &pair->at[1], out))
                return false;
        }
        put_byte(out, '}');
        return true;
    }
    case PLAN_VALUE_STR:
        value_quote_json(v->str, out);
        return true;
    case PLAN_VALUE_NUMBER:
        if (isfinite(v->number))
            js_push_js(v->number, out);
        else
            put(out, TEXT("null"));
        return true;
    case PLAN_VALUE_BOOL:
        put(out, v->bool_ ? TEXT("true") : TEXT("false"));
        return true;
    default:
        return false;
    }
}

// native_props.rs:144-149
const struct core_eval_native_props_json *core_eval_native_props_json_get(
    const struct core_eval_native_props_json *self, struct slice key) {
    if (self->kind != CORE_EVAL_NATIVE_PROPS_JSON_OBJECT)
        return nullptr;
    EACH_BACK (entry, self->object)
        if (slice_equal(entry->first, key))
            return &entry->second;
    return nullptr;
}

// native_props.rs:157-162
static struct core_eval_native_props_json_option native_props_parse_json(struct slice input) {
    struct native_props_parser p = {input, 0};
    struct core_eval_native_props_json_option value = native_props_parser_value(true, &p, 0);
    if (!value.some)
        return (struct core_eval_native_props_json_option){};
    native_props_parser_ws(&p);
    return p.pos == p.s.length ? value : (struct core_eval_native_props_json_option){};
}

// native_props.rs:165-172
void native_props_parser_ws(struct native_props_parser *self) {
    for (;;) {
        struct u8_option c = native_props_parser_peek(self);
        if (!c.some || !(c.value == ' ' || c.value == '\t' || c.value == '\n' || c.value == '\r'))
            return;
        self->pos++;
    }
}

// native_props.rs:174-176
struct u8_option native_props_parser_peek(const struct native_props_parser *self) {
    if (self->pos >= self->s.length)
        return (struct u8_option){};
    return (struct u8_option){true, (uint8_t)self->s.at[self->pos]};
}

// native_props.rs:178-184
struct slice_option native_props_parser_field(bool collect, struct native_props_parser *self) {
    struct slice_option k = native_props_parser_str_cow(collect, self);
    if (!k.some)
        return (struct slice_option){};
    native_props_parser_ws(self);
    if (!native_props_parser_eat(self, ':'))
        return (struct slice_option){};
    native_props_parser_ws(self);
    return k;
}

struct native_props_items {
    bool collect;
    size_t depth;
    struct core_eval_native_props_json_list items;
};

struct native_props_members {
    bool collect;
    size_t depth;
    struct slice_core_eval_native_props_json_pair_list entries;
};

static bool native_props_array_item(void *context, struct native_props_parser *p) {
    struct native_props_items *scan = context;
    struct core_eval_native_props_json_option v =
        native_props_parser_value(scan->collect, p, scan->depth + 1);
    if (!v.some)
        return false;
    if (scan->collect)
        PUSH(&scan->items, v.value);
    return true;
}

static bool native_props_member_item(void *context, struct native_props_parser *p) {
    struct native_props_members *scan = context;
    struct slice_option k = native_props_parser_field(scan->collect, p);
    if (!k.some)
        return false;
    struct core_eval_native_props_json_option v =
        native_props_parser_value(scan->collect, p, scan->depth + 1);
    if (!v.some)
        return false;
    if (scan->collect)
        PUSH(&scan->entries, ((struct slice_core_eval_native_props_json_pair){k.value, v.value}));
    return true;
}

// native_props.rs:186-223
struct core_eval_native_props_json_option native_props_parser_value(bool collect,
                                                                    struct native_props_parser *self,
                                                                    size_t depth) {
    if (depth > MAX_SCHEMA_DEPTH)
        return (struct core_eval_native_props_json_option){};
    native_props_parser_ws(self);
    struct u8_option c = native_props_parser_peek(self);
    if (!c.some)
        return (struct core_eval_native_props_json_option){};
    switch (c.value) {
    case '"': {
        struct slice_option s = native_props_parser_str_cow(collect, self);
        if (!s.some)
            return (struct core_eval_native_props_json_option){};
        return native_props_kept(collect, (struct core_eval_native_props_json){
                                              .kind = CORE_EVAL_NATIVE_PROPS_JSON_STR, .str = s.value});
    }
    case '[': {
        struct native_props_items scan = {collect, depth, {}};
        if (!native_props_parser_delimited(self, '[', ']', native_props_array_item, &scan))
            return (struct core_eval_native_props_json_option){};
        return native_props_kept(
            collect, (struct core_eval_native_props_json){.kind = CORE_EVAL_NATIVE_PROPS_JSON_ARRAY,
                                                          .array = scan.items});
    }
    case '{': {
        struct native_props_members scan = {collect, depth, {}};
        if (!native_props_parser_delimited(self, '{', '}', native_props_member_item, &scan))
            return (struct core_eval_native_props_json_option){};
        return native_props_kept(
            collect, (struct core_eval_native_props_json){.kind = CORE_EVAL_NATIVE_PROPS_JSON_OBJECT,
                                                          .object = scan.entries});
    }
    case 't':
        if (!native_props_parser_lit(self, bytes_of_text(TEXT("true"))))
            return (struct core_eval_native_props_json_option){};
        return (struct core_eval_native_props_json_option){true, {.kind = CORE_EVAL_NATIVE_PROPS_JSON_BOOL}};
    case 'f':
        if (!native_props_parser_lit(self, bytes_of_text(TEXT("false"))))
            return (struct core_eval_native_props_json_option){};
        return (struct core_eval_native_props_json_option){true, {.kind = CORE_EVAL_NATIVE_PROPS_JSON_BOOL}};
    case 'n':
        if (!native_props_parser_lit(self, bytes_of_text(TEXT("null"))))
            return (struct core_eval_native_props_json_option){};
        return (struct core_eval_native_props_json_option){true, {.kind = CORE_EVAL_NATIVE_PROPS_JSON_NULL}};
    default:
        if (c.value != '-' && (c.value < '0' || c.value > '9'))
            return (struct core_eval_native_props_json_option){};
        if (!native_props_parser_number(self))
            return (struct core_eval_native_props_json_option){};
        return (struct core_eval_native_props_json_option){true, {.kind = CORE_EVAL_NATIVE_PROPS_JSON_NUM}};
    }
}

// native_props.rs:225-245
bool native_props_parser_delimited(struct native_props_parser *self, uint8_t open, uint8_t close,
                                   bool (*item)(void *context, struct native_props_parser *), void *context) {
    if (!native_props_parser_eat(self, open))
        return false;
    native_props_parser_ws(self);
    if (native_props_parser_eat(self, close))
        return true;
    for (;;) {
        native_props_parser_ws(self);
        if (!item(context, self))
            return false;
        native_props_parser_ws(self);
        if (native_props_parser_eat(self, close))
            return true;
        if (!native_props_parser_eat(self, ','))
            return false;
    }
}

// native_props.rs:247-250
bool native_props_parser_lit(struct native_props_parser *self, struct u8_list word) {
    if (self->pos + word.count > self->s.length)
        return false;
    if (memcmp(self->s.at + self->pos, word.at, word.count) != 0)
        return false;
    self->pos += word.count;
    return true;
}

// native_props.rs:252-256
static bool native_props_parser_eat(struct native_props_parser *self, uint8_t b) {
    struct u8_option c = native_props_parser_peek(self);
    bool hit = c.some && c.value == b;
    self->pos += hit;
    return hit;
}

// native_props.rs:258-264
bool native_props_parser_digits(struct native_props_parser *self) {
    size_t start = self->pos;
    for (;;) {
        struct u8_option c = native_props_parser_peek(self);
        if (!c.some || c.value < '0' || c.value > '9')
            break;
        self->pos++;
    }
    return self->pos > start;
}

// native_props.rs:266-281
bool native_props_parser_number(struct native_props_parser *self) {
    native_props_parser_eat(self, '-');
    struct u8_option c = native_props_parser_peek(self);
    if (!c.some)
        return false;
    if (c.value == '0') {
        self->pos += 1;
    } else if (c.value >= '1' && c.value <= '9') {
        if (!native_props_parser_digits(self))
            return false;
    } else {
        return false;
    }
    if (native_props_parser_eat(self, '.') && !native_props_parser_digits(self))
        return false;
    if (native_props_parser_eat(self, 'e') || native_props_parser_eat(self, 'E')) {
        (void)(native_props_parser_eat(self, '+') || native_props_parser_eat(self, '-'));
        if (!native_props_parser_digits(self))
            return false;
    }
    return true;
}

// native_props.rs:283-291
static struct slice_option native_props_parser_str_cow(bool collect, struct native_props_parser *self) {
    struct builder scratch = {};
    struct slice_option_option plain = native_props_json_string(collect, self->s, &self->pos, &scratch);
    if (!plain.some)
        return (struct slice_option){};
    if (!collect)
        return (struct slice_option){true, TEXT("")};
    if (plain.value.some)
        return plain.value;
    return (struct slice_option){true, built(&scratch)};
}

// native_props.rs:298-355
struct slice_option_option native_props_json_string(bool collect, struct slice text, size_t *at,
                                                    struct builder *scratch) {
    if (*at >= text.length || text.at[*at] != '"')
        return (struct slice_option_option){};
    size_t start = *at + 1;
    size_t pos = value_scan_plain_json_bytes(bytes_of_text(text), start);
    if (pos >= text.length)
        return (struct slice_option_option){};
    if (text.at[pos] == '"') {
        *at = pos + 1;
        return (struct slice_option_option){true, {true, {text.at + start, (uint32_t)(pos - start)}}};
    }
    if (collect) {
        *scratch = (struct builder){};
        put(scratch, (struct slice){text.at + start, (uint32_t)(pos - start)});
    }
    for (;;) {
        if (pos >= text.length)
            return (struct slice_option_option){};
        uint8_t byte = (uint8_t)text.at[pos];
        if (byte == '"') {
            *at = pos + 1;
            return (struct slice_option_option){true, {false}};
        }
        if (byte == '\\') {
            if (pos + 1 >= text.length)
                return (struct slice_option_option){};
            uint8_t esc = (uint8_t)text.at[pos + 1];
            pos += 2;
            uint32_t ch = 0;
            switch (esc) {
            case '"':
            case '\\':
            case '/':
                ch = esc;
                break;
            case 'b':
                ch = 0x08;
                break;
            case 'f':
                ch = 0x0c;
                break;
            case 'n':
                ch = '\n';
                break;
            case 'r':
                ch = '\r';
                break;
            case 't':
                ch = '\t';
                break;
            case 'u': {
                size_t used = 0;
                struct scalar_option decoded = native_props_unicode(text, pos, &used);
                if (!decoded.some)
                    return (struct slice_option_option){};
                pos += used;
                ch = decoded.value;
                break;
            }
            default:
                return (struct slice_option_option){};
            }
            if (collect)
                put_code_point(scratch, ch);
        } else if (byte <= 0x1f) {
            return (struct slice_option_option){};
        } else {
            size_t run = pos;
            pos = value_scan_plain_json_bytes(bytes_of_text(text), run);
            if (collect)
                put(scratch, (struct slice){text.at + run, (uint32_t)(pos - run)});
        }
    }
}
