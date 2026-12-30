// Compares the functions of unicode.h with recorded results.
//
//     unicode SCALARS SEQUENCES
//
// SCALARS has a line `HEX property...` for each character with a property and
// `+ HEX HEX = HEX` for each composition. SEQUENCES has lines
// `~ TEXT | NFC | NFD | NFKC | NFKD | ENDS`, where ENDS are the indices of the
// characters that begin a grapheme cluster, without the first.
#include "../unicode.h"
#include <stdio.h>
#include <stdlib.h>

static uint32_t bad, total;

static struct slice read_text(const char **at) {
    struct builder b = {};
    if (**at == '-') ++*at;
    while (**at && strchr("0123456789abcdef", **at)) {
        char *end;
        put_code_point(&b, (uint32_t)strtoul(*at, &end, 16));
        *at = *end == ',' ? end + 1 : end;
    }
    return built(&b);
}

static void print_text(struct slice text) {
    if (!text.length) printf("-");
    for (uint32_t i = 0; i < text.length;) printf("%s%x", i ? "," : "", next_code_point(text, &i));
}

static void compare(const char *what, struct slice text, struct slice got, struct slice want) {
    ++total;
    if (slice_equal(got, want) || bad++ >= 12) return;
    printf("%s of ", what);
    print_text(text);
    printf(" is ");
    print_text(want);
    printf(", not ");
    print_text(got);
    printf("\n");
}

static struct slice field(const char *line, const char *name, struct slice otherwise) {
    const char *at = strstr(line, name);
    if (!at) return otherwise;
    at += strlen(name);
    return read_text(&at);
}

static void check_flag(const char *what, uint32_t code, bool got, bool want) {
    ++total;
    if (got != want && bad++ < 12) printf("%s of %x is %d\n", what, code, want);
}

static uint32_t scalars(const char *path) {
    FILE *file = fopen(path, "r");
    if (!file) return 2;
    static char line[512];
    uint32_t next = 0;
    while (fgets(line, sizeof line, file)) {
        struct arena arena = {};
        arena_open(&arena);
        const char *at = line;
        if (*at == '+') {
            at += 2;
            struct slice a = read_text(&at);
            ++at;
            struct slice b = read_text(&at);
            at += 3;
            struct builder both = {};
            put(&both, a);
            put(&both, b);
            compare("NFC", built(&both), normalized(built(&both), FORM_NFC), read_text(&at));
        } else {
            uint32_t code = (uint32_t)strtoul(line, nullptr, 16);
            // Characters between two lines have no property.
            for (; next < code; ++next) {
                if (next >= 0xd800 && next < 0xe000) continue;
                check_flag("mark", next, is_nonspacing_mark(next), false);
                check_flag("ideographic", next, is_ideographic(next), false);
            }
            ++next;
            struct builder one = {};
            put_code_point(&one, code);
            if (code < 0xac00 || code > 0xd7a3) {
                struct slice nfd = field(line, " nfd=", built(&one));
                compare("NFD", built(&one), normalized(built(&one), FORM_NFD), nfd);
                compare("NFKD", built(&one), normalized(built(&one), FORM_NFKD), field(line, " nfkd=", nfd));
            }
            check_flag("mark", code, is_nonspacing_mark(code), strstr(line, " mn") != nullptr);
            check_flag("ideographic", code, is_ideographic(code), strstr(line, " ideo") != nullptr);
        }
        arena_close(&arena);
        arena_free(&arena);
    }
    fclose(file);
    return 0;
}

static uint32_t sequences(const char *path) {
    FILE *file = fopen(path, "r");
    if (!file) return 2;
    static char line[4096];
    static const char *const names[] = {"NFC", "NFD", "NFKC", "NFKD"};
    struct arena arena = {};
    while (fgets(line, sizeof line, file)) {
        arena_open(&arena);
        const char *at = line + 2;
        struct slice text = read_text(&at);
        for (enum normal_form form = FORM_NFC; form <= FORM_NFKD; ++form) {
            at += 3;
            compare(names[form], text, normalized(text, form), read_text(&at));
        }
        struct slice want = {at + 3, (uint32_t)strcspn(at + 3, "\n")};
        struct builder got = {};
        for (uint32_t i = 0, index = 0; i < text.length;) {
            uint32_t end = grapheme_end(text, i);
            if (end <= i || end > text.length) {
                put_text(&got, "?");
                break;
            }
            while (i < end) next_code_point(text, &i), ++index;
            if (i == text.length) break;
            if (got.length) put_byte(&got, ',');
            put_unsigned(&got, index);
        }
        if (!got.length) put_byte(&got, '-');
        ++total;
        if (!slice_equal(built(&got), want) && bad++ < 12) {
            printf("clusters of ");
            print_text(text);
            printf(" begin at %.*s, not %.*s\n", (int)want.length, want.at, (int)got.length, got.at);
        }
        arena_close(&arena);
    }
    arena_free(&arena);
    fclose(file);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3 || scalars(argv[1]) || sequences(argv[2])) return 2;
    printf("%u results, %u wrong\n", total, bad);
    return bad != 0;
}
