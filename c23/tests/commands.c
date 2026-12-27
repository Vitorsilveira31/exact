// Compile against actions/commands.contract. Inspect the host boundary only.
// No command in this test runs a clipboard, URL or device operation.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int find(const char *name) {
    for (int i=0; i<ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i),name)) return i;
    assert(0 && "missing node");
    return -1;
}
static void effect(const char *kind, const char *args) {
    assert(!strcmp(ex_effect_kind(),kind));
    assert(!strcmp(ex_effect_args(),args));
    ex_effect_pop();
}
static void empty(void) {
    assert(!*ex_effect_kind() && !*ex_effect_args());
}
static void state(const char *value) {
    assert(!strcmp(ex_text(find("n")),value));
}
int main(void) {
    ex_init();
    empty();
    assert(ex_press(find("copy")));
    assert(ex_press(find("pos")));
    assert(ex_press(find("neg")));
    state("3");
    // A failed commit must preserve the prior batch but add no new effect.
    assert(!ex_press(find("broken")));
    state("3");
    effect("copyText","{\"text\":\"n is 1\"}");
    effect("haptic","{\"kind\":\"success\"}");
    effect("copyText","{\"text\":\"positive\"}");
    effect("openURL","{\"url\":\"https://example.com/?q=-1%20%26%20more\"}");
    empty();
    for (int pass=0; pass<2; ++pass) {
        assert(ex_press(find("presentation")));
        state(pass ? "5" : "4");
        effect("focus","{\"id\":\"field\"}");
        effect("blur","{\"id\":\"field\"}");
        effect("focus","{}");
        effect("blur","{}");
        effect("setScheme","{\"scheme\":\"dark\"}");
        effect("copyText","{\"text\":\"copied\"}");
        effect("haptic","{\"kind\":\"selection\"}");
        effect("setScheme","{\"scheme\":\"system\"}");
        assert(!ex_take_focus() && !*ex_take_focus_id());
        empty();
    }
    assert(!ex_press(find("broken")));
    state("5");
    empty();
    assert(ex_press(find("copy")));
    effect("copyText","{\"text\":\"n is 5\"}");
    effect("haptic","{\"kind\":\"success\"}");
    empty();
    puts("commands: committed order, rollback and recovery passed");
}
