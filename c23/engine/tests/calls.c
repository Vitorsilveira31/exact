// Runs recorded library calls and compares each answer with the recorded one.
//
//     calls PLAN CALLS [NAME...]
//
// A line of CALLS is `name argument... = answer`. Numbers are `n` and the 16
// hexadecimal digits of their bits, bools `t` and `f`, the unit `u`, and a
// refusal is `!` and the trap.
#include "../router.h"
#include <stdio.h>
#include <stdlib.h>

extern int64_t heap_blocks;

static const char *const trap_names[TRAP_COUNT] = {
    "None",         "Malformed",        "StackUnderflow",    "UnwrapNone",
    "TypeMismatch", "WriteNotDeclared", "BadParam",          "BadScope",
    "BadField",     "BadJump",          "StringTooLong",     "ValueTooLarge",
    "ValueTooDeep", "RangeCount",       "PathParameter",     "IterationLimit",
    "Arity",        "CallDepth",        "CallLimit",         "NonFiniteKey",
    "NoResult",     "SlotValue",        "MissingCapability", "NonFiniteSourceArgument",
};

struct session {
    struct routes *routes;
    struct builder said;
};
struct routes *session_routes(struct session *s) {
    return s->routes;
}

static void put_quoted(struct builder *b, struct slice text) {
    put_byte(b, '"');
    for (uint32_t i = 0; i < text.length; ++i) {
        unsigned char c = (unsigned char)text.at[i];
        if (c == '"' || c == '\\')
            put_byte(b, '\\'), put_byte(b, (char)c);
        else if (c == '\n')
            put_text(b, "\\n");
        else if (c == '\r')
            put_text(b, "\\r");
        else if (c == '\t')
            put_text(b, "\\t");
        else if (c < 0x20 || c == 0x7f) {
            char escape[8];
            snprintf(escape, sizeof escape, "\\u%04x", c);
            put_text(b, escape);
        } else
            put_byte(b, (char)c);
    }
    put_byte(b, '"');
}
void session_refuse(struct session *s, struct slice intent, struct slice message) {
    put_text(&s->said, " refuse ");
    put_quoted(&s->said, intent);
    put_byte(&s->said, ' ');
    put_quoted(&s->said, message);
}
void session_note_reset(struct session *s) {
    put_text(&s->said, " reset");
}

#define ABSENT_CALL(name)                                                                                    \
    bool call_##name(struct call *c, struct value *) {                                                       \
        return refuse_call(c, TRAP_MISSING_CAPABILITY);                                                      \
    }
bool call_performance_now(struct call *, struct value *out) {
    return give_number(12345.5, out);
}
ABSENT_CALL(frame)
ABSENT_CALL(measure)
ABSENT_CALL(range_frame)
ABSENT_CALL(scroll_metrics)
ABSENT_CALL(lang_of)
ABSENT_CALL(element_from_point)

static void show(struct builder *b, const struct value *v) {
    char hex[20];
    switch (v->kind) {
    case NUMBER:
        snprintf(hex, sizeof hex, "n%016llx",
                 (unsigned long long)(v->number == v->number ? double_bits(v->number) : 0x7ff8000000000000));
        put_text(b, hex);
        return;
    case BOOL: put_byte(b, v->truth ? 't' : 'f'); return;
    case UNIT: put_byte(b, 'u'); return;
    case ABSENT: put_text(b, "none"); return;
    case SOME:
        put_text(b, "some(");
        show(b, item_of(v, 0));
        put_byte(b, ')');
        return;
    case STRING: put_quoted(b, text_of(v)); return;
    case LIST:
    case RECORD: break;
    }
    put_byte(b, v->kind == LIST ? '[' : '{');
    for (uint32_t i = 0; i < count_of(v); ++i) {
        if (i) put_byte(b, ',');
        show(b, item_of(v, i));
    }
    put_byte(b, v->kind == LIST ? ']' : '}');
}

static uint32_t hex_of(const char *at, int digits) {
    char text[9] = {};
    memcpy(text, at, (size_t)digits);
    return (uint32_t)strtoul(text, nullptr, 16);
}

static struct value read_value(const char **at) {
    const char *p = *at;
    switch (*p) {
    case 'n':
        if (!strncmp(p, "none", 4)) {
            *at = p + 4;
            return absent_value();
        }
        *at = p + 17;
        return number_value(bits_double((uint64_t)hex_of(p + 1, 8) << 32 | hex_of(p + 9, 8)));
    case 't':
    case 'f': *at = p + 1; return bool_value(*p == 't');
    case 'u': *at = p + 1; return unit_value();
    case 's': {
        *at = p + 5;
        struct value inner = read_value(at);
        ++*at;
        return some_value(inner);
    }
    case '"': {
        struct builder b = {};
        for (++p; *p != '"'; ++p) {
            if (*p != '\\') {
                put_byte(&b, *p);
                continue;
            }
            ++p;
            if (*p == 'u') {
                put_code_point(&b, hex_of(p + 1, 4));
                p += 4;
            } else
                put_byte(&b, *p == 'n' ? '\n' : *p == 'r' ? '\r' : *p == 't' ? '\t' : *p);
        }
        *at = p + 1;
        return built_value(&b);
    }
    case '[':
    case '{': {
        ARRAY(struct value) items = {};
        ++*at;
        while (**at != ']' && **at != '}') {
            struct value item = read_value(at);
            array_push(&items, item);
            if (**at == ',') ++*at;
        }
        ++*at;
        struct value v = collect(*p == '[' ? LIST : RECORD, items.at, items.count);
        array_free(&items);
        return v;
    }
    default: fprintf(stderr, "a bad value: %.40s\n", p); exit(2);
    }
}

