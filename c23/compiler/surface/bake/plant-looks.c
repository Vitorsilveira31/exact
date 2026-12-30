// game/scene-text/src/{lex,parse,value,bake}.rs for Plant Life's look rows
#define _POSIX_C_SOURCE 200809L
#include "../plant-life/look-codec.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { WORD = 256, ROWS_HELD = 1 << 28 };

struct source {
    const char *path;
    const char *at;
    size_t line;
    unsigned depth;
};

struct row {
    uint64_t type, key;
    char *spelling;
    struct hosted_section value;
};

struct table {
    struct row *rows;
    size_t count, capacity, held;
    unsigned declared;
    uint8_t required;
};

[[noreturn]] static void fail(const struct source *s, const char *reason, ...) {
    if (s)
        fprintf(stderr, "%s:%zu: ", s->path, s->line);
    va_list args;
    va_start(args, reason);
    vfprintf(stderr, reason, args);
    va_end(args);
    fputc('\n', stderr);
    exit(1);
}

[[noreturn]] static void io_error(const char *path) {
    perror(path);
    exit(2);
}

static void *grow(void *items, size_t count, size_t size) {
    if (count > SIZE_MAX / size)
        fail(nullptr, "Too many look rows");
    void *out = realloc(items, count * size);
    if (!out)
        io_error("realloc");
    return out;
}

// A newline ends a row only outside its brackets.
static char peek(struct source *s) {
    for (;;) {
        while (*s->at == ' ' || *s->at == '\r')
            ++s->at;
        if (s->at[0] == '/' && s->at[1] == '/')
            s->at += strcspn(s->at, "\n");
        if (*s->at != '\n' || !s->depth)
            return *s->at;
        ++s->at;
        ++s->line;
    }
}

static bool take(struct source *s, char c) {
    if (peek(s) != c)
        return false;
    ++s->at;
    if (c == '{' || c == '[')
        ++s->depth;
    if (c == '}' || c == ']')
        --s->depth;
    return true;
}

static void expect(struct source *s, char c) {
    if (!take(s, c))
        fail(s, "Expected '%c'", c);
}

static void word(struct source *s, char out[WORD + 1]) {
    unsigned char c = (unsigned char)peek(s);
    if (!isalnum(c) && c != '_')
        fail(s, "Expected a name, key or number");
    const char *start = s->at;
    bool number = isdigit(c);
    while ((c = (unsigned char)*s->at)) {
        bool sign = number && s->at > start && (c == '+' || c == '-')
            && (s->at[-1] == 'e' || s->at[-1] == 'E') && isdigit((unsigned char)s->at[1]);
        if (!isalnum(c) && c != '_' && c != '.' && !sign)
            break;
        if (s->at - start == WORD)
            fail(s, "A word exceeds %d bytes", WORD);
        ++s->at;
    }
    size_t n = s->at - start;
    memcpy(out, start, n);
    out[n] = 0;
}

static void keyword(struct source *s, const char *expected) {
    char text[WORD + 1];
    word(s, text);
    if (strcmp(text, expected))
        fail(s, "Expected '%s', found '%s'", expected, text);
}

static bool key_valid(const char *text) {
    for (unsigned part = 0; part < 16; ++part) {
        if (!*text || *text == '.')
            return false;
        bool numeric = isdigit((unsigned char)*text);
        while (*text && *text != '.') {
            unsigned char c = (unsigned char)*text++;
            if (numeric ? !isdigit(c) : !isalnum(c) && c != '_')
                return false;
        }
        if (!*text)
            return true;
        ++text;
    }
    return false;
}

static const char *digits(struct source *s, const char *at) {
    if (!isdigit((unsigned char)*at))
        fail(s, "Expected decimal digits");
    do {
        ++at;
        if (*at == '_') {
            if (!isdigit((unsigned char)at[1]))
                fail(s, "Place '_' only between digits");
            ++at;
        }
    } while (isdigit((unsigned char)*at));
    return at;
}

static float decimal(struct source *s) {
    bool negative = take(s, '-');
    char text[WORD + 1];
    word(s, text);
    const char *end = digits(s, text);
    if (*end == '.')
        end = digits(s, end + 1);
    if (*end == 'E' || *end == 'e') {
        ++end;
        if (*end == '+' || *end == '-')
            ++end;
        end = digits(s, end);
    }
    if (*end)
        fail(s, "'%s' is not a decimal", text);
    char *to = text;
    for (const char *from = text; *from; ++from)
        if (*from != '_')
            *to++ = *from;
    *to = 0;
    float value = strtof(text, nullptr);
    if (!isfinite(value))
        fail(s, "'%s' is outside the range of f32", text);
    return negative ? -value : value;
}

