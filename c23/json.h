// Bounded JSON documents. Responses live outside the action snapshot.
// Strings are unescaped in place, and children are linked in input order.
#ifdef EX_SHEET
enum { JSON_BYTES=4194305, JSON_VALUES=100000, JSON_DEPTH=32 };
#elif defined(EX_FILES) || defined(EX_SHEET_HOST)
enum { JSON_BYTES=1048577, JSON_VALUES=12288, JSON_DEPTH=32 };
#elif defined(EX_FIELDBOOK)
enum { JSON_BYTES=1048577, JSON_VALUES=6208, JSON_DEPTH=32 };
#elif defined(EX_PLAYER)
enum { JSON_BYTES = 1<<20, JSON_VALUES = 6208, JSON_DEPTH = 32 };
#elif defined(EX_CHAT_HISTORY)
enum { JSON_BYTES = 1048577, JSON_VALUES = 53248, JSON_DEPTH = 32 };
#elif defined(EX_PROJECTED_RESPONSE)
enum { JSON_BYTES=EX_PROJECTED_RESPONSE+1, JSON_VALUES=16*EX_SORTED_ROWS, JSON_DEPTH=32 };
#elif defined(EX_RECORD_MAPS)
enum { JSON_BYTES = 65536, JSON_VALUES = 4096, JSON_DEPTH = 32 };
#else
enum { JSON_BYTES = 65536, JSON_VALUES = 1024, JSON_DEPTH = 32 };
#endif
enum { J_NULL, J_STRING, J_NUMBER, J_BOOL, J_OBJECT, J_ARRAY };
typedef struct Json Json;
struct Json {
#ifdef EX_JSON_READER
    // Typed manifests and records distinguish u32 from 1.0 or 1e0.
    unsigned char kind;
    bool u32;
    int count;
#else
    int kind, count;
#endif
    const char *key, *text;
    double number;
    Json *first, *next;
};
typedef struct {
    char bytes[JSON_BYTES];
    Json values[JSON_VALUES];
} Document;
typedef struct {
    char *p;
    Json *values;
    int used, limit;
} JsonReader;

