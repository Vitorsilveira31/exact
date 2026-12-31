// Compile with tests/persist/app.contract. The store receives only values
// belonging to accepted turns and can return them independently on restart.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(id, ex_id(i))) return i;
    assert(0);
    return -1;
}
static int load(int i, const char *value) {
    return ex_persist_load(i, value, (int)strlen(value));
}
static void shown(const char *expected) {
    assert(ex_ready());
    assert(!strcmp(ex_text(find("shown")), expected));
}

int main(void) {
    ex_init();
    shown("18% C false 1 0");
    assert(ex_persist_count() == 5);
    assert(!strcmp(ex_persist_key(0), "exact:persist:v1:dev.exact.persist:tip"));
    assert(!*ex_persist_key(5) && !*ex_persist_json(-1));
    assert(!load(0, "123"));
    ex_persist_begin();
    assert(!load(0, "true") && !load(0, "null") && !load(0, "1e999") && !load(0, "1x"));
    assert(!load(1, "\"\\u0000\"") && !load(1, "\"\\uD800\"") && !load(1, "\"\xff\""));
    assert(!ex_persist_load(1, "x", EX_PERSIST_BYTES));
    assert(!load(2, "1") && !load(3, "[2,3,4,5]") && !load(3, "[2,null]"));
    assert(!load(4, "[\"partial\",false]") && !load(5, "1"));
    assert(load(0, "-2.75"));
    assert(load(1, "\"caf\\u00e9\\uD83D\\uDE00\""));
    assert(load(2, "true"));
    shown("18% C false 1 0");
    assert(ex_persist_apply() && !ex_persist_apply());
    shown("-2.75% café😀 true 1 0");
    assert(!ex_press(find("refuse")));
    shown("-2.75% café😀 true 1 0");
    assert(!strcmp(ex_persist_json(0), "-2.75"));
    assert(ex_press(find("more")));
    shown("-2.5% café😀 false 2 1");
    assert(!strcmp(ex_persist_json(3), "[1,-2.75]"));
    assert(!strcmp(ex_persist_json(4), "[\"café😀\"]"));
    assert(ex_input(find("units"), "a\nb\\c\""));
    assert(ex_press(find("more")));
    assert(!strcmp(ex_persist_json(4), "[\"café😀\",\"a\\u000ab\\\\c\\\"\"]"));
    char snapshot[5][512];
    for (int i = 0; i < 5; ++i) {
        const char *data = ex_persist_json(i);
        assert(*data && strlen(data) < sizeof snapshot[i]);
        strcpy(snapshot[i], data);
    }
    ex_init();
    shown("18% C false 1 0");
    ex_persist_begin();
    for (int i = 4; i >= 0; --i) assert(load(i, snapshot[i]));
    assert(ex_persist_apply());
    shown("-2.25% a\nb\\c\" true 3 2");
    for (int i = 0; i < 5; ++i) assert(!strcmp(ex_persist_json(i), snapshot[i]));
    ex_persist_begin();
    assert(load(0, "1798537600001"));
    assert(load(3, "[-3000000000.5,4194304000]"));
    assert(ex_persist_apply());
    assert(!strcmp(ex_persist_json(0), "1798537600001"));
    assert(!strcmp(ex_persist_json(3), "[-3000000000.5,4194304000]"));
    puts("Contract persist passed");
}
