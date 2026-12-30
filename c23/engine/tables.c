// Turns the plan's declarative format into C. It reads plan/tables/format.json
// and writes the table ids, the enumerations, the row accessors and the layouts
// that the loader validates, each part under its own macro. The digests are
// those that a plan carries.
//
//   tables format.json > plan-tables.h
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

struct codec {
    const char *name, *type, *read;
    int width, target;
};
static struct codec codec_of(const char *codec, const struct json *format) {
    const char *colon = strchr(codec, ':'), *target = colon ? colon + 1 : "";
    static const struct codec plain[] = {{"U8", "uint8_t", "row[%d]", 1, 0},
                                         {"U16", "uint16_t", "read_u16(row + %d)", 2, 0},
                                         {"U32", "uint32_t", "read_u32(row + %d)", 4, 0},
                                         {"I32", "int32_t", "(int32_t)read_u32(row + %d)", 4, 0},
                                         {"F64", "double", "read_f64(row + %d)", 8, 0},
                                         {"BOOL", "bool", "row[%d]", 1, 0},
                                         {"STR", "uint32_t", "read_u32(row + %d)", 4, 0},
                                         {"CODE", "struct range", "read_range(row + %d)", 8, 0},
                                         {"BYTES", "struct range", "read_range(row + %d)", 8, 0}};
    if (!colon) {
        for (size_t i = 0; i < sizeof plain / sizeof *plain; ++i)
            if (!strcmp(upper(codec), plain[i].name)) return plain[i];
        fail("an unknown codec: ", codec);
    }
    if (!strncmp(codec, "enum:", 5)) {
        struct json *enums = member(format, "enums");
        int count = 0;
        for (struct json *v = member(enums, target)->first; v; v = v->next)
            ++count;
        return (struct codec){"ENUM", "uint8_t", "row[%d]", 1, count};
    }
    int table = index_of(member(format, "tables"), target);
    if (!strncmp(codec, "idx:", 4))
        return (struct codec){"INDEX", "uint32_t", "read_u32(row + %d)", 4, table};
    if (!strncmp(codec, "opt:", 4))
        return (struct codec){"OPTION", "uint32_t", "read_u32(row + %d)", 4, table};
    if (!strncmp(codec, "range:", 6))
        return (struct codec){"RANGE", "struct range", "read_range(row + %d)", 8, table};
    fail("an unknown codec: ", codec);
}

int main(int argc, char **argv) {
    if (argc != 2) fail("usage: tables format.json", nullptr);
    FILE *file = fopen(argv[1], "rb");
    if (!file) fail("cannot read ", argv[1]);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    char *bytes = calloc(1, (size_t)size + 1);
    if (fread(bytes, 1, (size_t)size, file) != (size_t)size) fail("cannot read ", argv[1]);
    input = bytes;
    struct json *format = parse(), *tables = member(format, "tables"), *enums = member(format, "enums"),
                *opcodes = member(format, "opcodes"), *calls = member(format, "stdlib");

    puts("// Generated by engine/tables.c from plan/tables/format.json. Do not edit.");
    puts("#ifndef PLAN_NAMES\n#define PLAN_NAMES");
    printf("enum : uint64_t { FORMAT_DIGEST = 0x%016llx };\n", (unsigned long long)core_digest(format));
    printf("enum { FORMAT_VERSION = %s };\n", text(format, "formatVersion"));

    puts("enum table : uint8_t {");
    for (struct json *t = tables->first; t; t = t->next)
        printf("    TABLE_%s,\n", upper(text(t, "name")));
    puts("    TABLE_COUNT\n};");
    for (struct json *e = enums->first; e; e = e->next) {
        if (e->key[0] == '_') continue;
        printf("enum : uint8_t {");
        for (struct json *v = e->first; v; v = v->next)
            printf(" %s_%s,", upper(e->key), upper(v->text));
        printf(" %s_COUNT };\n", upper(e->key));
    }
    puts("enum opcode : uint8_t {");
    for (struct json *op = opcodes->first; op; op = op->next)
        printf("    OP_%s,\n", upper(text(op, "name")));
    puts("    OPCODE_COUNT\n};\nenum library_call : uint8_t {");
    for (struct json *c = calls->first; c; c = c->next)
        printf("    CALL_%s,\n", upper(text(c, "name")));
    puts("    CALL_COUNT\n};");
    printf("static const char *const call_names[] = {");
    for (struct json *c = calls->first; c; c = c->next)
        printf("%s\"%s\"", c == calls->first ? "" : ", ", text(c, "name"));
    puts("};\n#endif\n\n#ifdef PLAN_ROWS");

    for (struct json *t = tables->first; t; t = t->next) {
        const char *name = text(t, "name");
        int offset = 0;
        for (struct json *f = member(t, "fields")->first; f; f = f->next)
            offset += codec_of(text(f, "codec"), format).width;
        int width = offset;
        offset = 0;
        for (struct json *f = member(t, "fields")->first; f; f = f->next) {
            struct codec c = codec_of(text(f, "codec"), format);
            printf("static inline %s %s_%s(const struct plan *p, uint32_t i) {\n", c.type, name,
                   text(f, "name"));
            printf("    const uint8_t *row = p->rows[TABLE_%s] + (size_t)i * %d;\n    return ", upper(name),
                   width);
            printf(c.read, offset);
            puts(";\n}");
            offset += c.width;
        }
    }

    puts("#endif\n\n#ifdef PLAN_LAYOUTS");
    puts("static const struct field_layout field_layouts[] = {");
    int fields = 0;
    for (struct json *t = tables->first; t; t = t->next) {
        int offset = 0;
        for (struct json *f = member(t, "fields")->first; f; f = f->next, ++fields) {
            struct codec c = codec_of(text(f, "codec"), format);
            printf("    {\"%s\", CODEC_%s, %d, %d},\n", text(f, "name"), c.name, offset, c.target);
            offset += c.width;
        }
    }
    puts("};\nstatic const struct table_layout table_layouts[] = {");
    fields = 0;
    for (struct json *t = tables->first; t; t = t->next) {
        int width = 0, count = 0;
        for (struct json *f = member(t, "fields")->first; f; f = f->next, ++count)
            width += codec_of(text(f, "codec"), format).width;
        bool optional = flag(t, "format_extension");
        printf("    {\"%s\", 0x%016llx, %d, %d, %d, %s},\n", text(t, "name"),
               (unsigned long long)(optional ? table_digest(t, opcodes) : 0), fields, count, width,
               optional ? "true" : "false");
        fields += count;
    }
    puts("};\nstatic const struct operand_layout operand_layouts[][3] = {");
    for (struct json *op = opcodes->first; op; op = op->next) {
        printf("    [OP_%s] = {", upper(text(op, "name")));
        for (struct json *o = member(op, "operands")->first; o; o = o->next) {
            // The library is an enumeration of its own.
            bool library = !strcmp(o->text, "enum:Stdlib");
            struct codec c = library ? (struct codec){"ENUM", "", "", 1, 0} : codec_of(o->text, format);
            if (library)
                for (struct json *v = calls->first; v; v = v->next)
                    ++c.target;
            printf("{CODEC_%s, %d}, ", c.name, c.target);
        }
        puts("},");
    }
    puts("};\n#endif");
    return ferror(stdout) ? 1 : 0;
}