static void record(struct source *s, struct look_record fields, uint8_t *at);

static void value(struct source *s, enum look_value kind, void *dest) {
    char name[WORD + 1];
    switch (kind) {
    case LOOK_FLOAT:
        *(float *)dest = decimal(s);
        break;
    case LOOK_TRIPLE:
        expect(s, '[');
        for (unsigned j = 0; j < 3; ++j) {
            if (j)
                expect(s, ',');
            ((float *)dest)[j] = decimal(s);
        }
        take(s, ',');
        expect(s, ']');
        break;
    case LOOK_FLAG:
        word(s, name);
        if (strcmp(name, "true") && strcmp(name, "false"))
            fail(s, "Expected true or false");
        *(bool *)dest = !strcmp(name, "true");
        break;
    case LOOK_CURVE:
        word(s, name);
        if (!strcmp(name, "None"))
            *(enum plant_tone_curve *)dest = PLANT_TONE_NONE;
        else if (!strcmp(name, "Reinhard"))
            *(enum plant_tone_curve *)dest = PLANT_TONE_REINHARD;
        else if (!strcmp(name, "Filmic"))
            *(enum plant_tone_curve *)dest = PLANT_TONE_FILMIC;
        else
            fail(s, "Expected None, Reinhard or Filmic");
        break;
    case LOOK_BLOOM:
        record(s, bloom_record, dest);
        break;
    }
}

static void record(struct source *s, struct look_record fields, uint8_t *at) {
    uint32_t seen = 0;
    expect(s, '{');
    while (!take(s, '}')) {
        char name[WORD + 1];
        word(s, name);
        unsigned i = 0;
        while (i < fields.count && strcmp(name, fields.fields[i].name))
            ++i;
        if (i == fields.count)
            fail(s, "Unknown field '%s'", name);
        if (seen & (1u << i))
            fail(s, "Field '%s' appears twice", name);
        seen |= 1u << i;
        expect(s, ':');
        value(s, fields.fields[i].kind, at + fields.fields[i].offset);
        if (peek(s) != '}')
            expect(s, ',');
    }
    for (unsigned i = 0; i < fields.count; ++i)
        if (!(seen & (1u << i)))
            fail(s, "Missing field '%s'", fields.fields[i].name);
}

static const struct look_type *header(struct source *s, struct table *t) {
    keyword(s, "looks");
    keyword(s, "of");
    char name[WORD + 1];
    word(s, name);
    if (!strcmp(name, "exact_game_plant_life")) {
        expect(s, ':');
        expect(s, ':');
        keyword(s, "tuning");
        strcpy(name, "tuning");
    }
    if (!strcmp(name, "tuning")) {
        expect(s, ':');
        expect(s, ':');
        word(s, name);
    }
    for (unsigned i = 0; i < sizeof look_types / sizeof *look_types; ++i) {
        if (strcmp(name, look_types[i].name))
            continue;
        if (t->declared & (1u << i))
            fail(s, "Second declaration of 'looks of %s'", name);
        t->declared |= 1u << i;
        return &look_types[i];
    }
    fail(s, "Unknown Plant Life look type '%s'", name);
}

static void add_row(struct source *s, struct table *t, const struct look_type *type) {
    char key[WORD + 1];
    word(s, key);
    if (!key_valid(key))
        fail(s, "Invalid key '%s'", key);
    struct plant_tuning temporary = {};
    uint8_t *at = (uint8_t *)&temporary + type->keys[0].offset;
    record(s, type->record, at);
    uint8_t bytes[sizeof temporary];
    struct codec c = {.write = bytes, .size = sizeof bytes};
    look_fields(&c, type->record, at);
    if (c.failed || c.at > ROWS_HELD - t->held)
        fail(s, "Look rows exceed %d bytes", ROWS_HELD);
    t->held += c.at;
    if (t->count == t->capacity) {
        t->capacity = t->count ? t->count * 2 : 8;
        t->rows = grow(t->rows, t->capacity, sizeof *t->rows);
    }
    uint8_t *encoded = grow(nullptr, 1, c.at);
    memcpy(encoded, bytes, c.at);
    char *name = strdup(key);
    if (!name)
        io_error("strdup");
    t->rows[t->count++] = (struct row){name_id(type->name), name_id(key), name, {encoded, c.at}};
    for (unsigned i = 0; i < 4 && type->keys[i].name; ++i)
        if (!strcmp(type->keys[i].name, name))
            t->required |= type->keys[i].bit;
}