static bool utf8_valid(const char *s, int n) {
    for (int i = 0; i < n; ++i) {
        unsigned c = (unsigned char)s[i];
        if (!c) return false;
        if (c < 128) continue;
        if (c < 194 || c >= 245) return false;
        int need = c < 224 ? 1 : c < 240 ? 2 : 3;
        if (i + need >= n) return false;
        unsigned b = (unsigned char)s[i + 1];
        if ((c == 224 && b < 160) || (c == 237 && b >= 160) ||
            (c == 240 && b < 144) || (c == 244 && b >= 144))
            return false;
        while (need--) if ((s[++i] & 0xc0) != 0x80) return false;
    }
    return true;
}
static void json_space(JsonReader *d) {
    while (*d->p == ' ' || *d->p == '\n' || *d->p == '\t' || *d->p == '\r') ++d->p;
}
static int json_code(JsonReader *d) {
    int value = 0;
    for (int i = 0; i < 4; ++i) {
        int digit = nav_hex(*d->p);
        if (digit < 0) return -1;
        ++d->p;
        value = value * 16 + digit;
    }
    return value;
}
static char *json_string(JsonReader *d) {
    if (*d->p != '"') return NULL;
    char *start = ++d->p, *out = start;
    while (*d->p != '"') {
        if ((unsigned char)*d->p < 32) return NULL;
        if (*d->p != '\\') { *out++ = *d->p++; continue; }
        ++d->p;
        if (!*d->p) return NULL;
        char c = *d->p++;
        if (c == 'u') {
            int u = json_code(d);
            if (u <= 0 || (u >= 0xdc00 && u <= 0xdfff)) return NULL;
            if (u >= 0xd800 && u <= 0xdbff) {
                if (d->p[0] != '\\' || d->p[1] != 'u') return NULL;
                d->p += 2;
                int v = json_code(d);
                if (v < 0xdc00 || v > 0xdfff) return NULL;
                u = 0x10000 + ((u - 0xd800) << 10) + (v - 0xdc00);
            }
            if (u < 128) *out++ = (char)u;
            else {
                int count = u < 2048 ? 2 : u < 65536 ? 3 : 4;
                for (int i = count - 1; i > 0; --i) {
                    out[i] = (char)(128 | (u & 63));
                    u >>= 6;
                }
                out[0] = (char)((count == 2 ? 192 : count == 3 ? 224 : 240) | u);
                out += count;
            }
        } else {
            const char *esc = "\"\\/bfnrt";
            int k = 0;
            while (esc[k] && esc[k] != c) ++k;
            if (!esc[k]) return NULL;
            *out++ = "\"\\/\b\f\n\r\t"[k];
        }
    }
    ++d->p;
    *out = 0;
    return start;
}
static bool json_digit(char c) { return c >= '0' && c <= '9'; }
#ifndef EX_JSON_READER
static bool parse_decimal(const char *s, double *out);
#endif
static bool json_number(JsonReader *d, Json *value) {
    double *result = &value->number;
    char *p = d->p;
    bool negative = *p == '-';
    if (negative) ++p;
    if (!json_digit(*p)) return false;
    double n = 0;
    if (*p == '0') ++p;
    else while (json_digit(*p)) n = n * 10 + (*p++ - '0');
    char *integer_end=p;
    if (*p == '.') {
        ++p;
        if (!json_digit(*p)) return false;
        double unit = .1;
        while (json_digit(*p)) {
            n += (*p++ - '0') * unit;
            unit *= .1;
        }
    }
    if (*p == 'e' || *p == 'E') {
        ++p;
        bool down = *p == '-';
        if (down || *p == '+') ++p;
        if (!json_digit(*p)) return false;
        int exp = 0;
        while (json_digit(*p)) {
            exp = exp * 10 + (*p++ - '0');
            if (exp > 324) return false;
        }
        while (exp--) n = down ? n / 10 : n * 10;
    }
#ifdef EX_JSON_READER
    value->u32 = !negative && p == integer_end && n <= 4294967295.0;
#else
    // Repeated binary rounding of fractions or exponents can change the
    // final digit. Use the same conversion as parseNumber after validating
    // JSON's stricter grammar. Keep common integer fields on the fast path.
    if (p!=integer_end || p-d->p>15) {
        char end=*p;
        *p=0;
        bool ok=parse_decimal(d->p,result);
        *p=end;
        d->p=p;
        return ok;
    }
#endif
    if (!(n <= 1.7976931348623157e308)) return false;
    *result = negative ? -n : n;
    d->p = p;
    return true;
}
static Json *json_value(JsonReader *d, int depth) {
    if (depth > JSON_DEPTH || d->used == d->limit) return NULL;
    json_space(d);
    Json *v = &d->values[d->used++];
    *v = (Json){0};
    if (*d->p == '"') {
        v->kind = J_STRING;
        if (!(v->text = json_string(d))) return NULL;
    } else if (*d->p == '[' || *d->p == '{') {
        bool object = *d->p++ == '{';
        char close = object ? '}' : ']';
        v->kind = object ? J_OBJECT : J_ARRAY;
        json_space(d);
        Json **tail = &v->first;
        if (*d->p != close) for (;;) {
            const char *key = NULL;
            if (object) {
                if (!(key = json_string(d))) return NULL;
                json_space(d);
                if (*d->p != ':') return NULL;
                ++d->p;
            }
            Json *child = json_value(d, depth+1);
            if (!child) return NULL;
            child->key = key;
            *tail = child;
            tail = &child->next;
            ++v->count;
            json_space(d);
            if (*d->p != ',') break;
            ++d->p;
            json_space(d);
        }
        if (*d->p != close) return NULL;
        ++d->p;
    } else if (*d->p == 't' || *d->p == 'f' || *d->p == 'n') {
        v->kind = *d->p == 'n' ? J_NULL : J_BOOL;
        v->number = *d->p == 't';
        const char *word = v->number ? "true" : v->kind == J_NULL ? "null" : "false";
        while (*word) {
            if (*word++ != *d->p) return NULL;
            ++d->p;
        }
    } else {
        v->kind = J_NUMBER;
        if (!json_number(d, v)) return NULL;
    }
    return v;
}
static const Json *json_read_into(char *dst, int capacity, Json *values, int limit,
                                  const char *bytes, int length) {
    if (!bytes || length < 1 || length >= capacity || !utf8_valid(bytes, length)) return NULL;
    if (dst != bytes) for (int j=0;j<length;++j) dst[j]=bytes[j];
    dst[length]=0;
    JsonReader reader={.p=dst,.values=values,.limit=limit};
    Json *root=json_value(&reader,0);
    if (!root) return NULL;
    json_space(&reader);
    return *reader.p ? NULL : root;
}
static const Json *json_read(Document *d, const char *bytes, int length) {
    return json_read_into(d->bytes,JSON_BYTES,d->values,JSON_VALUES,bytes,length);
}
static const Json *json_member(const Json *obj, const char *field) {
    if (obj && obj->kind == J_OBJECT)
        for (const Json *c = obj->first; c; c = c->next)
            if (equal(c->key, field)) return c->kind == J_NULL ? NULL : c;
    return NULL;
}
[[maybe_unused]] static const Json *json_item(const Json *list, int index) {
    if (!list || list->kind != J_ARRAY || index < 0 || index >= list->count) return NULL;
    const Json *child = list->first;
    while (index--) child = child->next;
    return child;
}
[[maybe_unused]] static const Json *json_at(const Json *v,int index) {
    if(v && index<0) index+=v->count;
    return json_item(v,index);
}
[[maybe_unused]] static int json_count(const Json *list) { return list ? list->count : 0; }
[[maybe_unused]] static const char *json_text(const Json *v) { return v && v->text ? v->text : ""; }
[[maybe_unused]] static double json_num(const Json *v) { return v ? v->number : 0; }

