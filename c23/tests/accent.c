// Verify the string rules in engine/stdlib/src/tests.rs at the C byte limit.
#include <assert.h>
#include <string.h>
#include "../exact.c"
#ifndef EX_ACCENTS
#include "../accent.h"
#endif

int main(void) {
    const char *cases[][2] = {
        {"", ""}, {"Calendar 123!", "Calendar 123!"},
        {"Café e\u0301 Việt ά ё", "Cafe e Viet α е"},
        {"が か\u3099", "か か"},
        {"مَرْحَبًا", "مرحبا"},
        {"\u0301한é가힣", "한e가힣"},
        {"\u09cb", "\u09c7\u09be"},
        {"\u0301", ""},
        // Both marks disappear. Only U+034F ends the ordering run.
        {"\u302e\u034f\u1b44", "\u302e\u1b44"},
        {"\u302e\u0301\u1b44", "\u1b44\u302e"},
        {"ßøłæı ﬁＡ", "ßøłæı ﬁＡ"},
        {"a\u1734a\U0001171e", "a\u1734a\U0001171e"},
        {"\U0001d160\u1b44", "\U0001d158\u1b44\U0001d165\U0001d16e"},
    };
    char out[CAP];
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        assert(strcmp(fold_accents(out, cases[i][0]), cases[i][1]) == 0);
        assert(!overflow);
    }
    assert(is_ideographic("葛\U000e0100") && is_ideographic("𠮷"));
    assert(is_ideographic("a葛") && is_ideographic("〇"));
    assert(!is_ideographic("") && !is_ideographic("a"));
    assert(!is_ideographic("か\u3099") && !is_ideographic("々"));

    // The vowel sign expands from three bytes to six in NFD.
    char src[CAP];
    memset(src, 'a', CAP);
    strcpy(src + CAP - 7, "\u09cb");
    assert(strlen(fold_accents(out, src)) == CAP - 1 && !overflow);
    src[CAP - 7] = 'a';
    strcpy(src + CAP - 6, "\u09cb");
    fold_accents(out, src);
    assert(overflow);
}
