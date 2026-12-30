// Turns the plan's declarations into the data that format.c and vocabulary.c
// walk: the tables with their fields, the masks of table groups, the
// enumerations, the library's functions and the instructions. The digests are
// those that a plan carries.
//
//   tables format.json collection.json > plan-tables.h
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum json_kind { WORD, STRING, ARRAY, OBJECT };
struct json {
    enum json_kind kind;
    char *text; // a string, or a number, true, false or null
    char *key;  // inside an object
    struct json *first, *next;
};

static const char *input;

[[noreturn]] static void fail(const char *reason, const char *detail) {
    fprintf(stderr, "tables: %s%s\n", reason, detail ? detail : "");
    exit(1);
}
static void skip(void) {
    while (isspace((unsigned char)*input))
        ++input;
}
static void expect(char c) {
    skip();
    if (*input++ != c) fail("malformed JSON", nullptr);
}

static char *string(void) {
    expect('"');
    char *text = malloc(strlen(input) + 1), *out = text;
    while (*input && *input != '"') {
        if (*input == '\\') {
            char c = *++input;
            ++input;
            if (c == 'u') {
                // Only the format's prose has escapes, all in the basic plane.
                char digits[5] = {};
                strncpy(digits, input, 4);
                unsigned code = (unsigned)strtoul(digits, nullptr, 16);
                input += strlen(digits);
                if (code < 0x80)
                    *out++ = (char)code;
                else if (code < 0x800)
                    *out++ = (char)(0xc0 | code >> 6);
                else {
                    *out++ = (char)(0xe0 | code >> 12);
                    *out++ = (char)(0x80 | (code >> 6 & 63));
                }
                if (code >= 0x80) *out++ = (char)(0x80 | (code & 63));
            } else
                *out++ = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
        } else
            *out++ = *input++;
    }
    expect('"');
    *out = 0;
    return realloc(text, (size_t)(out - text) + 1);
}

static struct json *parse(void) {
    struct json *v = calloc(1, sizeof *v), **last = &v->first;
    skip();
    if (*input == '"') {
        v->kind = STRING;
        v->text = string();
    } else if (*input == '[' || *input == '{') {
        char close = *input == '[' ? ']' : '}';
        v->kind = *input == '[' ? ARRAY : OBJECT;
        for (++input, skip(); *input != close; skip()) {
            if (v->first) expect(',');
            char *key = nullptr;
            if (v->kind == OBJECT) {
                skip();
                key = string();
                expect(':');
            }
            *last = parse();
            (*last)->key = key;
            last = &(*last)->next;
        }
        ++input;
    } else {
        const char *start = input;
        while (*input && !strchr(",]} \n\r\t", *input))
            ++input;
        v->text = strndup(start, (size_t)(input - start));
    }
    return v;
}

static struct json *member(const struct json *object, const char *key) {
    for (struct json *v = object->first; v; v = v->next)
        if (v->key && !strcmp(v->key, key)) return v;
    return nullptr;
}
static const char *text(const struct json *object, const char *key) {
    struct json *v = member(object, key);
    if (!v || !v->text) fail("a declaration lacks ", key);
    return v->text;
}
static bool flag(const struct json *object, const char *key) {
    struct json *v = member(object, key);
    return v && v->text && !strcmp(v->text, "true");
}