static void parse(struct table *t, const char *path, const char *text) {
    struct source s = {.path = path, .at = text, .line = 1};
    const struct look_type *type = nullptr;
    while (*s.at) {
        const char *start = s.at;
        char first = peek(&s);
        if (!first)
            break;
        if (first != '\n') {
            if (s.at == start)
                type = header(&s, t);
            else if (type && s.at - start == 2)
                add_row(&s, t, type);
            else
                fail(&s, "Indent look rows by two spaces");
        }
        if (peek(&s) && !take(&s, '\n'))
            fail(&s, "Expected the end of a line");
        ++s.line;
    }
}

static void read_scene(struct table *t, const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file || fseek(file, 0, SEEK_END))
        io_error(path);
    long length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET))
        io_error(path);
    char *text = grow(nullptr, (size_t)length + 1, 1);
    if (fread(text, 1, length, file) != (size_t)length || fclose(file))
        io_error(path);
    if (memchr(text, 0, length))
        fail(nullptr, "%s contains a zero byte", path);
    text[length] = 0;
    parse(t, path, text);
    free(text);
}

static int compare(const void *left, const void *right) {
    const struct row *a = left;
    const struct row *b = right;
    if (a->type != b->type)
        return a->type < b->type ? -1 : 1;
    return (a->key > b->key) - (a->key < b->key);
}

static void read_directory(struct table *t, const char *path) {
    DIR *dir = opendir(path);
    if (!dir)
        io_error(path);
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno)
                io_error(path);
            break;
        }
        const char *dot = strrchr(entry->d_name, '.');
        if (!dot || dot == entry->d_name || strcmp(dot, ".scene"))
            continue;
        size_t capacity = strlen(path) + strlen(entry->d_name) + 2;
        char *name = grow(nullptr, capacity, 1);
        snprintf(name, capacity, "%s/%s", path, entry->d_name);
        read_scene(t, name);
        free(name);
    }
    if (closedir(dir))
        io_error(path);
    for (size_t i = 0; i < sizeof look_types / sizeof *look_types; ++i) {
        const struct look_type *type = &look_types[i];
        for (unsigned j = 0; j < 4 && type->keys[j].name; ++j)
            if (!(type->keys[j].bit & t->required))
                fail(nullptr, "%s: missing '%s' in 'looks of %s'", path, type->keys[j].name, type->name);
    }
    qsort(t->rows, t->count, sizeof *t->rows, compare);
    for (size_t i = 1; i < t->count; ++i)
        if (!compare(&t->rows[i - 1], &t->rows[i]))
            fail(nullptr, "%s: keys '%s' and '%s' have the same identity",
                 path, t->rows[i - 1].spelling, t->rows[i].spelling);
}

static void encode(struct codec *c, const struct table *t) {
    bits(c, EXACT_PLANT_LOOK_DESCRIPTION, 8);
    bits(c, 0, 8);
    bits(c, t->count, 4);
    for (size_t i = 0; i < t->count; ++i) {
        struct row row = t->rows[i];
        bits(c, row.type, 8);
        bits(c, row.key, 8);
        section(c, &row.value);
        struct hosted_section name = {(const uint8_t *)row.spelling, strlen(row.spelling)};
        section(c, &name);
    }
    if (c->failed)
        fail(nullptr, "The look part is too large");
}

static void publish(const struct table *t, const char *path) {
    struct codec size = {.size = SIZE_MAX};
    encode(&size, t);
    uint8_t *bytes = grow(nullptr, size.at, 1);
    struct codec out = {.write = bytes, .size = size.at};
    encode(&out, t);
    out.at = 8;
    bits(&out, look_digest(EXACT_PLANT_LOOK_DESCRIPTION, bytes + 16, out.size - 16), 8);
    size_t capacity = strlen(path) + sizeof ".XXXXXX";
    char *temporary = grow(nullptr, capacity, 1);
    snprintf(temporary, capacity, "%s.XXXXXX", path);
    int fd = mkstemp(temporary);
    if (fd < 0)
        io_error(path);
    FILE *file = fdopen(fd, "wb");
    if (!file || fwrite(bytes, 1, out.size, file) != out.size || fclose(file) || rename(temporary, path)) {
        int saved = errno;
        unlink(temporary);
        errno = saved;
        io_error(path);
    }
    free(temporary);
    free(bytes);
}

int main(int argc, char **argv) {
    if (argc != 3)
        fail(nullptr, "Usage: plant-looks <look directory> <output>");
    struct table t = {};
    read_directory(&t, argv[1]);
    publish(&t, argv[2]);
    printf("0x%016" PRIx64 "ULL\n", (uint64_t)EXACT_PLANT_LOOK_DESCRIPTION);
    for (size_t i = 0; i < t.count; ++i) {
        free(t.rows[i].spelling);
        free((void *)t.rows[i].value.bytes);
    }
    free(t.rows);
    return 0;
}