#ifndef EX_JSON_READER
// Tagged values can contain records, options and lists. Object fields
// compare by name even when nested constructors used a different order.
[[maybe_unused]] static bool json_equal(const Json *a, const Json *b) {
    if (a == b) return true;
    if (!a || !b || a->kind != b->kind || a->count != b->count) return false;
    if (a->kind == J_STRING) return equal(a->text, b->text);
    if (a->kind == J_NUMBER || a->kind == J_BOOL) return a->number == b->number;
    const Json *other = b->first;
    for (const Json *item = a->first; item; item = item->next) {
        if (a->kind == J_OBJECT) {
            other = b->first;
            while (other && !equal(item->key, other->key)) other = other->next;
        }
        if (!other || !json_equal(item, other)) return false;
        other = other->next;
    }
    return true;
}
[[maybe_unused]] static const List *json_list(List *out, const Json *list) {
#ifdef EX_CHAT_HISTORY
    out->source=list;
    out->count=json_count(list);
    return out;
#else
    const char *items[LIST_ROWS + 1] = {0};
    int count = 0;
    for (const Json *v = list ? list->first : NULL; v && count < LIST_ROWS; v = v->next)
        items[count++] = json_text(v);
    return literal_list(out, items);
#endif
}

#if defined(EX_SURFACE_RECORDS) || defined(EX_WORKER_READS)
// A callback may not publish two values for the same member, including
// when their JSON spellings use different escapes.
static bool unique_reply_keys(const Json *value) {
    for (const Json *item=value->first;item;item=item->next) {
        if (item->key) for (const Json *other=item->next;other;other=other->next)
            if (equal(item->key,other->key)) return false;
        if (!unique_reply_keys(item)) return false;
    }
    return true;
}
#endif

// Checking the declared projection before publishing a response keeps absent
// required fields distinct from a present zero, false or empty string.
typedef struct Schema Schema;
struct Schema {
    const char *name;
    int kind, optional, array;
    const Schema *members;
};
static bool json_shape(const Json *obj, const Schema *fields) {
    if (!obj || obj->kind != J_OBJECT) return false;
    for (const Schema *f = fields; f->name; ++f) {
        const Json *v = json_member(obj, f->name);
        if (!v && f->optional) continue;
        if (!v) return false;
        if (f->array) {
            // An explicitly sized primitive projection can have a larger
            // bound than the ordinary List storage. Depths 1 and 2 keep
            // their usual small-array meaning.
            int limit=f->array>2 ? f->array : EX_ROWS;
            if (v->kind != J_ARRAY || (!f->members && v->count > limit)) return false;
            v = v->first;
        }
        for (; v; v = f->array ? v->next : NULL) {
            // A negative depth marks a list of optional scalar values.
            if (f->array==-1 && v->kind==J_NULL) continue;
            if (f->array==2) {
                if (v->kind!=J_ARRAY || v->count>EX_ROWS) return false;
                for (const Json *item=v->first;item;item=item->next)
                    if (item->kind!=f->kind) return false;
                continue;
            }
            if (v->kind != f->kind) return false;
            if (f->members && !json_shape(v, f->members)) return false;
            if (v->kind == J_STRING) {
                int max = f->array ? LIST_WIDTH : CAP;
                int bytes = 0;
                while (v->text[bytes])
                    if (++bytes >= max) return false;
            }
        }
    }
    return true;
}
#endif
