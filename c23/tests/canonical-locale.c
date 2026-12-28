// Apply the language-tag corpus used by the Rust engine and browser.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exact.c"
#ifndef EX_CANONICAL_LOCALE
#include "../canonical-locale.h"
#endif

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *cases = fopen(argv[1], "r");
    assert(cases);
    int rows = 0;
    char input[2 * CAP + 2], out[CAP];
    while (fgets(input, sizeof input, cases)) {
        input[strcspn(input, "\r\n")] = 0;
        char *expected = strchr(input, '\t');
        assert(expected);
        *expected++ = 0;
        const char *got = canonical_locale(out, input);
        if (strcmp(got, expected))
            fprintf(stderr, "tag %s: expected '%s', got '%s'\n", input, expected, got);
        assert(!overflow && !strcmp(got, expected));
        assert(!strcmp(canonical_locale(out, expected), expected));
        ++rows;
    }
    assert(!ferror(cases) && rows);
    fclose(cases);
    printf("Passed %d canonical language tags\n", rows);

    // The first Unicode keyword wins. Transformed fields retain both
    // equal keys, preserving their original relative order.
    assert(!strcmp(canonical_locale(out, "en-u-ko-zulu-aa-ko-aaa"), "en-u-aa-ko-zulu"));
    assert(!strcmp(canonical_locale(out, "en-t-i0-zulu-a1-aaa-i0-ccc"), "en-t-a1-aaa-i0-zulu-i0-ccc"));
    assert(!*canonical_locale(out, "sl-Rozaj-ROZAJ"));
    assert(!*canonical_locale(out, "en-t-m0-zulu-l0-gg"));
    assert(!*canonical_locale(out, "en-U-aa-a-gg-u-ff"));
    // An ignored duplicate cannot conceal a later invalid keyword.
    assert(!*canonical_locale(out, "en-u-ca-foo-ca-i0"));
    assert(!*canonical_locale(out, "en-x-abcdefghi"));
    assert(!strcmp(canonical_locale(out, "en-u-attr-ATTR-CA-true-x-Foo"), "en-u-attr-ca-x-foo"));

    strcpy(input, "en-x");
    int n = 4;
    while (n + 3 < CAP - 1) {
        input[n++] = '-';
        input[n++] = 'a';
    }
    input[n++] = '-';
    while (n < CAP - 1) input[n++] = 'a';
    input[n] = 0;
    assert(!strcmp(canonical_locale(out, input), input) && !overflow);
    input[n++] = 'a';
    input[n] = 0;
    assert(!*canonical_locale(out, input) && overflow);
}