// SHA-256 (FIPS 180-4).
struct sha {
    uint32_t state[8];
    unsigned char block[64];
    uint64_t length;
};
static uint32_t rotate(uint32_t x, int n) {
    return x >> n | x << (32 - n);
}
static void sha_block(struct sha *h) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64], s[8];
    for (int i = 0; i < 16; ++i)
        w[i] = (uint32_t)h->block[4 * i] << 24 | (uint32_t)h->block[4 * i + 1] << 16
               | (uint32_t)h->block[4 * i + 2] << 8 | h->block[4 * i + 3];
    for (int i = 16; i < 64; ++i)
        w[i] = w[i - 16] + w[i - 7] + (rotate(w[i - 15], 7) ^ rotate(w[i - 15], 18) ^ w[i - 15] >> 3)
               + (rotate(w[i - 2], 17) ^ rotate(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(s, h->state, sizeof s);
    for (int i = 0; i < 64; ++i) {
        uint32_t a = s[7] + (rotate(s[4], 6) ^ rotate(s[4], 11) ^ rotate(s[4], 25))
                     + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
        uint32_t b = (rotate(s[0], 2) ^ rotate(s[0], 13) ^ rotate(s[0], 22))
                     + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        memmove(s + 1, s, 7 * sizeof *s);
        s[4] += a;
        s[0] = a + b;
    }
    for (int i = 0; i < 8; ++i)
        h->state[i] += s[i];
}
static struct sha sha_start(void) {
    return (struct sha){
        {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19},
        {},
        0};
}
static void sha_put(struct sha *h, const void *bytes, size_t size) {
    for (const unsigned char *p = bytes; size--;) {
        h->block[h->length++ % 64] = *p++;
        if (h->length % 64 == 0) sha_block(h);
    }
}
// The first eight bytes, read as a little-endian number.
static uint64_t sha_finish(struct sha *h) {
    uint64_t bits = h->length * 8;
    sha_put(h, "\x80", 1);
    while (h->length % 64 != 56)
        sha_put(h, "", 1);
    for (int i = 56; i >= 0; i -= 8)
        sha_put(h, &(unsigned char){(unsigned char)(bits >> i)}, 1);
    uint64_t out = 0;
    for (int i = 0; i < 8; ++i)
        out |= (uint64_t)(h->state[i / 4] >> (24 - i % 4 * 8) & 255) << 8 * i;
    return out;
}

// The canonical text of a declaration: compact, its keys sorted, and without
// the keys that begin with an underscore.
static int by_key(const void *a, const void *b) {
    return strcmp((*(struct json *const *)a)->key, (*(struct json *const *)b)->key);
}
static void hash_string(struct sha *h, const char *s) {
    sha_put(h, "\"", 1);
    for (; *s; ++s) {
        const char *escape = *s == '"' ? "\\\"" : *s == '\\' ? "\\\\" : *s == '\n' ? "\\n" : nullptr;
        if (escape)
            sha_put(h, escape, 2);
        else
            sha_put(h, s, 1);
    }
    sha_put(h, "\"", 1);
}
static void hash(struct sha *h, const struct json *v, bool (*keep)(const struct json *)) {
    if (v->kind == WORD) sha_put(h, v->text, strlen(v->text));
    if (v->kind == STRING) hash_string(h, v->text);
    if (v->kind != ARRAY && v->kind != OBJECT) return;
    size_t count = 0;
    for (struct json *c = v->first; c; c = c->next)
        ++count;
    struct json **sorted = malloc((count + 1) * sizeof *sorted);
    count = 0;
    for (struct json *c = v->first; c; c = c->next)
        if (!(c->key && c->key[0] == '_') && !(keep && v->key && !keep(c))) sorted[count++] = c;
    if (v->kind == OBJECT) qsort(sorted, count, sizeof *sorted, by_key);
    sha_put(h, v->kind == ARRAY ? "[" : "{", 1);
    for (size_t i = 0; i < count; ++i) {
        if (i) sha_put(h, ",", 1);
        if (v->kind == OBJECT) {
            hash_string(h, sorted[i]->key);
            sha_put(h, ":", 1);
        }
        hash(h, sorted[i], nullptr);
    }
    sha_put(h, v->kind == ARRAY ? "]" : "}", 1);
    free(sorted);
}

// A table or an opcode with an extension is not part of the core format.
static bool is_core(const struct json *declaration) {
    return declaration->kind != OBJECT || !member(declaration, "format_extension");
}
static uint64_t core_digest(const struct json *format) {
    static const char domain[] = "EXACT.PLAN.FORMAT.CORE_ABI.SHA256.V1";
    struct sha h = sha_start();
    sha_put(&h, domain, sizeof domain);
    size_t count = 0;
    struct json *sorted[64];
    for (struct json *c = format->first; c; c = c->next)
        if (c->key[0] != '_') sorted[count++] = c;
    qsort(sorted, count, sizeof *sorted, by_key);
    sha_put(&h, "{", 1);
    for (size_t i = 0; i < count; ++i) {
        if (i) sha_put(&h, ",", 1);
        hash_string(&h, sorted[i]->key);
        sha_put(&h, ":", 1);
        hash(&h, sorted[i], is_core);
    }
    sha_put(&h, "}", 1);
    return sha_finish(&h);
}

// An extension also owns its opcodes and the byte that each one has.
static uint64_t table_digest(const struct json *table, const struct json *opcodes) {
    static const char domain[] = "EXACT.PLAN.TABLE.SHA256.V1";
    struct json copy = *table, list = {.kind = ARRAY, .key = "opcodes"}, **last = &list.first;
    int byte = 0;
    for (struct json *op = opcodes->first; op; op = op->next, ++byte) {
        struct json *owner = member(op, "format_extension");
        if (!owner || strcmp(owner->text, text(table, "name"))) continue;
        struct json *pair = calloc(1, sizeof *pair), *index = calloc(1, sizeof *index),
                    *declared = malloc(sizeof *declared);
        char number[8];
        snprintf(number, sizeof number, "%d", byte);
        *index = (struct json){.kind = WORD, .text = strdup(number), .next = declared};
        *declared = *op;
        declared->next = nullptr;
        *pair = (struct json){.kind = ARRAY, .first = index};
        *last = pair;
        last = &pair->next;
    }
    if (list.first) {
        list.next = copy.first;
        copy.first = &list;
    }
    struct sha h = sha_start();
    sha_put(&h, domain, sizeof domain);
    hash(&h, &copy, nullptr);
    return sha_finish(&h);
}

// FormatTime -> FORMAT_TIME, encodeURIComponent -> ENCODE_URI_COMPONENT.
static const char *upper(const char *name) {
    static char ring[8][64];
    static int turn;
    char *out = ring[turn++ % 8], *start = out;
    for (const char *s = name; *s; ++s) {
        bool word = s > name && isupper((unsigned char)*s)
                    && (!isupper((unsigned char)s[-1]) || islower((unsigned char)s[1])) && s[-1] != '-';
        if (word) *out++ = '_';
        *out++ = *s == '-' ? '_' : (char)toupper((unsigned char)*s);
    }
    *out = 0;
    return start;
}

static int index_of(const struct json *list, const char *name) {
    int i = 0;
    for (struct json *v = list->first; v; v = v->next, ++i) {
        const char *own = v->kind == OBJECT ? text(v, "name") : v->key ? v->key : v->text;
        if (own[0] == '_')
            --i;
        else if (!strcmp(own, name))
            return i;
    }
    fail("an unknown name: ", name);
}

// A lower-case C name: ActivatePolicy -> activate_policy.
static const char *lower(const char *name) {
    char *out = (char *)upper(name);
    for (char *c = out; *c; ++c)
        *c = (char)tolower((unsigned char)*c);
    return out;
}

static struct json *tables, *enums, *opcodes, *calls;

static int length(const struct json *list) {
    int count = 0;
    for (struct json *v = list->first; v; v = v->next)
        ++count;
    return count;
}

struct codec {
    const char *name;
    int width, target;
};
static struct codec codec_of(const char *codec) {
    const char *colon = strchr(codec, ':'), *target = colon ? colon + 1 : "";
    static const struct codec plain[] = {
        {"U8", 1, 0},   {"U16", 2, 0},  {"U32", 4, 0},   {"F64", 8, 0},       {"BOOL", 1, 0},    {"STR", 4, 0},
        {"CODE", 8, 0}, {"BYTES", 8, 0}, {"STRING", 0, 0}, {"SHORT_BYTES", 0, 0}, {"STRINGS", 0, 0}, {"SITES", 0, 0}};
    const char *name = !strcmp(codec, "bytes8")      ? "SHORT_BYTES"
                       : !strcmp(codec, "strings32") ? "STRINGS"
                       : !strcmp(codec, "sites32")   ? "SITES"
                                                     : upper(codec);
    if (!colon) {
        for (size_t i = 0; i < sizeof plain / sizeof *plain; ++i)
            if (!strcmp(name, plain[i].name)) return plain[i];
        fail("an unknown codec: ", codec);
    }
    if (!strcmp(codec, "enum:Stdlib")) return (struct codec){"ENUM", 1, length(calls)};
    if (!strncmp(codec, "enum:", 5)) return (struct codec){"ENUM", 1, length(member(enums, target))};
    int table = index_of(tables, target);
    if (!strncmp(codec, "idx:", 4)) return (struct codec){"INDEX", 4, table};
    if (!strncmp(codec, "opt:", 4)) return (struct codec){"OPTION", 4, table};
    if (!strncmp(codec, "range:", 6)) return (struct codec){"RANGE", 8, table};
    fail("an unknown codec: ", codec);
}

// A field's name in C, where a keyword has a line after it.
static const char *place(const char *name) {
    static const char *const keywords[] = {"default", "switch", "case", "register", "auto", "for", "if", "else", "short", "long", "double", "float", "int", "char", "static", "const", "enum", "struct", "union"};
    static char ring[4][64];
    static int turn;
    for (size_t i = 0; i < sizeof keywords / sizeof *keywords; ++i)
        if (!strcmp(name, keywords[i])) {
            char *out = ring[turn++ % 4];
            snprintf(out, 64, "%s_", name);
            return out;
        }
    return name;
}

static void write_fields(const char *list, const char *type, const struct json *fields, const struct json *more, int operations) {
    printf("static const struct field_layout %s[] = {\n", list);
    for (int part = 0; part < 2; ++part)
        for (struct json *f = part ? more ? more->first : nullptr : fields->first; f; f = f->next) {
            const char *codec = text(f, "codec"), *name = text(f, "name");
            struct codec c = !strcmp(codec, "operation") ? (struct codec){"ENUM", 1, operations} : codec_of(codec);
            printf("    {\"%s\", CODEC_%s, %d, offsetof(struct %s, %s)},\n", name, c.name, c.target, type, place(name));
        }
    puts("};");
}

// The tables that `chosen` takes, as a number of 128 bits.
static void write_mask(const char *name, bool (*chosen)(const struct json *, const char *), const char *detail) {
    unsigned long long low = 0, high = 0;
    int i = 0;
    for (struct json *t = tables->first; t; t = t->next, ++i)
        if (chosen(t, detail)) *(i < 64 ? &low : &high) |= 1ull << i % 64;
    printf("const unsigned __int128 %s = (unsigned __int128)0x%016llx << 64 | 0x%016llx;\n", name, high, low);
}
static bool every(const struct json *table, const char *key) {
    (void)table, (void)key;
    return true;
}
static bool flagged(const struct json *table, const char *key) {
    return flag(table, key);
}
static bool component(const struct json *table, const char *key) {
    (void)key;
    return flag(table, "component_extension") && !flag(table, "component_frames_extension");
}
// Admitted by every product: a core table, or an optional one of no group.
static bool base(const struct json *table, const char *key) {
    (void)key;
    static const char *const groups[] = {"component_extension", "paginated_extension", "failure_extension",
                                         "refusal_extension",   "live_extension",      "timeout_extension",
                                         "timer_extension",     "default_extension",   "function_extension"};
    for (size_t i = 0; i < sizeof groups / sizeof *groups; ++i)
        if (flag(table, groups[i])) return false;
    return true;
}
static bool describes_types(const struct json *table, const char *key) {
    (void)key;
    const char *name = text(table, "name");
    return !strcmp(name, "types") || !strcmp(name, "fields") || !strcmp(name, "sources") || !strcmp(name, "source_params")
           || flag(table, "default_extension");
}

static void write_sizes(const char *name, const char *type, const int *values, int count) {
    printf("const struct %s_list %s = {(%s[]){", type, name, !strcmp(type, "size") ? "size_t" : type);
    for (int i = 0; i < count; ++i)
        printf("%s%d", i ? ", " : "", values[i]);
    printf("}, %d, %d};\n", count, count);
}

// Where each block of an envelope is among the settings and the envelope inside.
static void write_order(const char *name, const struct json *frame, const char *first) {
    int order[2], count = 0;
    for (struct json *block = frame->first->next; block; block = block->next)
        order[count++] = !strcmp(block->text, first) ? 0 : 1;
    write_sizes(name, "size", order, count);
}

static void quoted(const char *s) {
    putchar('"');
    for (; *s; ++s) {
        if (*s == '"' || *s == '\\') putchar('\\');
        putchar(*s);
    }
    putchar('"');
}

static void write_layouts(const struct json *format, const struct json *collection) {
    write_fields("header_layouts", "plan", member(format, "header"), nullptr, 0);
    for (struct json *t = tables->first; t; t = t->next) {
        char list[80], type[80];
        snprintf(list, sizeof list, "%s_fields", text(t, "name"));
        snprintf(type, sizeof type, "%s_row", text(t, "name"));
        if (member(t, "fields")->first) write_fields(list, type, member(t, "fields"), nullptr, 0);
    }
    puts("static const struct table_layout table_layouts[] = {");
    for (struct json *t = tables->first; t; t = t->next) {
        const char *name = text(t, "name");
        int width = 0, count = 0;
        for (struct json *f = member(t, "fields")->first; f; f = f->next, ++count)
            width += codec_of(text(f, "codec")).width;
        bool optional = flag(t, "format_extension");
        printf("    {\"%s\", 0x%016llx, %s%s, %d, %d, %s, offsetof(struct plan, %s), sizeof(struct %s_row)},\n", name,
               (unsigned long long)(optional ? table_digest(t, opcodes) : 0), count ? name : "nullptr", count ? "_fields" : "",
               count, width, optional ? "true" : "false", place(name), name);
    }
    puts("};\nstatic const struct opcode_layout opcode_layouts[] = {");
    for (struct json *op = opcodes->first; op; op = op->next) {
        struct json *owner = member(op, "format_extension"), *operands = member(op, "operands");
        printf("    {\"%s\", %s, %d, {", text(op, "name"), owner && !strcmp(owner->text, "resource_pages") ? "true" : "false",
               length(operands));
        for (struct json *o = operands->first; o; o = o->next) {
            struct codec c = codec_of(o->text);
            const char *colon = strchr(o->text, ':');
            printf("{CODEC_%s, %d, \"%s\"}%s", c.name, c.target, colon ? colon + 1 : "", o->next ? ", " : "");
        }
        puts("}},");
    }
    puts("};");
    write_mask("ALL_MASK", every, nullptr);
    write_mask("BASE_MASK", base, nullptr);
    write_mask("PLAN_BASE_TABLES", base, nullptr);
    write_mask("PLAN_SCHEMA_TABLES", describes_types, nullptr);
    write_mask("OPTIONAL_MASK", flagged, "format_extension");
    write_mask("COMPONENT_MASK", component, nullptr);
    write_mask("FRAMES_MASK", flagged, "component_frames_extension");
    write_mask("PAGINATED_MASK", flagged, "paginated_extension");
    write_mask("FAILURE_MASK", flagged, "failure_extension");
    write_mask("REFUSAL_MASK", flagged, "refusal_extension");
    write_mask("LIVE_MASK", flagged, "live_extension");
    write_mask("TIMEOUT_MASK", flagged, "timeout_extension");
    write_mask("TIMER_MASK", flagged, "timer_extension");
    write_mask("DEFAULT_MASK", flagged, "default_extension");
    write_mask("FUNCTION_MASK", flagged, "function_extension");

    // The envelope of a collection: its own records, and what its body reader steps over.
    write_fields("declaration_fields", "collection_declaration", member(collection, "declaration"), nullptr, 0);
    write_fields("site_fields", "write_site", member(collection, "site"), nullptr, length(member(collection, "operations")));
    write_fields("served_fields", "served_part", member(collection, "served_part"), member(collection, "served_extended_part"), 0);
    write_fields("origin_order_fields", "origin_order", member(collection, "origin_order"), nullptr, 0);
    write_fields("paging_fields", "paging", member(collection, "served_paged_part"), nullptr, 0);
    write_fields("account_fields", "account_partition", member(collection, "account_origin_part"), nullptr, 0);
    printf("enum { SERVED_FIELDS = %d, OPERATIONS = %d };\n", length(member(collection, "served_part")), length(member(collection, "operations")));
    int values[256], count = 0;
    for (struct json *t = tables->first; t; t = t->next) {
        values[count] = 0;
        for (struct json *f = member(t, "fields")->first; f; f = f->next)
            values[count] += codec_of(text(f, "codec")).width;
        ++count;
    }
    write_sizes("ROW_WIDTHS", "size", values, count);
    count = 0;
    for (struct json *f = member(format, "header")->first->next; f; f = f->next)
        values[count++] = !strcmp(text(f, "codec"), "string");
    write_sizes("OPT_HEADER_STRINGS", "bool", values, count);
    count = 0;
    int bit = 0;
    for (struct json *f = member(format, "header")->first->next; f; f = f->next, ++bit)
        if (!strcmp(text(f, "codec"), "opt:slots")) values[count++] = bit;
    write_sizes("HEADER_SLOT_BITS", "size", values, count);
    write_order("PAGED_BLOCK_ORDER", member(collection, "served_paged_frame"), "settings:bytes32");
    write_order("ACCOUNT_BLOCK_ORDER", member(collection, "account_origin_frame"), "settings:bytes32");
    const char *magic = text(collection, "magic");
    printf("const struct u8_x4 *const COLLECTION_MAGIC = &(const struct u8_x4){{'%c', '%c', '%c', '%c'}};\n", magic[0], magic[1], magic[2], magic[3]);
}

// The accessors of rows and ranges, by the table's name and a row's.
static void write_rows(void) {
    for (struct json *t = tables->first; t; t = t->next) {
        const char *name = text(t, "name");
        int size = (int)strlen(name);
        // A node and a binding are given by value.
        if (strcmp(name, "nodes") && strcmp(name, "bindings"))
            printf("ROW(%s, %.*s)\n", name, name[size - 1] == 's' ? size - 1 : size, name);
        bool ranged = false;
        for (struct json *u = tables->first; u; u = u->next)
            for (struct json *f = member(u, "fields")->first; f; f = f->next)
                ranged |= !strncmp(text(f, "codec"), "range:", 6) && !strcmp(text(f, "codec") + 6, name);
        if (ranged) printf("RANGE(%s)\n", name);
    }
}

static const char *parameter(const char *spelling) {
    size_t size = strlen(spelling);
    static const char *const known[][2] = {{"bool", "BOOL"},       {"number | string", "NUMBER_OR_STRING"},
                                           {"Router", "ROUTER"},   {"Entry", "ENTRY"},
                                           {"list<number>", "NUMBERS"}, {"list<string>", "STRINGS"}};
    for (size_t i = 0; i < sizeof known / sizeof *known; ++i)
        if (!strcmp(spelling, known[i][0])) return known[i][1];
    if (!strcmp(spelling, "string") || spelling[size - 1] == '"') return "STRING";
    if (spelling[0] == '"') return "NUMBER_OR_STRING";
    if (!strcmp(spelling, "number") || strstr(spelling, "..=")) return "NUMBER";
    return nullptr;
}
static const char *result(const char *spelling) {
    static const char *const known[][2] = {
        {"bool", "BOOL"},         {"number", "NUMBER"},           {"string", "STRING"},
        {"Router", "ROUTER"},     {"Entry", "ENTRY"},             {"list<Entry>", "ENTRIES"},
        {"list<Grapheme>", "GRAPHEMES"}, {"list<number>", "NUMBERS"},    {"list<string>", "STRINGS"},
        {"option<number>", "NUMBER_OPTION"}, {"option<string>", "STRING_OPTION"}};
    for (size_t i = 0; i < sizeof known / sizeof *known; ++i)
        if (!strcmp(spelling, known[i][0])) return known[i][1];
    return nullptr;
}

// An enumeration's names, and the list of its values.
static void write_enumeration(const char *type, const struct json *values) {
    printf("ENUMERATION(%s", type);
    for (struct json *v = values->first; v; v = v->next)
        printf(", \"%s\"", v->kind == OBJECT ? text(v, "name") : v->text);
    printf(")\nconst struct %s_list ", type);
    for (const char *c = type; *c; ++c)
        putchar(toupper((unsigned char)*c));
    printf("_ALL = {(enum %s[]){", type);
    int count = length(values);
    for (int i = 0; i < count; ++i)
        printf("%s%d", i ? ", " : "", i);
    printf("}, %d, %d};\n", count, count);
}

static void write_vocabulary(void) {
    for (struct json *e = enums->first; e; e = e->next)
        if (e->key[0] != '_')
            write_enumeration(!strcmp(e->key, "MutationMode") ? "generated_mutation_mode" : lower(e->key), e);
    write_enumeration("stdlib", calls);
    write_enumeration("opcode", opcodes);
    puts("static const struct instruction_layout instruction_layouts[] = {");
    for (struct json *op = opcodes->first; op; op = op->next) {
        struct json *owner = member(op, "format_extension"), *operands = member(op, "operands");
        printf("    {%s, %d, (struct generated_operand[]){", owner && !strcmp(owner->text, "resource_pages") ? "true" : "false", length(operands));
        for (struct json *o = operands->first; o; o = o->next) {
            const char *colon = strchr(o->text, ':');
            printf("{.kind = GENERATED_OPERAND_%.*s", colon ? (int)(colon - o->text) : (int)strlen(o->text), upper(o->text));
            if (colon) printf(", .%s = TEXT(\"%s\")", o->text[0] == 'e' ? "enum_" : "idx", colon + 1);
            printf("}%s", o->next ? ", " : "");
        }
        puts("}},");
    }
    puts("};\nstatic const struct call_layout call_layouts[] = {");
    for (struct json *c = calls->first; c; c = c->next) {
        struct json *params = member(c, "params"), *defaults = member(c, "optional");
        const char *supplied = flag(c, "locale") ? "LOCALE" : flag(c, "platform") ? "PLATFORM" : flag(c, "page") ? "PAGE" : "NOTHING";
        printf("    {%d, SUPPLIES_%s, ", length(params), supplied);
        if (params->first) {
            printf("(struct slice[]){");
            for (struct json *p = params->first; p; p = p->next) {
                printf("TEXT(");
                quoted(p->text);
                printf(")%s", p->next ? ", " : "");
            }
            printf("}, ");
        } else
            printf("nullptr, ");
        printf("TEXT(");
        quoted(text(c, "returns"));
        printf("), ");
        if (defaults && defaults->first) {
            printf("%d, (struct stdlib_default[]){", length(defaults));
            for (struct json *d = defaults->first; d; d = d->next)
                if (!strcmp(d->text, "Number.MAX_VALUE"))
                    printf("{.kind = STDLIB_DEFAULT_NUMBER, .number = DBL_MAX}%s", d->next ? ", " : "");
                else
                    printf("{.kind = STDLIB_DEFAULT_STR, .str = TEXT(%s)}%s", d->text, d->next ? ", " : "");
            printf("}, ");
        } else
            printf("0, nullptr, ");
        // A result that the arguments' kinds alone decide.
        const char *fixed = result(text(c, "returns"));
        for (struct json *p = params->first; p; p = p->next)
            if (!parameter(p->text)) fixed = nullptr;
        printf("GIVES_%s", fixed ? fixed : "NOTHING_FIXED");
        if (fixed && params->first) {
            printf(", {");
            for (struct json *p = params->first; p; p = p->next)
                printf("TAKES_%s%s", parameter(p->text), p->next ? ", " : "");
            printf("}");
        }
        puts("},");
    }
    puts("};");
    for (struct json *t = tables->first; t; t = t->next) {
        struct json *styles = member(t, "styles");
        if (!styles) continue;
        printf("const struct slice_list GENERATED_DATE_STYLES = {(struct slice[]){");
        for (struct json *s = styles->first; s; s = s->next)
            printf("TEXT(\"%s\")%s", s->text, s->next ? ", " : "");
        printf("}, %d, %d};\n", length(styles), length(styles));
    }
}

static struct json *read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) fail("cannot read ", path);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    char *bytes = calloc(1, (size_t)size + 1);
    if (fread(bytes, 1, (size_t)size, file) != (size_t)size) fail("cannot read ", path);
    fclose(file);
    input = bytes;
    return parse();
}