static char *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    rewind(f);
    char *text = malloc(*size + 1);
    if (fread(text, 1, *size, f) != *size) exit(2);
    text[*size] = 0;
    fclose(f);
    return text;
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    size_t plan_size, size;
    char *bytes = read_file(argv[1], &plan_size), *text = read_file(argv[2], &size);
    struct plan plan;
    struct builder reason = {};
    if (!plan_open(&plan, (const uint8_t *)bytes, plan_size, &reason)) {
        fprintf(stderr, "%s\n", built(&reason).at);
        return 2;
    }
    struct session session = {.routes = plan.router == NONE ? nullptr : routes_open(&plan, &reason)};
    struct arena arena = {};
    static uint32_t ran[CALL_COUNT + 1], failed[CALL_COUNT + 1], leaked[CALL_COUNT + 1];
    for (char *line = text, *end; *line; line = end + 1) {
        end = strchr(line, '\n');
        *end = 0;
        char *space = strchr(line, ' ');
        struct slice name = {line, (uint32_t)(space - line)};
        bool launch = slice_is(name, "launch") || slice_is(name, "launch-rooted");
        uint32_t f = 0;
        while (f < CALL_COUNT && !slice_is(name, call_names[f]))
            ++f;
        if (f == CALL_COUNT && !launch) {
            fprintf(stderr, "no function is called %.*s\n", (int)name.length, name.at);
            return 2;
        }
        bool wanted = argc == 3;
        for (int i = 3; i < argc; ++i)
            wanted |= slice_is(name, argv[i]);
        if (!wanted || (!launch && !library[f])) continue;
        struct value arguments[8];
        uint32_t count = 0;
        const char *at = space + 1;
        while (*at != '=') {
            arguments[count++] = read_value(&at);
            ++at;
        }
        const char *want = at + 2;
        ++ran[f];
        int64_t before = heap_blocks;
        uint32_t steps = 0;
        struct builder got = {};
        struct value value;
        if (launch) {
            struct slice reason = {};
            arena_open(&arena);
            bool ok = routes_launch(session.routes, text_of(&arguments[0]), name.length > 6, &value, &reason);
            struct value said = ok ? unit_value() : text_value(reason);
            arena_close(&arena);
            if (ok)
                show(&got, &value), drop(value);
            else
                put_byte(&got, '!'), put_quoted(&got, text_of(&said));
            drop(said);
        } else {
            struct call c = {.plan = &plan, .session = &session, .arguments = arguments, .steps = &steps};
            arena_open(&arena);
            bool ok = library[f](&c, &value);
            arena_close(&arena);
            if (ok)
                show(&got, &value), drop(value);
            else
                put_byte(&got, '!'), put_text(&got, trap_names[c.trap]);
            put(&got, built(&session.said));
            session.said.length = 0;
        }
        bool right = slice_is(built(&got), want);
        builder_free(&got);
        // The first call of a kind can keep data in the plan or the arena.
        bool leaks = heap_blocks != before && ran[f] > 4;
        leaked[f] += leaks;
        if (!right && failed[f]++ < 5) {
            struct builder again = {};
            printf("%s\n   got ", line);
            (void)again;
            struct call c = {
                .plan = &plan, .session = &session, .arguments = arguments, .steps = &(uint32_t){0}};
            if (!launch) {
                arena_open(&arena);
                bool ok = library[f](&c, &value);
                arena_close(&arena);
                if (ok)
                    show(&again, &value), drop(value);
                else
                    put_byte(&again, '!'), put_text(&again, trap_names[c.trap]);
                put(&again, built(&session.said));
                session.said.length = 0;
                printf("%s\n", built(&again).at);
                builder_free(&again);
            } else
                printf("another launch\n");
        }
        for (uint32_t i = 0; i < count; ++i)
            drop(arguments[i]);
    }
    uint32_t bad = 0;
    for (uint32_t i = 0; i <= CALL_COUNT; ++i) {
        if (failed[i] || leaked[i])
            printf("%s: %u of %u differ, %u keep memory\n", i < CALL_COUNT ? call_names[i] : "launch",
                   failed[i], ran[i], leaked[i]);
        bad += failed[i] + leaked[i];
    }
    uint32_t total = 0;
    for (uint32_t i = 0; i <= CALL_COUNT; ++i)
        total += ran[i];
    printf("%u calls, %u wrong\n", total, bad);
    return bad != 0;
}