// The styles of an optional table extend a literal choice of `formatDate`.
static void extend_dates(void) {
    for (struct json *t = tables->first; t; t = t->next) {
        struct json *styles = member(t, "styles");
        if (!styles) continue;
        struct json *call = calls->first;
        while (strcmp(text(call, "name"), "formatDate"))
            call = call->next;
        struct json *param = member(call, "params")->first->next->next;
        for (struct json *s = styles->first; s; s = s->next) {
            size_t size = strlen(param->text) + strlen(s->text) + 6;
            char *longer = malloc(size);
            snprintf(longer, size, "%s | \"%s\"", param->text, s->text);
            param->text = longer;
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 3) fail("usage: tables format.json collection.json", nullptr);
    struct json *format = read_file(argv[1]), *collection = read_file(argv[2]);
    tables = member(format, "tables"), enums = member(format, "enums");
    opcodes = member(format, "opcodes"), calls = member(format, "stdlib");
    puts("// Generated by plan/tables.c from plan/tables. Do not edit.");
    puts("#ifdef PLAN_LAYOUTS");
    printf("static_assert(FORMAT_DIGEST == 0x%016llx && FORMAT_VERSION == %s);\n", (unsigned long long)core_digest(format), text(format, "formatVersion"));
    write_layouts(format, collection);
    puts("const struct u8_x4 *const GENERATED_MAGIC = &(const struct u8_x4){{'E', 'X', 'P', 'L'}};");
    puts("#endif\n#ifdef ROW");
    write_rows();
    puts("#endif\n#ifdef ENUMERATION");
    extend_dates();
    write_vocabulary();
    puts("#endif");
    return ferror(stdout) ? 1 : 0;
}
